// Compact SVG geometry. Coordinates are kept in the local user space.
// Cubic conversion of elliptical arcs follows SVG's endpoint parametrization.
#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>
#include <stdexcept>
#include <cctype>
namespace Meteor {
using Str=std::string_view;
inline bool space(char c){ return c==' '||c=='\n'||c=='\t'||c=='\r'||c=='\f'; }
inline Str trim(Str s) {
    while(!s.empty()&&space(s.front())) s.remove_prefix(1);
    while(!s.empty()&&space(s.back())) s.remove_suffix(1);
    return s;
}
inline std::string lower(Str s) {
    std::string r(s); for(auto &c:r) if(c>='A'&&c<='Z') c+='a'-'A'; return r;
}
inline bool starts(Str s,Str p) { return s.size()>=p.size()&&s.substr(0,p.size())==p; }
inline bool digit(char c) {return c>='0'&&c<='9';}
struct Numbers {
    const char *p,*end;
    explicit Numbers(Str s):p(s.data()),end(s.data()+s.size()){}
    void skip(){while(p<end&&(*p==','||space(*p))) ++p;}
    bool done(){skip();return p>=end;}
    bool read(double& v) {
        skip();if(p>=end) return false;
        bool neg=*p=='-'; if(neg||*p=='+')++p;
        bool got=false; double x=0;
        while(p<end&&digit(*p)){ got=true; x=x*10+(*p++-'0'); }
        if(p<end&&*p=='.'){
            ++p; double mult=.1;
            while(p<end&&digit(*p)){got=true;x+=(*p++-'0')*mult;mult*=.1;}
        }
        if(!got) return false;
        if(end-p>=2&&(*p=='e'||*p=='E')&&(digit(p[1])||p[1]=='+'||p[1]=='-')){
            ++p; bool minus=*p=='-'; if(minus||*p=='+')++p;
            if(p>=end||!digit(*p)) return false;
            int exponent=0;while(p<end&&digit(*p)){ exponent=std::min(999,exponent*10+(*p++-'0')); }
            if(exponent>60) return false;
            x*=std::pow(10., minus?-exponent:exponent);
        }
        if(!std::isfinite(x)||x>1.e12) return false;
        v=neg?-x:x;return true;
    }
    bool flag(double& v) {
        skip(); if(p>=end||(*p!='0'&&*p!='1')) return false;
        v=(*p++=='1');return true;
    }
};
inline double number(Str s,double def=0) {
    double v; return !s.empty()&&Numbers(s).read(v)?v:def;
}
inline double length(Str s,double total,double def=0) {
    s=trim(s);if(s.empty())return def;
    Numbers n(s);double x;if(!n.read(x))return def;
    Str unit=trim(Str(n.p,n.end-n.p));
    if(unit.empty()||unit=="px")return x;
    if(unit=="%") return x*total*.01;
    if(unit=="pt")return x*96/72;
    if(unit=="in")return x*96;
    if(unit=="cm")return x*96/2.54;
    if(unit=="mm")return x*96/25.4;
    if(unit=="pc"||unit=="em")return x*16;
    return def;
}
inline bool transform(Str s,CGAffineTransform &result) {
    s=trim(s);
    while(!s.empty()){
        auto pos=s.find('('),last=s.find(')');
        if(pos==Str::npos||last==Str::npos||pos>last) return false;
        Str kind=trim(s.substr(0,pos)); Numbers nums(s.substr(pos+1,last-pos-1));
        double v[6]={}; int n=0;
        while(!nums.done()) { if(n==6||!nums.read(v[n++]))return false; }
        auto t=CGAffineTransformIdentity;
        if(kind=="translate"&&(n==1||n==2)) t=CGAffineTransformMakeTranslation(v[0],v[1]);
        else if(kind=="scale"&&(n==1||n==2)) t=CGAffineTransformMakeScale(v[0],n==1?v[0]:v[1]);
        else if(kind=="matrix"&&n==6)t=CGAffineTransformMake(v[0],v[1],v[2],v[3],v[4],v[5]);
        else if(kind=="rotate"&&(n==1||n==3)){
            t=CGAffineTransformMakeTranslation(v[1],v[2]); t=CGAffineTransformRotate(t,v[0]*M_PI/180.);
            t=CGAffineTransformTranslate(t,-v[1],-v[2]);
        }else if(kind=="skewX"&&n==1) t.c=tan(v[0]*M_PI/180.);
        else if(kind=="skewY"&&n==1) t.b=tan(v[0]*M_PI/180.);
        else return false;
        result=CGAffineTransformConcat(t,result);
        s=trim(s.substr(last+1));
        if(!s.empty()&&s[0]==',') s=trim(s.substr(1));
    }
    double limit=std::max({std::abs(result.a),std::abs(result.b),std::abs(result.c),
        std::abs(result.d),std::abs(result.tx),std::abs(result.ty)});
    return std::isfinite(limit)&&limit<1.e12;
}
struct Box {
    float l=INFINITY,t=INFINITY,r=-INFINITY,b=-INFINITY;
    inline void add(float x,float y){ l=std::min(l,x);t=std::min(t,y);r=std::max(r,x);b=std::max(b,y); }
    bool empty()const{return l>r||t>b;}
    bool outside(const Box&o)const{return l>o.r||t>o.b||r<o.l||b<o.t;}
    void expand(double d){l-=d;t-=d;r+=d;b+=d;}
    Box map(CGAffineTransform m)const {
        if(CGAffineTransformIsIdentity(m))return *this;
        Box result;
        for(float x:{l,r})for(float y:{t,b})result.add(m.a*x+m.c*y+m.tx,m.b*x+m.d*y+m.ty);
        return result;
    }
};
enum Verb:int {Move=0,Line,Quad,Cubic,Close};
struct Path {
    std::vector<float>& data; Box bounds; double x=0,y=0,mx=0,my=0;
    explicit Path(std::vector<float>&target):data(target){}
    void pt(double a,double b){
        if(!(std::abs(a)<=1.e13&&std::abs(b)<=1.e13)) throw std::runtime_error("座標超出可預覽範圍。");
        data.push_back(a);data.push_back(b);bounds.add(a,b);x=a;y=b;
    }
    void move(double a,double b){data.push_back(Move);pt(a,b);mx=a;my=b;}
    void line(double a,double b){data.push_back(Line);pt(a,b);}
    void quad(double a,double b,double c,double d){ data.push_back(Quad);pt(a,b);pt(c,d); }
    void cubic(double a,double b,double c,double d,double e,double f){data.push_back(Cubic);pt(a,b);pt(c,d);pt(e,f);}
    void close(){data.push_back(Close);x=mx;y=my;}
    void arc(double rx,double ry,double angle,bool large,bool sweep,double X,double Y){
        if(x==X&&y==Y)return;
        rx=std::abs(rx);ry=std::abs(ry);
        if(rx<1.e-10||ry<1.e-10){line(X,Y);return;}
        double sn=sin(angle*M_PI/180),cs=cos(angle*M_PI/180);
        double xp=(cs*(x-X)+sn*(y-Y))/2,yp=(-sn*(x-X)+cs*(y-Y))/2;
        double radius=xp*xp/(rx*rx)+yp*yp/(ry*ry);
        if(radius>1){rx*=sqrt(radius);ry*=sqrt(radius);radius=1;}
        if(radius<1.e-28){line(X,Y);return;}
        double k=(large==sweep?-1.:1.)*sqrt(std::max(0.,(1-radius)/radius));
        double cxp=k*rx*yp/ry,cyp=-k*ry*xp/rx;
        double cx=cs*cxp-sn*cyp+(x+X)/2,cy=sn*cxp+cs*cyp+(y+Y)/2;
        double a=atan2((yp-cyp)/ry,(xp-cxp)/rx);
        double d=atan2((-yp-cyp)/ry,(-xp-cxp)/rx)-a;
        if(sweep&&d<0)d+=2*M_PI; if(!sweep&&d>0)d-=2*M_PI;
        int n=std::max(1,int(ceil(std::abs(d)/(M_PI/2))));d/=n;
        auto project=[&](double u,double v){return CGPointMake(cx+rx*cs*u-ry*sn*v,cy+rx*sn*u+ry*cs*v);};
        for(int i=0;i<n;i++){
            double j=(4./3.)*tan(d/4.);
            CGPoint p=project(cos(a)-j*sin(a),sin(a)+j*cos(a));
            a+=d;
            CGPoint q=project(cos(a)+j*sin(a),sin(a)-j*cos(a)),z=project(cos(a),sin(a));
            cubic(p.x,p.y,q.x,q.y,i+1==n?X:z.x,i+1==n?Y:z.y);
        }
    }
    bool parse(Str s) {
        if(trim(s).empty())return true;
        Numbers n(s);char cmd=0,last=0;double cx=0,cy=0;
        while(!n.done()){
            if((*n.p>='a'&&*n.p<='z')||(*n.p>='A'&&*n.p<='Z'))cmd=*n.p++;
            if(!cmd)return false;
            const bool rel=cmd>='a';char type=rel?cmd-32:cmd;
            if(!last&&type!='M')return false;
            if(type=='Z'){close();cmd=0;last='Z';continue;}
            unsigned count=0;
            switch(type){
                case 'H':case 'V':count=1;break;
                case 'M':case 'L':case 'T':count=2;break;
                case 'S':case 'Q':count=4;break;
                case 'C':count=6;break;
                case 'A':count=7;break;
                default:return false;
            }
            double v[7];
            for(unsigned i=0;i<count;i++){
                if(type=='A'&&(i==3||i==4)){if(!n.flag(v[i]))return false;}
                else if(!n.read(v[i]))return false;
            }
            double dx=rel?x:0,dy=rel?y:0;
            if(type=='A')arc(v[0],v[1],v[2],v[3],v[4],v[5]+dx,v[6]+dy);
            else if(type=='H')line(dx+v[0],y);
            else if(type=='V')line(x,dy+v[0]);
            else {
                if(rel)for(unsigned j=0;j<count;j+=2){v[j]+=dx;v[j+1]+=dy;}
                if(type=='M'){move(v[0],v[1]);cmd=rel?'l':'L';}
                else if(type=='L')line(v[0],v[1]);
                else if(type=='C'){cubic(v[0],v[1],v[2],v[3],v[4],v[5]);cx=v[2];cy=v[3];}
                else if(type=='S'){
                    bool reflect=last=='C'||last=='S';
                    cubic(reflect?2*x-cx:x,reflect?2*y-cy:y,v[0],v[1],v[2],v[3]);cx=v[0];cy=v[1];
                }else if(type=='Q'){quad(v[0],v[1],v[2],v[3]);cx=v[0];cy=v[1];}
                else if(type=='T'){
                    bool reflect=last=='Q'||last=='T';
                    cx=reflect?2*x-cx:x;cy=reflect?2*y-cy:y;quad(cx,cy,v[0],v[1]);
                }
            }
            last=type;
        }
        return true;
    }
    bool poly(Str points,bool closed){
        Numbers n(points);double a,b;bool first=true;
        while(!n.done()){
            if(!n.read(a)||!n.read(b))return false;
            if(first)move(a,b);else line(a,b);first=false;
        }
        if(!first&&closed)close();return true;
    }
    void rect(double a,double b,double w,double h,double rx,double ry){
        if(w<=0||h<=0)return;
        rx=std::clamp(rx,0.,w/2);ry=std::clamp(ry,0.,h/2);
        if(rx==0||ry==0){move(a,b);line(a+w,b);line(a+w,b+h);line(a,b+h);close();return;}
        constexpr double c=0.5522847498307936;
        move(a+rx,b);line(a+w-rx,b);
        cubic(a+w-rx+c*rx,b,a+w,b+ry-c*ry,a+w,b+ry);
        line(a+w,b+h-ry);cubic(a+w,b+h-ry+c*ry,a+w-rx+c*rx,b+h,a+w-rx,b+h);
        line(a+rx,b+h);cubic(a+rx-c*rx,b+h,a,b+h-ry+c*ry,a,b+h-ry);
        line(a,b+ry);cubic(a,b+ry-c*ry,a+rx-c*rx,b,a+rx,b);close();
    }
};
inline void replay(CGContextRef ctx,const float *p,const float *end) {
    CGContextBeginPath(ctx);
    while(p<end){
        switch(int(*p++)){
            case Move: CGContextMoveToPoint(ctx,p[0],p[1]); p+=2;break;
            case Line: CGContextAddLineToPoint(ctx,p[0],p[1]);p+=2;break;
            case Quad: CGContextAddQuadCurveToPoint(ctx,p[0],p[1],p[2],p[3]);p+=4;break;
            case Cubic:CGContextAddCurveToPoint(ctx,p[0],p[1],p[2],p[3],p[4],p[5]);p+=6;break;
            case Close:CGContextClosePath(ctx);break;
        }
    }
}
} // namespace Meteor
