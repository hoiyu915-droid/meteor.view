#pragma once
#include "Geometry.hpp"
#include <libxml/parser.h>
#include <unordered_map>
#include <memory>
#include <functional>
namespace Meteor {
struct Attributes {
    int count;
    const xmlChar **list;
    Str name(int i)const { return (const char*)list[5*i]; }
    Str prefix(int i)const { return list[5*i+1]?(const char*)list[5*i+1]:""; }
    Str value(int i)const {return Str((const char*)list[5*i+3],list[5*i+4]-list[5*i+3]);}
    Str get(Str key)const{ for(int i=0;i<count;i++) if(name(i)==key)return value(i); return {}; }
};
template<class Fn> inline void css(Str data,Fn fn) {
    while(!data.empty()){
        size_t end=data.find(';');
        Str kv=data.substr(0,end); size_t colon=kv.find(':');
        if(colon!=Str::npos){
            Str val=trim(kv.substr(colon+1)); auto idx=val.find("!important");
            if(idx!=Str::npos)val=trim(val.substr(0,idx));
            fn(trim(kv.substr(0,colon)),val);
        }
        if(end==Str::npos)break;
        data.remove_prefix(end+1);
    }
}
inline double alpha(Str v) {
    if(v.empty())return 1;
    return std::clamp(number(v,1)*(v.back()=='%'?.01:1),0.,1.);
}
inline int hex(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
// RGBA. Less common CSS paints use the system SVG renderer.
inline bool color(Str s,uint32_t&out,uint32_t inherited){
    s=trim(s);
    if(s=="none"||s=="transparent"){out=0;return true;}
    if(s=="currentColor"){out=inherited;return true;}
    if(!s.empty()&&s[0]=='#'){
        s.remove_prefix(1);
        if(s.size()!=3&&s.size()!=4&&s.size()!=6&&s.size()!=8)return false;
        uint32_t c=0;for(char b:s){int v=hex(b);if(v<0)return false;c=s.size()<5?(c<<8)|(v*17):(c<<4)|v;}
        if(s.size()==3||s.size()==6)c=(c<<8)|255;
        out=c;return true;
    }
    if((starts(s,"rgb(")||starts(s,"rgba("))&&s.back()==')'){
        auto start=s.find('(')+1;Numbers n(s.substr(start,s.size()-1-start));
        uint32_t rgb=0; for(int i=0;i<3;i++){
            double v;if(!n.read(v))return false;
            if(n.p<n.end&&*n.p=='%'){v*=2.55;++n.p;}
            rgb=(rgb<<8)|(uint32_t)std::round(std::clamp(v,0.,255.));
        }
        n.skip();if(n.p<n.end&&*n.p=='/')++n.p;
        out=(rgb<<8)|uint32_t(std::round(255*alpha(trim(Str(n.p,n.end-n.p)))));return true;
    }
    static const std::unordered_map<std::string,uint32_t> names={
        {"black",0},{"white",0xffffff},{"silver",0xc0c0c0},{"gray",0x808080},{"grey",0x808080},
        {"navy",0x80},{"blue",0xff},{"red",0xff0000},{"green",0x8000},{"lime",0xff00},
        {"aqua",0xffff},{"cyan",0xffff},{"purple",0x800080},{"fuchsia",0xff00ff},{"magenta",0xff00ff},
        {"yellow",0xffff00},{"teal",0x8080},{"olive",0x808000},{"maroon",0x800000},
        {"orange",0xffa500},{"pink",0xffc0cb},{"brown",0xa52a2a},{"gold",0xffd700},
        {"crimson",0xdc143c},{"beige",0xf5f5dc},{"whitesmoke",0xf5f5f5},{"darkgray",0xa9a9a9},
        {"lightgray",0xd3d3d3},{"steelblue",0x4682b4},{"coral",0xff7f50},{"indigo",0x4b0082},
        {"skyblue",0x87ceeb},{"turquoise",0x40e0d0},{"violet",0xee82ee},{"rebeccapurple",0x663399}};
    auto it=names.find(lower(s)); if(it==names.end())return false;
    out=(it->second<<8)|255;return true;
}
struct Paint {
    CGAffineTransform matrix=CGAffineTransformIdentity;
    uint32_t fill=0x000000ff,stroke=0,current=0x000000ff;
    float width=1,fillAlpha=1,strokeAlpha=1,opacity=1,miter=4;
    int cap=0,join=0;
    uint32_t even=0,reserved=0;
    bool hasFill()const{return (fill&255)&&fillAlpha>0;}
    bool hasStroke()const{return (stroke&255)&&strokeAlpha>0&&width>0;}
    bool set(Str k,Str v,double diagonal) {
        if(v=="inherit"||v.empty())return true;
        if(k=="fill") return color(v,fill,current);
        if(k=="stroke")return color(v,stroke,current);
        if(k=="color")return color(v,current,current);
        if(k=="stroke-width")width=std::max(0.,length(v,diagonal,1));
        else if(k=="fill-opacity")fillAlpha=alpha(v);
        else if(k=="stroke-opacity")strokeAlpha=alpha(v);
        else if(k=="opacity")opacity=alpha(v);
        else if(k=="stroke-linecap")cap=v=="round"?1:(v=="square"?2:0);
        else if(k=="stroke-linejoin")join=v=="round"?1:(v=="bevel"?2:0);
        else if(k=="stroke-miterlimit")miter=std::max(1.,number(v,4));
        else if(k=="fill-rule")even=v=="evenodd";
        else if(k=="transform")return transform(v,matrix);
        else if(k=="clip-path"||k=="filter"||k=="mask"||k=="marker-start"||k=="marker-mid"||
                k=="marker-end"||k=="vector-effect"||k=="stroke-dasharray"||k=="mix-blend-mode"||
                k=="paint-order"||k=="clip"||k=="isolation")return v=="none"||v=="normal";
        return true;
    }
    bool apply(Attributes a,double diagonal){
        Str inlineStyle;
        bool ok=true;
        for(int i=0;i<a.count;i++){
            Str k=a.name(i);if(k=="style")inlineStyle=a.value(i);
            else if(k!="d"&&k!="points"&&k!="id"&&!set(k,trim(a.value(i)),diagonal)) ok=false;
        }
        if(!inlineStyle.empty())css(inlineStyle,[&](Str k,Str v){if(!set(k,v,diagonal))ok=false;});
        return ok;
    }
    void configure(CGContextRef c)const{
        if(hasFill())CGContextSetRGBFillColor(c,(fill>>24)/255.,(fill>>16&255)/255.,(fill>>8&255)/255.,(fill&255)/255.*fillAlpha);
        if(hasStroke()){
            CGContextSetRGBStrokeColor(c,(stroke>>24)/255.,(stroke>>16&255)/255.,(stroke>>8&255)/255.,(stroke&255)/255.*strokeAlpha);
            CGContextSetLineWidth(c,width);CGContextSetLineCap(c,(CGLineCap)cap);
            CGContextSetLineJoin(c,(CGLineJoin)join);CGContextSetMiterLimit(c,miter);
        }
        CGContextSetAlpha(c,opacity);
    }
    CGPathDrawingMode mode() const {
        if(hasFill()&&hasStroke())return even?kCGPathEOFillStroke:kCGPathFillStroke;
        if(hasStroke())return kCGPathStroke;
        return even?kCGPathEOFill:kCGPathFill;
    }
};
struct Palette {
    // Most drawings use a small, recurring set of pens. Cache them independently of geometry.
    std::vector<Paint> paints;
    std::unordered_multimap<uint64_t,uint32_t> lookup;
    uint32_t intern(const Paint &p){
        if(!paints.empty()&&!memcmp(&p,&paints.back(),sizeof p))return (uint32_t)paints.size()-1;
        const auto bytes=(const unsigned char*)&p;
        uint64_t hash=1469598103934665603ULL;
        for(size_t i=0;i<sizeof(Paint);i+=4){
            uint32_t word;memcpy(&word,bytes+i,4);hash=(hash^word)*1099511628211ULL;
        }
        auto range=lookup.equal_range(hash);
        for(auto i=range.first;i!=range.second;++i)if(!memcmp(&paints[i->second],&p,sizeof p))return i->second;
        auto idx=uint32_t(paints.size()); paints.push_back(p);
        if(lookup.size()<100000)lookup.emplace(hash,idx);return idx;
    }
};
inline bool shape(Path &p, Str name, Attributes a,double w,double h) {
    auto X=[&](Str k,double def=0){return length(a.get(k),w,def);};
    auto Y=[&](Str k,double def=0){return length(a.get(k),h,def);};
    if(name=="path")return p.parse(a.get("d"));
    if(name=="polyline"||name=="polygon")return p.poly(a.get("points"),name=="polygon");
    if(name=="line"){p.move(X("x1"),Y("y1"));p.line(X("x2"),Y("y2"));return true;}
    if(name=="rect"){
        double rx=X("rx",-1),ry=Y("ry",-1);
        p.rect(X("x"),Y("y"),X("width"),Y("height"),rx<0?ry:rx,ry<0?rx:ry);return true;
    }
    if(name=="ellipse"||name=="circle"){
        double rx=X("rx"),ry=Y("ry");
        if(name=="circle")rx=ry=length(a.get("r"),std::hypot(w,h)/sqrt(2));
        p.rect(X("cx")-rx,Y("cy")-ry,2*rx,2*ry,rx,ry);return true;
    }
    return false;
}
} // namespace Meteor
