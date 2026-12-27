#pragma once
#import "Renderer.hpp"
#include <zlib.h>
// Read-only, bounds-checked PSD channel previews. The initially stored Photoshop
// composite is preferred until the viewer changes the visible layer selection.
// Format reference: https://www.adobe.com/devnet-apps/photoshop/fileformatashtml/
namespace Meteor {
struct Cursor {
    const uint8_t *p,*end;
    Cursor(const void *bytes,size_t n):p((const uint8_t*)bytes),end(p+n){}
    size_t left()const{return end-p;}
    void require(size_t n)const{if(left()<n)throw std::runtime_error("PSD 圖層資料不完整。");}
    const uint8_t *take(size_t n){require(n);auto b=p;p+=n;return b;}
    Cursor sub(size_t n){return Cursor(take(n),n);}
    uint8_t u8(){return *take(1);}
    uint16_t u16(){auto v=take(2);return uint16_t(v[0]<<8)|v[1];}
    uint32_t u32(){uint32_t a=u16();return (a<<16)|u16();}
    int32_t s32(){return int32_t(u32());}
    std::string tag(){return std::string((const char*)take(4),4);}
};
struct Channel {
    int id;uint32_t size;const uint8_t *data=nullptr;
    void decode(int w,int h,int x0,int y0,int srcW,int srcH,int dstW,int dstH,
            uint8_t *out,int component)const{
        if(!data||size<2||!w||!h)return;
        Cursor src(data,size);int codec=src.u16();
        std::vector<size_t> offsets;
        std::vector<uint8_t> zip,rle;
        const uint8_t *raw=nullptr;
        if(codec==0) raw=src.take(size_t(w)*h);
        else if(codec==1){
            offsets.resize(h+1);
            for(int i=0;i<h;i++)offsets[i+1]=offsets[i]+src.u16();
            src.require(offsets.back());rle.resize(w);
        }else if(codec==2||codec==3){
            if(uint64_t(w)*h>224*1024*1024)throw std::runtime_error("此 ZIP 壓縮圖層過大，請還原合成預覽。");
            zip.resize(size_t(w)*h);uLongf n=zip.size();
            if(uncompress(zip.data(),&n,src.p,src.left())!=Z_OK||n!=zip.size())
                throw std::runtime_error("PSD 壓縮圖層無法解碼。");
            raw=zip.data();
        }else throw std::runtime_error("不支援此 PSD 圖層的壓縮方式。");
        for(int y=0;y<dstH;y++){
            int row=y0+int((int64_t(2*y+1)*srcH)/(2*dstH));
            const uint8_t *line;
            if(codec==1){
                Cursor in(src.p+offsets[row],offsets[row+1]-offsets[row]);int x=0;
                while(x<w&&in.left()){
                    int control=int8_t(in.u8());
                    if(control==-128)continue;
                    int n=control<0?1-control:control+1;
                    if(n>w-x)throw std::runtime_error("PSD RLE 資料超出行寬。");
                    if(control<0)memset(rle.data()+x,in.u8(),n);
                    else memcpy(rle.data()+x,in.take(n),n);
                    x+=n;
                }
                if(x!=w)throw std::runtime_error("PSD RLE 資料缺失。");
                line=rle.data();
            }else{
                if(codec==3){
                    uint8_t *z=zip.data()+size_t(row)*w;
                    for(int i=1;i<w;i++)z[i]=uint8_t(z[i]+z[i-1]);
                }
                line=raw+size_t(row)*w;
            }
            uint8_t *dst=out+size_t(y)*dstW*4+component;
            if(srcW==dstW){for(int x=0;x<dstW;x++)dst[x*4]=line[x0+x];}
            else{for(int x=0;x<dstW;x++)dst[x*4]=line[x0+(int64_t(2*x+1)*srcW)/(2*dstW)];}
        }
    }
};
struct PSLayer {
    std::string name,blend;
    int top,left,w=0,h=0,folder=0,index=-1,opacity=255;
    bool visible=true,unsupported=false;
    std::vector<Channel> channels;
    void read(Cursor&c){
        top=c.s32();left=c.s32();int64_t bottom=c.s32(),right=c.s32();
        if(bottom-top<0||right-left<0||bottom-top>100000||right-left>100000||
           std::abs(int64_t(top))>1000000||std::abs(int64_t(left))>1000000)
            throw std::runtime_error("PSD 圖層範圍不正確。");
        w=int(right-left);h=int(bottom-top);
        int n=c.u16();if(n>64)throw std::runtime_error("PSD 色版數過多。");
        for(int i=0;i<n;i++){
            int id=int16_t(c.u16());uint32_t len=c.u32();channels.push_back({id,len});
            if(id< -1)unsupported=true;
        }
        if(c.tag()!="8BIM")throw std::runtime_error("PSD 混合模式缺失。");
        blend=c.tag();opacity=c.u8();if(c.u8()!=0)unsupported=true;
        uint8_t flags=c.u8();visible=(flags&2)==0;c.u8();
        Cursor info=c.sub(c.u32());info.take(info.u32());info.take(info.u32());
        int len=info.u8();const uint8_t *nameBytes=info.take(len);
        NSString *local=[[NSString alloc] initWithBytes:nameBytes length:len encoding:NSMacOSRomanStringEncoding];
        name=local.UTF8String?:"";info.take((4-(len+1)%4)%4);
        while(info.left()>=12){
            auto sign=info.tag();if(sign!="8BIM"&&sign!="8B64")break;
            auto key=info.tag();uint32_t bytes=info.u32();Cursor block=info.sub(bytes);
            if((bytes&1)&&info.left())info.take(1);
            if(key=="luni"&&bytes>=4){
                size_t units=block.u32();
                if(units&&units<=4096&&block.left()>=units*2){
                    NSString *unicode=[[NSString alloc] initWithBytes:block.p length:units*2 encoding:NSUTF16BigEndianStringEncoding];
                    if(unicode.length)name=unicode.UTF8String;
                }
            }else if((key=="lsct"||key=="lsdk")&&bytes>=4)folder=block.u32();
            else if(key=="lrFX"||key=="lfx2"||key=="vmsk"||key=="SoCo"||key=="GdFl"||key=="curv"||key=="levl")unsupported=true;
        }
    }
    CGBlendMode mode()const{
        static const std::unordered_map<std::string,CGBlendMode> map={
            {"norm",kCGBlendModeNormal},{"mul ",kCGBlendModeMultiply},{"scrn",kCGBlendModeScreen},
            {"over",kCGBlendModeOverlay},{"dark",kCGBlendModeDarken},{"lite",kCGBlendModeLighten},
            {"div ",kCGBlendModeColorDodge},{"idiv",kCGBlendModeColorBurn},{"sLit",kCGBlendModeSoftLight},
            {"hLit",kCGBlendModeHardLight},{"diff",kCGBlendModeDifference},{"smud",kCGBlendModeExclusion},
            {"hue ",kCGBlendModeHue},{"sat ",kCGBlendModeSaturation},{"colr",kCGBlendModeColor},
            {"lum ",kCGBlendModeLuminosity},{"lddg",kCGBlendModePlusLighter}};
        auto it=map.find(blend);return it==map.end()?kCGBlendModeNormal:it->second;
    }
    void draw(CGContextRef ctx,CGRect rect)const{
        if(!w||!h||!opacity||folder)return;
        CGRect crop=CGRectIntersection(CGRectMake(left,top,w,h),CGRectIntegral(rect));
        if(CGRectIsEmpty(crop))return;
        int x0=int(crop.origin.x)-left,y0=int(crop.origin.y)-top;
        int origW=int(crop.size.width),origH=int(crop.size.height);
        auto ctm=CGContextGetCTM(ctx);
        double ratio=std::min({1.,std::max(fabs(ctm.a),fabs(ctm.d))*1.6,
                              8000./std::max(origW,origH),sqrt(24000000./(double(origW)*origH))});
        int dw=std::max(1,int(ceil(origW*ratio))),dh=std::max(1,int(ceil(origH*ratio)));
        Pixels plane(dw,dh);
        auto dst=(uint8_t*)plane.bytes();memset(dst,255,plane.size());
        int mask=0;
        for(auto&ch:channels){
            if(ch.id< -1||ch.id>2||ch.size<=2)continue;
            int dest=ch.id==-1?3:ch.id;
            ch.decode(w,h,x0,y0,origW,origH,dw,dh,dst,dest);mask|=1<<dest;
        }
        if((mask&7)!=7)return;
        if(mask&8)for(int i=0;i<dw*dh;i++){
            unsigned a=dst[4*i+3];for(int j=0;j<3;j++)dst[4*i+j]=(dst[4*i+j]*a+127)/255;
        }
        CGImageRef image=CGBitmapContextCreateImage(plane.ctx);
        if(!image)throw std::runtime_error("無法建立 PSD 圖層預覽。");
        CGContextSaveGState(ctx);CGContextSetAlpha(ctx,opacity/255.);
        CGContextSetBlendMode(ctx,mode());CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
        CGContextTranslateCTM(ctx,crop.origin.x,CGRectGetMaxY(crop));CGContextScaleCTM(ctx,1,-1);
        CGContextDrawImage(ctx,CGRectMake(0,0,origW,origH),image);
        CGContextRestoreGState(ctx);CGImageRelease(image);
    }
};
struct PSD {
    File file;
    int width=0,height=0;
    std::vector<PSLayer> rows;
    std::vector<Layer> list;
    explicit PSD(const char *path):file(path) {
        Cursor c(file.ptr,file.size);
        if(c.tag()!="8BPS"||c.u16()!=1)throw std::runtime_error("這個檔案不是標準 PSD。");
        c.take(8);height=c.s32();width=c.s32();
        if(width<=0||height<=0||width>30000||height>30000)throw std::runtime_error("PSD 尺寸不正確。");
        const int depth=c.u16(),mode=c.u16();
        if(depth!=8||mode!=3)return;
        c.take(c.u32());c.take(c.u32());Cursor sections=c.sub(c.u32());
        if(sections.left()<4)return;
        Cursor layers=sections.sub(sections.u32());if(layers.left()<2)return;
        int n=std::abs(int(int16_t(layers.u16())));if(!n||n>4096)return;
        rows.resize(n);
        for(auto &layer:rows)layer.read(layers);
        for(auto&layer:rows)for(auto&ch:layer.channels)ch.data=layers.take(ch.size);
        std::vector<int> ancestors;
        for(int i=n-1;i>=0;i--){
            auto&row=rows[i];
            if(row.folder==3){if(!ancestors.empty())ancestors.pop_back();continue;}
            row.index=int(list.size());
            int parent=ancestors.empty()?-1:ancestors.back();
            list.push_back({row.name.empty()?"圖層 "+std::to_string(i+1):row.name,parent,row.visible,(int)ancestors.size(),row.folder?0ull:1ull});
            if(row.folder==1||row.folder==2)ancestors.push_back(row.index);
        }
        for(size_t i=list.size();i-->0;)if(list[i].parent>=0)list[list[i].parent].objects+=list[i].objects;
    }
    bool isDefault(const std::vector<int>&hidden) const {
        std::vector<bool> visible(list.size(),true);
        for(int i:hidden)if(i>=0&&size_t(i)<list.size())visible[i]=false;
        for(size_t i=0;i<list.size();i++)if(visible[i]!=list[i].visible)return false;
        return true;
    }
    bool draw(Pixels &pixels,CGRect rect,const std::vector<int>&hidden,const Feedback&feedback)const{
        auto ctx=pixels.ctx;CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx,0,pixels.h);CGContextScaleCTM(ctx,pixels.w/rect.size.width,-pixels.h/rect.size.height);
        CGContextTranslateCTM(ctx,-rect.origin.x,-rect.origin.y);
        std::vector<bool> vis(list.size(),true);
        for(int i:hidden)if(i>=0&&size_t(i)<list.size())vis[i]=false;
        for(size_t i=0;i<list.size();i++)if(list[i].parent>=0&&!vis[list[i].parent])vis[i]=false;
        for(size_t i=0;i<rows.size();i++){
            if(feedback&&!feedback(double(i)/rows.size(),false)){CGContextRestoreGState(ctx);return false;}
            const auto &row=rows[i];if(row.index>=0&&vis[row.index])row.draw(ctx,rect);
        }
        CGContextRestoreGState(ctx);return true;
    }
};
} // namespace Meteor
