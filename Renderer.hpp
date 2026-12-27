#pragma once
#import <Cocoa/Cocoa.h>
#include "Document.hpp"
#include <chrono>
#include <atomic>
namespace Meteor {
inline double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
struct Pixels {
    int w,h;
    CGContextRef ctx=nullptr;
    Pixels(int width,int height):w(width),h(height) {
        if(w<1||h<1||w>16384||h>16384||int64_t(w)*h>48000000)
            throw std::runtime_error("預覽尺寸過大，請減小匯出的像素尺寸。");
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        ctx=CGBitmapContextCreate(nullptr,w,h,8,w*4,space,(CGBitmapInfo)kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(space);
        if(!ctx)throw std::runtime_error("無法配置畫布，請縮小輸出尺寸。");
        CGContextSetShouldAntialias(ctx,true);
        CGContextClearRect(ctx,CGRectMake(0,0,w,h));
    }
    Pixels(int width,int height,void *external):w(width),h(height){
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        ctx=CGBitmapContextCreate(external,w,h,8,w*4,space,(CGBitmapInfo)kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(space);
        if(!ctx) throw std::runtime_error("無法配置預覽分區。");
        CGContextSetShouldAntialias(ctx,true);
    }
    Pixels(const Pixels&)=delete;
    ~Pixels(){if(ctx)CGContextRelease(ctx);}
    size_t size()const{return size_t(w)*h*4;}
    void *bytes()const{return CGBitmapContextGetData(ctx);}
};
using Feedback=std::function<bool(double,bool)>;
inline void paintNativeBuffer(const Document&doc,CGContextRef ctx,const std::string &buffer){
    @autoreleasepool{
        NSData *src=[NSData dataWithBytesNoCopy:(void*)buffer.data() length:buffer.size() freeWhenDone:NO];
        NSImage *image=[[NSImage alloc] initWithData:src];
        NSImageRep *rep=image.representations.firstObject;
        if(!rep)throw std::runtime_error("系統無法繪製這個 SVG，請檢查特殊效果或嵌入圖片。");
        CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,0,doc.height);CGContextScaleCTM(ctx,1,-1);
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:NO];
        BOOL ok=[rep drawInRect:NSMakeRect(0,0,doc.width,doc.height)];
        [NSGraphicsContext restoreGraphicsState];CGContextRestoreGState(ctx);
        if(!ok)throw std::runtime_error("系統無法繪製這個 SVG。");
    }
}
inline bool drawIndexed(Document&doc,CGContextRef ctx,CGRect rect,const std::vector<uint8_t>&vis,Feedback feedback,size_t stride=1) {
    Box clip={(float)rect.origin.x,(float)rect.origin.y,(float)CGRectGetMaxX(rect),(float)CGRectGetMaxY(rect)};
    auto ctm=CGContextGetCTM(ctx);
    clip.expand(2/std::max(.000000001,std::min(fabs(ctm.a),fabs(ctm.d))));
    uint32_t lastPaint=UINT32_MAX;
    CGAffineTransform lastTransform=CGAffineTransformIdentity;
    int opacityDepth=0;
    CGContextSaveGState(ctx);
    double last=now();bool cancelled=false;
    for(size_t i=0;i<doc.items.size();++i){
        if((i&8191)==0&&feedback){
            double elapsed=now();
            bool send=elapsed-last>.85&&opacityDepth==0;
            if(!feedback(double(i)/doc.items.size(),send)){cancelled=true;break;}
            if(send)last=elapsed;
        }
        const Item &obj=doc.items[i];if(!vis[obj.layer])continue;
        if(obj.begin==NativePaint){
            CGContextRestoreGState(ctx);
            paintNativeBuffer(doc,ctx,doc.nativeXML.at(obj.end));
            CGContextSaveGState(ctx);lastPaint=UINT32_MAX;lastTransform=CGAffineTransformIdentity;
            continue;
        }
        if(obj.begin==BeginOpacity||obj.begin==EndOpacity){
            CGContextRestoreGState(ctx);
            if(obj.begin==BeginOpacity){
                CGContextSaveGState(ctx);CGContextSetAlpha(ctx,doc.palette.paints[obj.paint].opacity);
                CGContextBeginTransparencyLayer(ctx,nullptr);opacityDepth++;
            }else{
                CGContextEndTransparencyLayer(ctx);CGContextRestoreGState(ctx);opacityDepth--;
            }
            CGContextSaveGState(ctx);lastPaint=UINT32_MAX;lastTransform=CGAffineTransformIdentity;
            continue;
        }
        if(obj.bounds.outside(clip))continue;
        if(stride>1&&i%stride&&i>16&&i+16<doc.items.size()&&
           obj.bounds.r-obj.bounds.l<doc.width*.04&&obj.bounds.b-obj.bounds.t<doc.height*.04)continue;
        auto &style=doc.palette.paints[obj.paint];
        if(obj.paint!=lastPaint){
            if(!CGAffineTransformEqualToTransform(lastTransform,style.matrix)){
                CGContextRestoreGState(ctx);CGContextSaveGState(ctx);
                CGContextConcatCTM(ctx,style.matrix);lastTransform=style.matrix;
            }
            style.configure(ctx);lastPaint=obj.paint;
        }
        const float *base=doc.commands.data();
        replay(ctx,base+obj.begin,base+obj.end);
        CGContextDrawPath(ctx,style.mode());
    }
    CGContextRestoreGState(ctx);
    while(opacityDepth-->0){CGContextEndTransparencyLayer(ctx);CGContextRestoreGState(ctx);}
    return !cancelled;
}
inline void normalizeGroup(std::string &out,Str source, bool force) {
    if(!force){out.append(source);return;}
    @autoreleasepool{
        NSString *s=[[NSString alloc] initWithBytes:source.data() length:source.size() encoding:NSUTF8StringEncoding];
        if(!s)throw std::runtime_error("無法讀取群組名稱。");
        for(NSString *pattern in @[@"(?i)\\s+(?:display|visibility)\\s*=\\s*[\"']\\s*(?:none|hidden|collapse)\\s*[\"']",
                                  @"(?i)(?:display|visibility)\\s*:\\s*(?:none|hidden|collapse)\\s*(?:!important)?\\s*;?"]){
            NSRegularExpression *re=[NSRegularExpression regularExpressionWithPattern:pattern options:0 error:nil];
            s=[re stringByReplacingMatchesInString:s options:0 range:NSMakeRange(0,s.length) withTemplate:@""];
        }
        out.append(s.UTF8String);
    }
}
inline void closeTag(std::string&out,Str header){
    size_t end=1;while(end<header.size()&&!space(header[end])&&header[end]!='>'&&header[end]!='/')++end;
    out.append("</");out.append(header.substr(1,end-1));out.push_back('>');
}
// Compile only the small exceptions to the vector index. This keeps a single
// gradient, label or embedded image from forcing all adjacent paths through
// the system SVG decoder again on every zoom. Preserve the exact source order.
inline void prepareFragments(Document &doc){
    if(!doc.fast||doc.fragments.empty())return;
    auto range=[&](Range r){return doc.file.view().substr(r.a,r.b-r.a);};
    auto root=range(doc.groups[0].header);
    size_t total=0,common=root.size();
    for(auto def:doc.defs)common+=def.b-def.a;
    constexpr size_t limit=24*1024*1024;
    if(common*doc.fragments.size()>limit){doc.complex();return;}
    for(const auto &fragment:doc.fragments){
        std::string buffer(root);
        for(auto def:doc.defs)buffer.append(range(def));
        std::vector<uint32_t> ancestry;
        for(auto g=fragment.group;g;g=doc.groups[g].parent)ancestry.push_back(g);
        for(auto it=ancestry.rbegin();it!=ancestry.rend();++it){
            auto &group=doc.groups[*it];normalizeGroup(buffer,range(group.header),group.force);
        }
        buffer.append(range(fragment.bytes));
        for(auto g:ancestry)closeTag(buffer,range(doc.groups[g].header));
        closeTag(buffer,root);total+=buffer.size();
        if(total>limit){doc.complex();return;}
        doc.nativeXML.push_back(std::move(buffer));
    }
    doc.file.reset();doc.fragments.clear();
    std::vector<Run>().swap(doc.runs);std::vector<Group>().swap(doc.groups);
}
// The native compatibility path reconstructs only one bounded set of sibling
// objects at a time. It preserves ancestor transforms, source order and defs.
inline bool drawNative(Document&doc,CGContextRef ctx,const std::vector<uint8_t>&vis,Feedback feedback){
    auto range=[&](Range r){return doc.file.view().substr(r.a,r.b-r.a);};
    auto root=range(doc.groups[0].header);
    std::string buffer;
    std::vector<uint32_t> open;
    double last=now(); size_t appended=0;uint32_t elems=0;
    auto closeTo=[&](size_t n){
        while(open.size()>n){
            closeTag(buffer,range(doc.groups[open.back()].header));open.pop_back();
        }
    };
    auto flush=[&](){
        if(!appended)return;
        closeTo(0);closeTag(buffer,root);
        paintNativeBuffer(doc,ctx,buffer);
        buffer.clear();appended=0;elems=0;
    };
    for(size_t i=0;i<doc.runs.size();++i){
        const auto &run=doc.runs[i];
        uint32_t layer=doc.groups[run.group].layer;
        if(!vis[layer])continue;
        if(appended&&(appended+run.bytes.b-run.bytes.a>2*1024*1024||elems+run.count>12000)){
            flush();double t=now();bool send=t-last>.85;
            if(feedback&&!feedback(double(i)/doc.runs.size(),send))return false;if(send)last=t;
        }
        if(buffer.empty()){
            buffer.append(root);for(auto r:doc.defs)buffer.append(range(r));
        }
        std::vector<uint32_t> chain;
        for(uint32_t g=run.group;g;g=doc.groups[g].parent)chain.push_back(g);
        std::reverse(chain.begin(),chain.end());
        size_t shared=0;
        while(shared<open.size()&&shared<chain.size()&&open[shared]==chain[shared])shared++;
        closeTo(shared);
        for(size_t j=shared;j<chain.size();j++){
            auto g=chain[j];open.push_back(g);
            normalizeGroup(buffer,range(doc.groups[g].header),doc.groups[g].force);
        }
        buffer.append(range(run.bytes));appended+=run.bytes.b-run.bytes.a;elems+=run.count;
    }
    flush();return true;
}
inline bool drawPart(Document&doc,Pixels &pixels,CGRect rect,const std::vector<int>&hidden,Feedback feedback={},size_t stride=1){
    if(!(rect.size.width>0&&rect.size.height>0&&std::isfinite(rect.origin.x)&&std::isfinite(rect.origin.y)))
        throw std::runtime_error("預覽範圍無效。");
    auto ctx=pixels.ctx;CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,0,pixels.h);
    CGContextScaleCTM(ctx,pixels.w/rect.size.width,-pixels.h/rect.size.height);
    CGContextTranslateCTM(ctx,-rect.origin.x,-rect.origin.y);
    CGContextClipToRect(ctx,CGRectMake(0,0,doc.width,doc.height));
    auto vis=doc.visible(hidden);
    bool ok=doc.fast?drawIndexed(doc,ctx,rect,vis,feedback,stride):drawNative(doc,ctx,vis,feedback);
    CGContextRestoreGState(ctx);CGContextFlush(ctx);return ok;
}
inline bool render(Document&doc,Pixels &pixels,CGRect rect,const std::vector<int>&hidden,Feedback feedback={},size_t stride=1,int threads=4){
    prepareFragments(doc);
    if(!doc.fast||doc.largeImage||doc.items.size()<150000||pixels.h<128||threads<2||stride>1||
        (rect.size.width*rect.size.height<doc.width*doc.height*.002))
        return drawPart(doc,pixels,rect,hidden,feedback,stride);
    int n=std::min(8,std::min(threads,pixels.h/64));
    // Disjoint rows, identical transform expressed in integer device pixels.
    // No tile ever reads another tile or shares a graphics context.
    auto OK=std::make_shared<std::atomic<bool>>(true);
    auto failure=std::make_shared<std::atomic<bool>>(false);
    auto *d=&doc;auto *image=&pixels;auto *mask=&hidden;
    dispatch_apply(n,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^(size_t j){
        @autoreleasepool{
            int a=int(j*image->h/n),b=int((j+1)*image->h/n);
            try{
                Pixels part(image->w,b-a,(unsigned char*)image->bytes()+size_t(image->w)*4*a);
                CGRect region=rect;region.origin.y+=double(a)/image->h*rect.size.height;
                region.size.height=double(b-a)/image->h*rect.size.height;
                auto update=[&](double p,bool){
                    if(!OK->load())return false;
                    if(!j&&feedback&&!feedback(p,false)){OK->store(false);return false;}
                    return true;
                };
                if(!drawPart(*d,part,region,*mask,update,stride))OK->store(false);
            }catch(...){failure->store(true);OK->store(false);}
        }
    });
    if(failure->load())throw std::runtime_error("分區繪圖失敗，請縮小輸出尺寸。");
    return OK->load();
}
} // namespace Meteor
