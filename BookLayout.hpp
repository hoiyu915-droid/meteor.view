#pragma once
#include "BookContent.hpp"
#import <ImageIO/ImageIO.h>
#import <CoreText/CoreText.h>
#include <cmath>

namespace Meteor::Reader {
// Keep only the character ranges of the pages. Draw the requested page at
// the canvas resolution so that zooming never magnifies a fixed-size bitmap.
class Paper {
    CGPathRef path;
    NSDictionary *text,*heading;
    static NSDictionary *style(CGFloat point,bool bold,CGFloat gap) {
        id font=CFBridgingRelease(CTFontCreateWithName(bold?CFSTR("PingFangTC-Semibold"):CFSTR("Songti-TC-Regular"),point,nullptr));
        id color=CFBridgingRelease(CGColorCreateGenericRGB(bold?.065:.14,bold?.23:.15,bold?.25:.17,1));
        CGFloat spacing=bold?4:point*.24;
        CTParagraphStyleSetting opts[]={
            {kCTParagraphStyleSpecifierLineSpacingAdjustment,sizeof(spacing),&spacing},
            {kCTParagraphStyleSpecifierParagraphSpacing,sizeof(gap),&gap}
        };
        id paragraph=CFBridgingRelease(CTParagraphStyleCreate(opts,2));
        return @{(__bridge NSString*)kCTFontAttributeName:font,
                 (__bridge NSString*)kCTForegroundColorAttributeName:color,
                 (__bridge NSString*)kCTParagraphStyleAttributeName:paragraph};
    }
    static void line(CGContextRef ctx,NSString *s,CGFloat x,CGFloat y,CGFloat width,CGFloat point,bool right) {
        id font=CFBridgingRelease(CTFontCreateWithName(CFSTR("PingFangTC-Regular"),point,nullptr));
        id ink=CFBridgingRelease(CGColorCreateGenericRGB(.32,.38,.4,1));
        NSDictionary *a=@{(__bridge NSString*)kCTFontAttributeName:font,(__bridge NSString*)kCTForegroundColorAttributeName:ink};
        auto makeLine=[&](NSString *value){
            NSAttributedString *at=[[NSAttributedString alloc] initWithString:value attributes:a];
            return CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)at);
        };
        auto full=makeLine(s), token=makeLine(@"…");
        auto l=CTLineCreateTruncatedLine(full,width,kCTLineTruncationEnd,token);
        if (l) {
            CGContextSetTextPosition(ctx,right?x+width-CTLineGetTypographicBounds(l,nullptr,nullptr,nullptr):x,y);
            CTLineDraw(l,ctx);CFRelease(l);
        }
        CFRelease(full);CFRelease(token);
    }
public:
    static constexpr CGFloat width=736,height=1008;
    explicit Paper(int size):path(CGPathCreateWithRect(CGRectMake(54,70,width-108,height-146),nullptr)),
        text(style(size,false,size*.36)),heading(style(size*1.35,true,size*.80)) {}
    ~Paper(){ CGPathRelease(path); }
    Paper(const Paper&)=delete;
    CTFramesetterRef typeset(const Block &b) const {
        NSMutableAttributedString *s=[[NSMutableAttributedString alloc] initWithString:b.body attributes:text];
        if (b.heading) {
            NSUInteger end=[b.body rangeOfString:@"\n"].location;
            [s setAttributes:heading range:NSMakeRange(0,end==NSNotFound?b.body.length:end+1)];
        }
        return CTFramesetterCreateWithAttributedString((__bridge CFAttributedStringRef)s);
    }
    CFRange frame(CTFramesetterRef setter,CFIndex start,CGContextRef ctx=nullptr) const {
        CTFrameRef f=CTFramesetterCreateFrame(setter,CFRangeMake(start,0),path,nullptr);
        if (!f) return CFRangeMake(0,0);
        auto range=CTFrameGetVisibleStringRange(f);
        if (ctx) CTFrameDraw(f,ctx);
        CFRelease(f);return range;
    }
    void decorate(CGContextRef ctx,NSString *book,NSString *part,int page,int count) const {
        CGContextSetTextMatrix(ctx,CGAffineTransformIdentity);
        CGContextSetRGBFillColor(ctx,.999,.994,.979,1);
        CGContextFillRect(ctx,CGRectMake(0,0,width,height));
        bool two=part.length&&![part isEqual:book];
        line(ctx,book,54,height-42,two?302:width-108,15,false);
        if (two) line(ctx,part,width-356,height-42,302,15,true);
        CGContextSetRGBFillColor(ctx,.84,.86,.85,1);
        CGContextFillRect(ctx,CGRectMake(54,height-57,width-108,1));
        CGContextFillRect(ctx,CGRectMake(54,38,width-242,2));
        CGContextSetRGBFillColor(ctx,.07,.46,.50,1);
        CGContextFillRect(ctx,CGRectMake(54,38,(width-242)*page/CGFloat(count),2));
        line(ctx,[NSString stringWithFormat:@"%d   /   %d",page,count],width-189,33,135,16,true);
    }
};

