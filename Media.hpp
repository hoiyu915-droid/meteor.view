#pragma once
#import <ImageIO/ImageIO.h>
#include "Photoshop.hpp"
#include "BookLayout.hpp"
namespace Meteor {
struct Media {
    CGPDFDocumentRef pdf=nullptr;
    CGImageSourceRef images=nullptr;
    std::unique_ptr<PSD> psd;
    std::unique_ptr<Reader::Book> book;
    int pages=1;uint64_t bytes=0;
    bool isPSD=false,animated=false;
    NSString *format=nil;
    explicit Media(const char *path,bool thumbnail=false,int fontSize=28){
        NSURL *url=[NSURL fileURLWithFileSystemRepresentation:path isDirectory:NO relativeToURL:nil];
        NSString *ext=url.pathExtension.lowercaseString;
        struct stat info={};
        if(stat(path,&info)!=0||!S_ISREG(info.st_mode)||info.st_size<=0)
            throw std::runtime_error("無法讀取此檔案，請檢查檔案是否已下載。");
        bytes=info.st_size;format=ext.uppercaseString;
        if(MVBookURL(url)){
            if(!thumbnail)alarm(120);
            book=std::make_unique<Reader::Book>(url,bytes,thumbnail,std::clamp(fontSize,16,48));
            if(!thumbnail)alarm(0);
            pages=book->pages();return;
        }
        if([ext isEqual:@"pdf"]){
            pdf=CGPDFDocumentCreateWithURL((__bridge CFURLRef)url);
            if(!pdf)throw std::runtime_error("PDF 無法讀取，檔案可能不完整。");
            if(!CGPDFDocumentIsUnlocked(pdf)){
                CGPDFDocumentRelease(pdf);pdf=nullptr;
                throw std::runtime_error("這份 PDF 需要密碼，請用「預覽程式」解鎖。");
            }
            pages=int(CGPDFDocumentGetNumberOfPages(pdf));
            if(!pages)throw std::runtime_error("PDF 沒有可顯示的頁面。");
            return;
        }
        isPSD=[ext isEqual:@"psd"];
        if(isPSD){try{psd=std::make_unique<PSD>(path);}catch(const std::exception&){psd.reset();}}
        images=CGImageSourceCreateWithURL((__bridge CFURLRef)url,(__bridge CFDictionaryRef)@{(__bridge NSString*)kCGImageSourceShouldCache:@NO});
        size_t count=images?CGImageSourceGetCount(images):0;
        if(!count&&(!psd||psd->list.empty()))throw std::runtime_error("macOS 無法解碼此圖片，請檢查格式和檔案內容。");
        if([ext isEqual:@"tiff"]||[ext isEqual:@"tif"])pages=int(count);
        else if(!isPSD) animated=count>1;
    }
    ~Media(){if(pdf)CGPDFDocumentRelease(pdf);if(images)CFRelease(images);}
    CGSize size(int page)const{
        if(page<1||page>pages)throw std::runtime_error("頁碼超出範圍。");
        if(book)return book->size(page);
        double w=0,h=0;
        if(pdf){
            auto ref=CGPDFDocumentGetPage(pdf,page);if(!ref)throw std::runtime_error("無法讀取指定的 PDF 頁面。");
            auto box=CGPDFPageGetBoxRect(ref,kCGPDFCropBox);w=box.size.width;h=box.size.height;
            if(CGPDFPageGetRotationAngle(ref)%180)std::swap(w,h);
        }else if(psd){w=psd->width;h=psd->height;}
        else {
            NSDictionary *props=CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(images,page-1,nullptr));
            w=[props[(__bridge NSString*)kCGImagePropertyPixelWidth] doubleValue];
            h=[props[(__bridge NSString*)kCGImagePropertyPixelHeight] doubleValue];
            int orientation=[props[(__bridge NSString*)kCGImagePropertyOrientation] intValue];
            if(orientation>=5&&orientation<=8)std::swap(w,h);
        }
        if(!(w>0&&h>0&&w<=1.e7&&h<=1.e7))throw std::runtime_error("無法辨認圖片尺寸。");
        return CGSizeMake(w,h);
    }
    bool draw(Pixels &pixels,int page,CGRect region,const std::vector<int>&hidden,const Feedback &feedback){
        if(book){book->draw(pixels.ctx,page,region,pixels.w,pixels.h);return true;}
        auto actual=size(page);double w=actual.width,h=actual.height;
        auto ctx=pixels.ctx;
        if(psd&&!psd->list.empty()&&!psd->isDefault(hidden))return psd->draw(pixels,region,hidden,feedback);
        double sx=pixels.w/region.size.width,sy=pixels.h/region.size.height;
        CGContextSaveGState(ctx);
        CGContextScaleCTM(ctx,sx,sy);CGContextTranslateCTM(ctx,-region.origin.x,CGRectGetMaxY(region)-h);
        CGRect target=CGRectMake(0,0,w,h);
        CGContextClipToRect(ctx,target);
        if(pdf){
            auto ref=CGPDFDocumentGetPage(pdf,page);
            CGContextSetRGBFillColor(ctx,1,1,1,1);CGContextFillRect(ctx,target);
            auto transform=CGPDFPageGetDrawingTransform(ref,kCGPDFCropBox,target,0,true);
            CGContextConcatCTM(ctx,transform);CGContextDrawPDFPage(ctx,ref);
        }else{
            double scale=std::min({1.,std::max(sx,sy)*1.2,12000./std::max(w,h),sqrt(50000000./(w*h))});
            int dimension=std::max(1,int(ceil(scale*std::max(w,h))));
            NSDictionary *opts=@{(__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                                  (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@(dimension),
                                  (__bridge NSString*)kCGImageSourceCreateThumbnailWithTransform:@YES,
                                  (__bridge NSString*)kCGImageSourceShouldCacheImmediately:@YES};
            CGImageRef img=images?CGImageSourceCreateThumbnailAtIndex(images,page-1,(__bridge CFDictionaryRef)opts):nullptr;
            if(!img&&images&&w*h<=50000000.)img=CGImageSourceCreateImageAtIndex(images,page-1,nullptr);
            if(!img){
                CGContextRestoreGState(ctx);
                if(psd&&!psd->list.empty())return psd->draw(pixels,region,hidden,feedback);
                throw std::runtime_error("圖片解碼失敗。若為 PSD，請儲存包含合成影像的相容版本。");
            }
            CGContextSetInterpolationQuality(ctx,std::max(sx,sy)>8?kCGInterpolationNone:kCGInterpolationHigh);
            CGContextDrawImage(ctx,target,img);CGImageRelease(img);
        }
        CGContextRestoreGState(ctx);return true;
    }
};
} // namespace Meteor
