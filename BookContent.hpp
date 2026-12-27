#pragma once
#include "BookTypes.h"
#include "BookArchive.hpp"
#include <libxml/HTMLparser.h>
#include <libxml/parser.h>
#include <mobi.h>
#include <vector>
#include <algorithm>

namespace Meteor::Reader {
using XML=std::unique_ptr<xmlDoc,decltype(&xmlFreeDoc)>;
inline NSString *string(const xmlChar *s) {
    return s ? ([NSString stringWithUTF8String:(const char *)s] ?: @"") : @"";
}
inline NSString *clean(NSString *s) {
    return [s stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
inline NSString *shortLabel(NSString *s) {
    s=clean(s);
    if (s.length>150) s=[s substringWithRange:[s rangeOfComposedCharacterSequencesForRange:NSMakeRange(0,149)]];
    return [s stringByReplacingOccurrencesOfString:@"\n" withString:@" "];
}
inline NSString *tag(xmlNode *n) {
    return n && n->type==XML_ELEMENT_NODE ? string(n->name).lowercaseString : @"";
}
inline NSString *attr(xmlNode *n,NSString *name) {
    if (!n) return @"";
    for (xmlAttr *a=n->properties;a;a=a->next) {
        if ([string(a->name) caseInsensitiveCompare:name]!=NSOrderedSame) continue;
        xmlChar *s=xmlNodeListGetString(n->doc,a->children,1);
        NSString *value=string(s);
        xmlFree(s);return value;
    }
    return @"";
}
inline XML parse(NSData *data,bool html=false) {
    if (!data.length || data.length>32*MiB) throw std::runtime_error("電子書缺少內容或章節太大。");
    const char *s=(const char *)data.bytes;
    if (memmem(s,data.length,"<!ENTITY",8)) throw std::runtime_error("書內含不支援的 XML 實體宣告。");
    // Do not load DTDs, substitute entities, evaluate scripts or follow links.
    xmlDoc *d=xmlReadMemory(s,int(data.length),nullptr,nullptr,
                XML_PARSE_NONET|XML_PARSE_NOERROR|XML_PARSE_NOWARNING|XML_PARSE_COMPACT);
    if (!d && html) d=htmlReadMemory(s,int(data.length),nullptr,"UTF-8",
                HTML_PARSE_NONET|HTML_PARSE_NOERROR|HTML_PARSE_NOWARNING|HTML_PARSE_RECOVER|HTML_PARSE_COMPACT);
    XML doc(d,xmlFreeDoc);
    if (!d || !xmlDocGetRootElement(d) || (d->intSubset && (d->intSubset->entities || d->intSubset->pentities)))
        throw std::runtime_error("電子書的章節或目錄格式不正確。");
    return doc;
}
inline xmlNode *findNode(xmlNode *root,NSString *wanted) {
    for (xmlNode *n=root;n;n=n->next) {
        if (n->type!=XML_ELEMENT_NODE) continue;
        if ([tag(n) isEqual:wanted]) return n;
        if (auto *child=findNode(n->children,wanted)) return child;
    }
    return nullptr;
}
template<class F> inline void visit(xmlNode *root,NSString *wanted,const F &action) {
    for (xmlNode *n=root;n;n=n->next) {
        if (n->type!=XML_ELEMENT_NODE) continue;
        if ([tag(n) isEqual:wanted]) action(n);
        visit(n->children,wanted,action);
    }
}
inline NSString *content(xmlNode *node) {
    if (!node) return @"";
    xmlChar *v=xmlNodeGetContent(node);
    NSString *result=clean(string(v));xmlFree(v);return result;
}
struct Block {
    NSString *title;
    NSString *body;
    NSString *image;
    bool start,heading;
};

struct BookContent {
    NSString *title;
    std::vector<Block> blocks;
    std::unique_ptr<BookArchive> archive;
    NSMutableDictionary<NSString *,NSData *> *assets=[NSMutableDictionary dictionary];
    bool comic=false,kindle8=false;
    explicit BookContent(NSURL *url,uint64_t bytes,bool preview):title(shortLabel(url.lastPathComponent.stringByDeletingPathExtension)),
        comic(MVComicURL(url)),previewOnly(preview) {
        NSString *ext=url.pathExtension.lowercaseString;
        if (comic || [ext isEqual:@"epub"]) {
            if (bytes>uint64_t(2)*1024*MiB) throw std::runtime_error("壓縮書籍上限為 2 GiB。");
            archive=std::make_unique<BookArchive>(url);
            if (comic) readComic(); else readEPUB();
        } else if ([ext isEqual:@"mobi"]||[ext isEqual:@"azw3"]||[ext isEqual:@"azw"]) {
            if (bytes>256*MiB) throw std::runtime_error("Kindle 檔案超過 256 MiB。");
            readKindle(url);
        } else {
            if (bytes>32*MiB) throw std::runtime_error("文字檔案超過 32 MiB。");
            NSData *data=[NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
            if (!data.length) throw std::runtime_error("無法讀取電子書。");
            if ([ext isEqual:@"fb2"]) readFB2(data); else readText(data);
        }
        flush();
        if (blocks.empty()) throw std::runtime_error("找不到可供閱讀的內容。");
    }
    NSData *imageData(NSString *name) {
        if (!name.length) return nil;
        if (assets[name]) return assets[name];
        return archive ? archive->read(name,64*MiB) : nil;
    }
private:
    bool previewOnly=false;
    NSUInteger totalText=0,totalAssets=0;
    NSString *label=@"";
    NSMutableString *pending=[NSMutableString string];
    bool newChapter=true,hasHeading=false;
    bool enough() const { return previewOnly && !blocks.empty(); }
    void setTitle(NSString *value) {
        if (clean(value).length) title=shortLabel(value);
    }
    void flush(NSString *image=nil) {
        NSString *text=clean(pending);
        if (!text.length && !image) return;
        if (blocks.size()>=10000) throw std::runtime_error("電子書段落或圖片數目太多。");
        blocks.push_back({label.length?label:title,[text copy],image,newChapter,hasHeading});
        newChapter=false;hasHeading=false;[pending setString:@""];
    }
    void begin(NSString *name,bool display=false) {
        flush(); label=shortLabel(name);
        newChapter=true;hasHeading=display;
        if (display && label.length) { append(label); newline(); }
    }
    void newline() {
        if (pending.length && ![pending hasSuffix:@"\n"]) [pending appendString:@"\n"];
    }
    void append(NSString *s) {
        if (!s.length) return;
        totalText+=s.length;
        if (totalText>12*MiB) throw std::runtime_error("電子書文字量超過閱讀器限制。");
        [pending appendString:s];
    }
    void picturePage(NSString *key) {
        if (!key.length || (!assets[key] && !(archive && picture(key) && archive->contains(key)))) return;
        flush();flush(key);
    }
    void addAsset(NSString *key,NSData *data) {
        if (!key.length || !data.length) return;
        totalAssets+=data.length;
        if (totalAssets>128*MiB || data.length>64*MiB || assets.count>=10000)
            throw std::runtime_error("書內嵌入的圖片過多或太大。");
        assets[key]=data;
    }
    void readComic() {
        NSMutableArray<NSString *> *images=[NSMutableArray array];
        for (NSString *key in archive->names) if (picture(key)) [images addObject:key];
        [images sortUsingComparator:^NSComparisonResult(NSString *a,NSString *b){return [a localizedStandardCompare:b];}];
        if (!images.count) throw std::runtime_error("漫畫壓縮檔內沒有可顯示的圖片。");
        for (NSString *key in images) {
            begin(key.lastPathComponent);
            picturePage(key);
            if (enough()) break;
        }
    }
    void readText(NSData *data) {
        const uint8_t *b=(const uint8_t*)data.bytes;
        BOOL bom=data.length>=2&&((b[0]==0xff&&b[1]==0xfe)||(b[1]==0xff&&b[0]==0xfe));
        NSString *s=[[NSString alloc] initWithData:data encoding:bom?NSUTF16StringEncoding:NSUTF8StringEncoding];
        if (!s && !bom) {
            for (CFStringEncoding enc:std::initializer_list<CFStringEncoding>{kCFStringEncodingBig5_HKSCS_1999,kCFStringEncodingGB_18030_2000,kCFStringEncodingWindowsLatin1}) {
                s=[[NSString alloc] initWithData:data encoding:CFStringConvertEncodingToNSStringEncoding(enc)];
                if (s) break;
            }
        }
        if (!s.length || [s rangeOfString:@"\0"].location!=NSNotFound)
            throw std::runtime_error("無法辨認文字編碼，請另存為 UTF-8。");
        if ([s hasPrefix:@"\uFEFF"]) s=[s substringFromIndex:1];
        NSRegularExpression *heading=[NSRegularExpression regularExpressionWithPattern:
            @"^(?:第[〇零一二三四五六七八九十百千萬兩壹貳參肆伍陸柒捌玖拾0-9０-９ ]{1,18}[章節回卷部篇集幕]|(?:chapter|part|book) +[0-9ivxlcdm]+\\b|#{1,4} |序章|序言|前言|楔子|尾聲|後記)"
            options:NSRegularExpressionCaseInsensitive error:nil];
        begin(title);
        for (NSUInteger i=0;i<s.length && !enough();) @autoreleasepool {
            NSUInteger end=0,last=0;
            [s getLineStart:NULL end:&end contentsEnd:&last forRange:NSMakeRange(i,0)];
            NSString *line=clean([s substringWithRange:NSMakeRange(i,last-i)]);i=end;
            if (!line.length) continue;
            if (line.length<=100 && [heading firstMatchInString:line options:0 range:NSMakeRange(0,line.length)])
                begin(line,true);
            else { append(line);newline(); }
            if (pending.length>=65536 || (previewOnly&&pending.length>=2500)) flush();
        }
    }
    void markup(xmlNode *node,NSString *part,bool fb2=false) {
        for (xmlNode *n=node;n&&!enough();n=n->next) @autoreleasepool {
            if (n->type==XML_TEXT_NODE || n->type==XML_CDATA_SECTION_NODE) {
                NSString *v=string(n->content);
                if (!clean(v).length) {
                    if ([v isEqual:@" "] && pending.length && ![pending hasSuffix:@"\n"]) append(@" ");
                    continue;
                }
                v=[v stringByReplacingOccurrencesOfString:@"[\\t\\r\\n ]+" withString:@" " options:NSRegularExpressionSearch range:NSMakeRange(0,v.length)];
                append(v);continue;
            }
            if (n->type!=XML_ELEMENT_NODE) continue;
            NSString *t=tag(n);
            if ([@[@"head",@"script",@"style",@"iframe",@"object",@"template",@"noscript",@"audio",@"video",@"binary",@"del"] containsObject:t]||
                [attr(n,@"aria-hidden") isEqual:@"true"]||xmlHasProp(n,BAD_CAST "hidden")) continue;
            if ([t isEqual:@"img"] || [t isEqual:@"image"]) {
                NSString *ref=attr(n,[t isEqual:@"img"]?@"src":@"href");
                if (!ref.length) ref=attr(n,@"xlink:href");
                NSString *key=fb2?ref:resolve(part,ref);
                picturePage(key);continue;
            }
            if ([t isEqual:@"h1"]||[t isEqual:@"h2"]||(fb2&&[t isEqual:@"title"])) {
                NSString *h=content(n);
                if (h.length) {begin(h,true);continue;}
            }
            if ([t isEqual:@"br"]||[t isEqual:@"empty-line"]||[t hasSuffix:@"pagebreak"]) {newline();continue;}
            BOOL block=[@[@"p",@"div",@"blockquote",@"section",@"article",@"aside",@"li",@"hr",@"tr",@"h3",@"h4",@"h5",@"h6",@"pre",@"v",@"subtitle",@"figcaption"] containsObject:t];
            if (block) newline();
            if ([t isEqual:@"li"]) append(@"•  ");
            if ([t isEqual:@"td"]||[t isEqual:@"th"]) append(@"   ");
            markup(n->children,part,fb2);
            if (block) {
                newline();
                if (pending.length>=65536 || (previewOnly&&pending.length>=2500)) flush();
            }
        }
    }
    void readFB2(NSData *data) {
        auto doc=parse(data);auto *root=xmlDocGetRootElement(doc.get());
        if (![tag(root) isEqual:@"fictionbook"]) throw std::runtime_error("這不是有效的 FictionBook 檔案。");
        setTitle(content(findNode(root,@"book-title")));
        visit(root,@"binary",[&](xmlNode *n){
            NSString *key=attr(n,@"id");
            if (!key.length || ![attr(n,@"content-type") hasPrefix:@"image/"]) return;
            addAsset([@"#" stringByAppendingString:key],[[NSData alloc] initWithBase64EncodedString:content(n)
                                                       options:NSDataBase64DecodingIgnoreUnknownCharacters]);
        });
        if (auto *cover=findNode(root,@"coverpage")) {begin(@"封面");markup(cover->children,@"",true);}
        for (xmlNode *n=root->children;n&&!enough();n=n->next) {
            if (![tag(n) isEqual:@"body"]) continue;
            begin(title);markup(n->children,@"",true);
        }
    }
    void readEPUB();
    void readKindle(NSURL *url);
};
} // namespace Meteor::Reader

namespace Meteor::Reader {
inline void BookContent::readEPUB() {
    if (archive->contains(@"META-INF/encryption.xml")) {
        auto encryption=parse(archive->read(@"META-INF/encryption.xml",MiB));
        // EPUBs often obfuscate only their embedded typefaces. We never use
        // these fonts. Reject encrypted content instead of trying to decode it.
        visit(xmlDocGetRootElement(encryption.get()),@"encrypteddata",[](xmlNode *n){
            NSString *algorithm=attr(findNode(n->children,@"encryptionmethod"),@"Algorithm");
            NSString *source=attr(findNode(n->children,@"cipherreference"),@"URI");
            bool font=[@[@"otf",@"ttf",@"woff",@"woff2"] containsObject:source.pathExtension.lowercaseString];
            if (!font || !([algorithm isEqual:@"http://www.idpf.org/2008/embedding"] ||
                           [algorithm isEqual:@"http://ns.adobe.com/pdf/enc#RC"]))
                throw std::runtime_error("這本 EPUB 有 DRM 或其他加密保護，請用獲授權的閱讀器開啟。");
        });
    }
    if (!archive->contains(@"META-INF/container.xml")) throw std::runtime_error("找不到 EPUB 的 container.xml。");
    auto container=parse(archive->read(@"META-INF/container.xml",MiB));
    NSString *opf=resolve(@"",attr(findNode(xmlDocGetRootElement(container.get()),@"rootfile"),@"full-path"));
    if (!archive->contains(opf)) throw std::runtime_error("找不到 EPUB 指定的套件檔案。");
    auto package=parse(archive->read(opf,4*MiB));
    auto *root=xmlDocGetRootElement(package.get());
    auto *manifest=findNode(root,@"manifest"), *spine=findNode(root,@"spine");
    if (!manifest||!spine) throw std::runtime_error("EPUB 缺少檔案清單或閱讀次序。");
    setTitle(content(findNode(root,@"title")));
    NSMutableDictionary<NSString *,NSString *> *files=[NSMutableDictionary dictionary];
    NSMutableDictionary<NSString *,NSString *> *names=[NSMutableDictionary dictionary];
    NSString *nav=nil,*ncx=nil;
    for (auto *n=manifest->children;n;n=n->next) {
        if (![tag(n) isEqual:@"item"]) continue;
        NSString *key=attr(n,@"id"),*file=resolve(opf,attr(n,@"href"));
        if (!key.length || !file.length) continue;
        files[key]=file;
        if ([[attr(n,@"properties") componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceCharacterSet] containsObject:@"nav"]) nav=file;
        if ([attr(n,@"media-type") isEqual:@"application/x-dtbncx+xml"]) ncx=file;
    }
    // EPUB 3 navigation and EPUB 2 NCX are supplemental. Missing optional
    // navigation must not hide a valid spine or an in-chapter heading.
    NSString *toc=archive->contains(nav)?nav:ncx;
    if (archive->contains(toc)) {
        try {
            auto doc=parse(archive->read(toc,4*MiB),true);
            auto *r=xmlDocGetRootElement(doc.get());
            if ([toc isEqual:nav]) {
                visit(r,@"a",[&](xmlNode *n){
                    NSString *key=resolve(toc,attr(n,@"href"));
                    if (key.length&&!names[key]) names[key]=shortLabel(content(n));
                });
            } else {
                visit(r,@"navpoint",[&](xmlNode *n){
                    NSString *key=resolve(toc,attr(findNode(n->children,@"content"),@"src"));
                    if (key.length&&!names[key]) names[key]=shortLabel(content(findNode(n->children,@"navlabel")));
                });
            }
        } catch (const std::runtime_error &) { /* use document headings */ }
    }
    NSInteger ordinal=0;
    for (auto *n=spine->children;n&&!enough();n=n->next) @autoreleasepool {
        if (![tag(n) isEqual:@"itemref"] || [attr(n,@"linear").lowercaseString isEqual:@"no"]) continue;
        NSString *file=files[attr(n,@"idref")];
        if (!archive->contains(file)) throw std::runtime_error("EPUB 的閱讀次序引用了不存在的章節。");
        if (++ordinal>4096) throw std::runtime_error("EPUB 的章節數目超過限制。");
        if (picture(file)) {begin(names[file]?:file.lastPathComponent);picturePage(file);continue;}
        auto chapter=parse(archive->read(file),true);
        auto *dom=xmlDocGetRootElement(chapter.get()), *body=findNode(dom,@"body");
        NSString *caption=names[file];
        if (!caption.length) caption=content(findNode(dom,@"title"));
        if (!caption.length) caption=[NSString stringWithFormat:@"第 %ld 篇",(long)ordinal];
        begin(caption);
        markup(body?body->children:dom,file);
        flush();
    }
}
inline void BookContent::readKindle(NSURL *url) {
    std::unique_ptr<MOBIData,decltype(&mobi_free)> book(mobi_init(),mobi_free);
    if (!book) throw std::runtime_error("無法啟動 Kindle 閱讀元件。");
    auto *m=book.get();
    auto status=mobi_load_filename(m,url.fileSystemRepresentation);
    if (status==MOBI_FILE_ENCRYPTED || mobi_is_encrypted(m) || (m->rh && m->rh->encryption_type))
        throw std::runtime_error("這本 Kindle 書受 DRM 或加密保護，請使用獲授權的閱讀器。");
    if (status!=MOBI_SUCCESS || !m->rh) throw std::runtime_error("無法辨認這本 MOBI 或 AZW3 電子書。");
    if (mobi_get_text_maxsize(m)>48*MiB) throw std::runtime_error("Kindle 文字量超過閱讀器限制。");
    kindle8=mobi_is_kf8(m);
    if (char *name=mobi_meta_get_title(m)) {
        setTitle([NSString stringWithUTF8String:name]);free(name);
    }
    std::unique_ptr<MOBIRawml,decltype(&mobi_free_rawml)> raw(mobi_init_rawml(m),mobi_free_rawml);
    if (!raw || mobi_parse_rawml_opt(raw.get(),m,false,false,true)!=MOBI_SUCCESS)
        throw std::runtime_error("無法讀取 Kindle 章節，請確認檔案完整且沒有 DRM。");
    for (auto *r=raw->resources;r;r=r->next) @autoreleasepool {
        if (!r->data || r->type<T_JPG || r->type>T_BMP) continue;
        if (r->size>64*MiB) throw std::runtime_error("電子書中的圖片太大。");
        auto meta=mobi_get_filemeta_by_type(r->type);
        NSString *key=[NSString stringWithFormat:@"resource%05zu.%s",r->uid,meta.extension];
        addAsset(key,[NSData dataWithBytes:r->data length:r->size]);
    }
    NSInteger part=0;
    for (auto *p=raw->markup;p&&!enough();p=p->next) @autoreleasepool {
        if (!p->data || !p->size || p->type!=T_HTML) continue;
        NSData *data=[NSData dataWithBytesNoCopy:p->data length:p->size freeWhenDone:NO];
        if (m->mh && m->mh->text_encoding && *m->mh->text_encoding==MOBI_CP1252 &&
            ![[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]) {
            NSString *text=[[NSString alloc] initWithData:data encoding:NSWindowsCP1252StringEncoding];
            if (text) data=[text dataUsingEncoding:NSUTF8StringEncoding];
        }
        auto chapter=parse(data,true);
        auto *dom=xmlDocGetRootElement(chapter.get()),*body=findNode(dom,@"body");
        NSString *caption=content(findNode(dom,@"title"));part++;
        begin(caption.length?caption:(part==1?title:[NSString stringWithFormat:@"第 %ld 篇",(long)part]));
        markup(body?body->children:dom,@"book.html");
        flush();
    }
}
} // namespace Meteor::Reader
