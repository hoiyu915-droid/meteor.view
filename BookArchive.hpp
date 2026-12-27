#pragma once
#import <Foundation/Foundation.h>
#include <sys/stat.h>
#include <memory>
#include <stdexcept>

// macOS ships libarchive.tbd but not all Command Line Tools ship the C headers.
// These are the opaque read-only entry points from its public C ABI.
extern "C" {
struct archive;
struct archive_entry;
archive *archive_read_new(void);
int archive_read_support_format_zip(archive *);
int archive_read_set_format_option(archive *,const char *,const char *,const char *);
int archive_read_support_format_rar(archive *);
int archive_read_support_format_rar5(archive *);
int archive_read_open_filename(archive *, const char *, size_t);
int archive_read_next_header(archive *, archive_entry **);
ssize_t archive_read_data(archive *, void *, size_t);
int archive_read_free(archive *);
const char *archive_entry_pathname_utf8(archive_entry *);
const char *archive_entry_pathname(archive_entry *);
mode_t archive_entry_filetype(archive_entry *);
int64_t archive_entry_size(archive_entry *);
int archive_entry_is_encrypted(archive_entry *);
}
namespace Meteor::Reader {
constexpr size_t MiB = 1024 * 1024;
inline bool picture(NSString *path) {
    return [@[@"jpg",@"jpeg",@"jpe",@"png",@"gif",@"webp",@"avif",@"heic",@"heif",@"bmp",@"tif",@"tiff"]
            containsObject:path.pathExtension.lowercaseString];
}
// All hrefs are resolved as names inside the book, never as filesystem URLs.
// Only relative paths that stay inside the archive can name a resource.
inline NSString *resolve(NSString *document, NSString *href) {
    if (!href.length) return nil;
    NSString *path = [[href componentsSeparatedByCharactersInSet:
                        [NSCharacterSet characterSetWithCharactersInString:@"?#"]] firstObject];
    if (!path.length) return document;
    path = path.stringByRemovingPercentEncoding;
    if (!path.length || [path hasPrefix:@"/"] || [path containsString:@":"] ||
        [path containsString:@"\\"] || [path rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location != NSNotFound) return nil;
    NSMutableArray *items = [document.pathComponents mutableCopy] ?: [NSMutableArray array];
    if (items.count) [items removeLastObject];
    for (NSString *part in [path componentsSeparatedByString:@"/"]) {
        if ([part isEqual:@".."]) {
            if (!items.count) return nil;
            [items removeLastObject];
        } else if (part.length && ![part isEqual:@"."]) [items addObject:part];
    }
    return [[items componentsJoinedByString:@"/"] precomposedStringWithCanonicalMapping];
}

class BookArchive {
    using Handle = std::unique_ptr<archive, decltype(&archive_read_free)>;
    NSString *path;
    bool rar;
    Handle cursor{nullptr, archive_read_free};
    NSUInteger position = 0;
    NSMutableDictionary<NSString *,NSNumber *> *positions = [NSMutableDictionary dictionary];
    NSString *lastKey = nil;
    NSData *lastData = nil;
    Handle open() const {
        Handle a(archive_read_new(),archive_read_free);
        if (!a) throw std::runtime_error("無法開啟閱讀器。");
        if (rar) {
            archive_read_support_format_rar(a.get());
            archive_read_support_format_rar5(a.get());
        } else {
            archive_read_support_format_zip(a.get());
            // Treat Finder metadata as ignorable entries, not AppleDouble
            // sidecars that libarchive should apply to the actual pages.
            archive_read_set_format_option(a.get(),"zip","mac-ext",nullptr);
        }
        if (archive_read_open_filename(a.get(),path.fileSystemRepresentation,65536) != 0)
            throw std::runtime_error("無法開啟書籍壓縮檔，請確認檔案格式或是否已加密。");
        return a;
    }
    static archive_entry *next(archive *a) {
        archive_entry *e=nullptr;
        int status=archive_read_next_header(a,&e);
        if (status==1) return nullptr;
        if (status!=0 || !e) throw std::runtime_error("無法讀取壓縮檔的目錄，可能不完整或有密碼保護。");
        if (archive_entry_is_encrypted(e)>0) throw std::runtime_error("不支援密碼保護或加密的電子書。");
        return e;
    }
    static NSString *name(archive_entry *e) {
        if (archive_entry_filetype(e)!=S_IFREG) return nil;
        const char *s=archive_entry_pathname_utf8(e);
        if (!s) s=archive_entry_pathname(e);
        if (!s || strlen(s)>4096) return nil;
        NSString *n=[NSString stringWithUTF8String:s];
        n=[n stringByReplacingOccurrencesOfString:@"\\" withString:@"/"];
        while ([n hasPrefix:@"./"]) n=[n substringFromIndex:2];
        if (!n.length||[n hasPrefix:@"/"]||[n containsString:@":"]) return nil;
        for (NSString *part in [n componentsSeparatedByString:@"/"])
            if (!part.length || [part hasPrefix:@"."] || [part isEqual:@"__MACOSX"]) return nil;
        return [n precomposedStringWithCanonicalMapping];
    }
    static NSData *readEntry(archive *a,archive_entry *e,size_t limit) {
        int64_t expected=archive_entry_size(e);
        if (expected<0 || uint64_t(expected)>limit) throw std::runtime_error("書內單一檔案超出閱讀器的大小限制。");
        NSMutableData *result=[NSMutableData data];
        unsigned char buffer[65536];
        for (;;) {
            ssize_t n=archive_read_data(a,buffer,sizeof(buffer));
            if (n<0) throw std::runtime_error("無法解開書內檔案，可能是損毀或不支援的壓縮方式。");
            if (!n) break;
            if (result.length+size_t(n)>limit) throw std::runtime_error("書內單一檔案太大。");
            [result appendBytes:buffer length:size_t(n)];
        }
        if (expected && result.length!=uint64_t(expected)) throw std::runtime_error("書內檔案不完整。");
        return result;
    }
public:
    NSMutableArray<NSString *> *names = [NSMutableArray array];
    explicit BookArchive(NSURL *url):path(url.path),rar([url.pathExtension.lowercaseString isEqual:@"cbr"]) {
        Handle a=open();
        NSUInteger count=0;
        while (auto *entry=next(a.get())) @autoreleasepool {
            if (++count>30000) throw std::runtime_error("書內檔案數目過多。");
            NSString *key=name(entry);
            if (!key) continue;
            if (positions[key]) throw std::runtime_error("書內有重複檔名。");
            if (archive_entry_size(entry)>int64_t(256*MiB)) throw std::runtime_error("書內單一檔案太大。");
            positions[key]=@(count);
            [names addObject:key];
        }
    }
    bool contains(NSString *key) const { return key.length && positions[key]!=nil; }
    NSData *read(NSString *key,size_t limit=16*MiB) {
        if (!contains(key)) return nil;
        if ([lastKey isEqual:key] && lastData.length<=limit) return lastData;
        NSUInteger index=positions[key].unsignedIntegerValue;
        if (!cursor || index<=position) { cursor=open(); position=0; }
        while (position<index) {
            auto *entry=next(cursor.get());
            if (!entry) break;
            if (++position==index && [name(entry) isEqual:key]) {
                lastData=nil; lastKey=nil;
                lastData=readEntry(cursor.get(),entry,limit);
                lastKey=key;
                return lastData;
            }
        }
        throw std::runtime_error("書籍內容已改變，請重新載入。");
    }
};
} // namespace Meteor::Reader