struct Leaf { size_t block; CFIndex start; };
class Book {
    BookContent content;
    std::vector<Leaf> leaves;
    CGImageSourceRef source=nullptr;
    NSString *last=nil;
    bool preview;
    CGImageSourceRef load(NSString *key) {
        if (source && [last isEqual:key]) return source;
        if (source) {CFRelease(source);source=nullptr;}
        last=nil;
        NSData *data=content.imageData(key);
        if (data.length) source=CGImageSourceCreateWithData((__bridge CFDataRef)data,
            (__bridge CFDictionaryRef)@{(__bridge NSString*)kCGImageSourceShouldCache:@NO});
        if (!source || !CGImageSourceGetCount(source)) throw std::runtime_error("無法辨認書內圖片，請檢查檔案格式。");
        last=key;
        return source;
    }
    CGSize imageSize(NSString *key) {
        auto img=load(key);
        NSDictionary *props=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(img,0,nullptr));
        CGFloat w=[props[(__bridge NSString*)kCGImagePropertyPixelWidth] doubleValue];
        CGFloat h=[props[(__bridge NSString*)kCGImagePropertyPixelHeight] doubleValue];
        int orientation=[props[(__bridge NSString*)kCGImagePropertyOrientation] intValue];
        if (orientation>=5&&orientation<=8) std::swap(w,h);
        if (!(w>0 && h>0 && w<=100000 && h<=100000 && w*h<=300000000))
            throw std::runtime_error("書內圖片尺寸不受支援。");
        return CGSizeMake(w,h);
    }
public:
    int font=28;
    bool canResize=false;
    NSArray<NSDictionary *> *chapters=@[];
    explicit Book(NSURL *url,uint64_t bytes,bool thumb=false,int point=28):
        content(url,bytes,thumb),preview(thumb) {
        for (const auto &b:content.blocks) if (b.body.length) {canResize=true;break;}
        layout(point,1);
    }
    ~Book(){ if (source) CFRelease(source); }
    Book(const Book&)=delete;
    int pages() const {return int(leaves.size());}
    bool comic() const {return content.comic;}
    NSDictionary *metadata() const {
        return @{@"chapters":chapters,@"bookTitle":content.title,@"fontSize":@(font),@"reflow":@(canResize),
                 @"comic":@(comic()),@"kindle8":@(content.kindle8)};
    }
    // Re-pagination maps the old page's first character to the new page
    // containing it. Finish a complete replacement before changing state.
    int layout(int point,int current) {
        if (point<16 || point>48) throw std::runtime_error("字級必須介乎 16 至 48。");
        Leaf anchor{0,0};
        if (current>=1 && current<=pages()) anchor=leaves[current-1];
        int chosen=1;
        Paper paper(point);
        std::vector<Leaf> result;
        NSMutableArray *toc=[NSMutableArray array];
        for (size_t i=0;i<content.blocks.size();i++) @autoreleasepool {
            auto &b=content.blocks[i];
            if (b.start) [toc addObject:@{@"name":b.title,@"page":@(result.size()+1)}];
            if (b.image) {
                result.push_back({i,0});
                if (i==anchor.block) chosen=int(result.size());
            } else {
                auto setter=paper.typeset(b);
                if (!setter) throw std::runtime_error("無法排版電子書。");
                for (CFIndex pos=0;pos<CFIndex(b.body.length);) {
                    auto range=paper.frame(setter,pos);
                    if (range.length<1 || result.size()>=30000) {
                        CFRelease(setter);throw std::runtime_error("電子書頁數過多或文字無法排版。");
                    }
                    result.push_back({i,pos});
                    if (i==anchor.block && pos<=anchor.start) chosen=int(result.size());
                    if (preview) break;
                    pos+=range.length;
                }
                CFRelease(setter);
            }
            if (preview) break;
        }
        if (result.empty()) throw std::runtime_error("電子書沒有可顯示的頁面。");
        leaves.swap(result);font=point;chapters=[toc copy];
        return chosen;
    }
    CGSize size(int page) {
        if (page<1 || page>pages()) throw std::runtime_error("請輸入有效頁碼。");
        const auto &b=content.blocks[leaves[page-1].block];
        if (b.image) return imageSize(b.image);
        return CGSizeMake(Paper::width,Paper::height);
    }
    void draw(CGContextRef ctx,int page,CGRect region,int w,int h) {
        auto actual=size(page);
        auto &leaf=leaves[page-1];
        auto &b=content.blocks[leaf.block];
        CGFloat sx=w/region.size.width,sy=h/region.size.height;
        CGContextSaveGState(ctx);
        CGContextScaleCTM(ctx,sx,sy);
        CGContextTranslateCTM(ctx,-region.origin.x,CGRectGetMaxY(region)-actual.height);
        CGRect pageRect={CGPointZero,actual};
        CGContextClipToRect(ctx,pageRect);
        if (b.image) {
            double limit=std::min({1.,std::max(sx,sy)*1.15,12000./std::max(actual.width,actual.height),
                                   sqrt(46000000./(actual.width*actual.height))});
            NSInteger edge=MAX(1,ceil(std::max(actual.width,actual.height)*limit));
            NSDictionary *options=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                                     (__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform:@YES,
                                     (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@(edge)};
            auto picture=CGImageSourceCreateThumbnailAtIndex(load(b.image),0,(__bridge CFDictionaryRef)options);
            if (!picture) {CGContextRestoreGState(ctx);throw std::runtime_error("無法解碼書內圖片。");}
            CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
            CGContextDrawImage(ctx,pageRect,picture);
            CGImageRelease(picture);
        } else {
            Paper paper(font);
            paper.decorate(ctx,content.title,b.title,page,pages());
            auto setter=paper.typeset(b);
            if (!setter) {CGContextRestoreGState(ctx);throw std::runtime_error("無法顯示文字。");}
            paper.frame(setter,leaf.start,ctx);
            CFRelease(setter);
        }
        CGContextRestoreGState(ctx);
    }
};
} // namespace Meteor::Reader
