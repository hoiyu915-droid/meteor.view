#pragma once
#include "Paint.hpp"
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <utility>
namespace Meteor {
struct File {
    int fd=-1; const char *ptr=nullptr;size_t size=0;
    explicit File(const char *file) {
        fd=open(file,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0) throw std::runtime_error("無法讀取檔案，請確認存取權限及檔案位置。");
        struct stat info={};
        if(fstat(fd,&info)||!S_ISREG(info.st_mode)||info.st_size<=0||info.st_size>1024LL*1024*1024){
            close(fd);fd=-1;throw std::runtime_error("請選擇非空白、大小在 1 GiB 以內的 SVG 檔案。");
        }
        size=info.st_size;
        ptr=(const char*)mmap(nullptr,size,PROT_READ,MAP_PRIVATE,fd,0);
        if(ptr==MAP_FAILED){close(fd);fd=-1;throw std::runtime_error("無法在記憶體中開啟檔案。");}
        madvise((void*)ptr,size,MADV_SEQUENTIAL);
    }
    void reset(){if(ptr){munmap((void*)ptr,size);ptr=nullptr;}if(fd>=0){close(fd);fd=-1;}}
    Str view()const{return Str(ptr,size);}
    File(const File&)=delete;
    ~File(){reset();}
};
struct Layer {
    std::string name;int parent=-1;bool visible=true;int depth=0;
    uint64_t objects=0;
};
struct Range { uint32_t a=0,b=0; };
struct Group {
    Range header;
    uint32_t parent=0,layer=0;
    bool force=false;
};
struct Run {Range bytes;uint32_t group,count;};
struct Item {
    Box bounds;uint32_t begin,end,paint,layer;
};
constexpr uint32_t BeginOpacity=UINT32_MAX,EndOpacity=UINT32_MAX-1,NativePaint=UINT32_MAX-2;
struct Scope {
    Paint paint;
    uint32_t layer=0,group=0;
    uint32_t start=0;
    // kind 0 = root or group, 1 = drawable branch, 2 = defs, 3 = excluded.
    int kind=0;bool skip=false,transparency=false,renamable=false,native=false;
};
inline bool hiddenByAttrs(Attributes a) {
    Str d=trim(a.get("display")),v=trim(a.get("visibility"));
    css(a.get("style"),[&](Str k,Str val){if(k=="display")d=val;if(k=="visibility")v=val;});
    return d=="none"||v=="hidden"||v=="collapse";
}
inline bool drawable(Str name){
    return name=="path"||name=="polyline"||name=="line"||name=="polygon"||name=="circle"||
           name=="ellipse"||name=="rect";
}
struct Document {
    File file;
    xmlParserCtxtPtr parser=nullptr;
    std::string error;
    std::string titleText;
    std::vector<Scope> stack;
    std::vector<Group> groups;
    std::vector<Run> runs,fragments;
    std::vector<std::string> nativeXML;
    size_t transparencyDepth=0;
    bool largeImage=false;
    std::vector<Range> defs;
    std::vector<Layer> layers;
    std::vector<Item> items;
    std::vector<float> commands;
    Palette palette;
    uint64_t count=0;
    bool fast=true,hasRoot=false,truncated=false;
    double width=0,height=0,uWidth=0,uHeight=0,diag=0;
    CGAffineTransform rootMap=CGAffineTransformIdentity;
    std::function<void(double)> progress;
    explicit Document(const char *path):file(path){}
    uint32_t position() const {
        long off=xmlByteConsumed(parser);
        if(off<0||size_t(off)>file.size)throw std::runtime_error("無法辨認 XML 的位置，請以 UTF-8 格式儲存。");
        return uint32_t(off);
    }
    Range opening(){
        uint32_t pos=position();
        if(pos>=file.size||(file.ptr[pos]!='>'&&file.ptr[pos]!='/'))
            throw std::runtime_error("無法辨認標籤，請確認 SVG 採用 UTF-8 編碼。");
        auto start=file.view().rfind('<',pos);
        if(start==Str::npos)throw std::runtime_error("標籤格式錯誤。");
        return {uint32_t(start),uint32_t(pos+(file.ptr[pos]=='/'?2:1))};
    }
    void setupRoot(Attributes a) {
        double x=0,y=0,w=0,h=0;
        Str box=a.get("viewBox");
        if(!box.empty()){
            Numbers n(box);
            if(!(n.read(x)&&n.read(y)&&n.read(w)&&n.read(h)&&w>0&&h>0))
                throw std::runtime_error("SVG 的 viewBox 沒有有效的寬高。");
        }
        width=length(a.get("width"),w>0?w:300,0);height=length(a.get("height"),h>0?h:150,0);
        if(width<=0&&height<=0){width=w>0?w:300;height=h>0?h:150;}
        if(width<=0)width=w>0?height*w/h:300;
        if(height<=0)height=h>0?width*h/w:150;
        if(!(width>=.001&&height>=.001&&width<=1.e9&&height<=1.e9))
            throw std::runtime_error("SVG 的畫布大小超出可檢視範圍。");
        uWidth=w>0?w:width;uHeight=h>0?h:height;diag=std::hypot(uWidth,uHeight)/sqrt(2.);
        if(w>0){
            double sx=width/w,sy=height/h,tx=0,ty=0;
            Str aspect=a.get("preserveAspectRatio");
            if(aspect.find("none")==Str::npos) {
                sx=sy=aspect.find("slice")==Str::npos?std::min(sx,sy):std::max(sx,sy);
                double ax=aspect.find("xMin")!=Str::npos?0:(aspect.find("xMax")!=Str::npos?1:.5);
                double ay=aspect.find("YMin")!=Str::npos?0:(aspect.find("YMax")!=Str::npos?1:.5);
                tx=(width-sx*w)*ax;ty=(height-sy*h)*ay;
            }
            rootMap=CGAffineTransformMake(sx,0,0,sy,tx-sx*x,ty-sy*y);
        }
    }
    void complex(){
        if(!fast)return; fast=false;fragments.clear();nativeXML.clear();
        std::vector<Item>().swap(items);std::vector<float>().swap(commands);palette=Palette();
    }
    void classifySpecial(Scope &node,Str name){
        // Use a native SVG fragment only when its effects are local to the
        // element. Group transparency and document styles need shared state.
        if(file.size<(1024*1024)||transparencyDepth!=0||fragments.size()>=96||
           !(drawable(name)||name=="text"||name=="image")){complex();return;}
        node.native=true;
        if(name=="image")largeImage=true;
    }
    void safety(Str name,Attributes a){
        if(name=="script"||name=="foreignObject"||name=="iframe"||name=="object"||name=="embed")
            throw std::runtime_error("這個檔案包含指令碼或內嵌網頁，為安全起見已停止載入。");
        for(int i=0;i<a.count;i++){
            Str k=a.name(i),v=trim(a.value(i));
            if(k=="href"||k=="src"){
                if(name=="a")continue;
                if(!v.empty()&&v[0]!='#'&&!starts(v,"data:image/png;base64,")&&!starts(v,"data:image/jpeg;base64,")&&
                     !starts(v,"data:image/gif;base64,")&&!starts(v,"data:image/webp;base64,"))
                    throw std::runtime_error("這個 SVG 使用外部資源。請先將圖片嵌入 SVG，然後重新開啟。");
            }else if(k=="base"||starts(k,"on"))throw std::runtime_error("這個 SVG 含有不支援的事件或外部路徑。");
            else if(k!="d"&&k!="points"&&v.size()>4&&(v.find("url(")!=Str::npos||v.find("@import")!=Str::npos))
                checkCSS(v);
        }
    }
    static void checkCSS(Str s){
        auto text=lower(s);s=text;
        if(s.find("@import")!=Str::npos)throw std::runtime_error("無法載入外部樣式表。");
        while(true){
            auto i=s.find("url(");if(i==Str::npos)break;
            s=trim(s.substr(i+4));
            if(!s.empty()&&(s[0]=='\''||s[0]=='\"'))s.remove_prefix(1);
            if(s.empty()||s[0]!='#')throw std::runtime_error("無法載入外部樣式資源。");
        }
    }
    void start(Str name,Attributes a){
        if(stack.size()>=256||a.count>4096)throw std::runtime_error("SVG 的巢狀結構或屬性過多。");
        safety(name,a);
        if(stack.empty()){
            if(name!="svg"||hasRoot)throw std::runtime_error("這不是有效的 SVG 圖片。");
            hasRoot=true;setupRoot(a);
            layers.push_back({"未分組",-1,true,0,0});
            groups.push_back({opening(),0,0,false});
            Scope root;root.paint.matrix=rootMap;
            if(!root.paint.apply(a,diag)||root.paint.opacity!=1)complex();
            stack.push_back(root);return;
        }
        Scope &base=stack.back();Scope node;
        node.group=base.group;node.layer=base.layer;node.skip=base.skip;
        if(base.kind!=0){if(name=="style")complex();node.kind=3;stack.push_back(node);return;}
        if(name=="title"||name=="desc"||name=="metadata"||name=="namedview"){
            node.kind=3;
            if(name=="title"&&base.layer&&base.renamable){node.renamable=true;titleText.clear();}
        }else if(name=="defs"||name=="style"||name=="symbol"||name=="linearGradient"||
            name=="radialGradient"||name=="clipPath"||name=="pattern"||name=="mask"||
            name=="filter"||name=="marker"){
            node.kind=2;node.start=opening().a;
            if(name=="style")complex();
        }else if(name=="g"||name=="a"){
            node.paint=base.paint;node.paint.opacity=1;
            if(fast&&!node.paint.apply(a,diag))complex();
            auto start=opening();
            Str label=trim(a.get("label"));if(label.empty())label=trim(a.get("data-name"));
            if(label.empty())label=trim(a.get("data-layer-name"));if(label.empty())label=trim(a.get("data-layer"));if(label.empty())label=trim(a.get("aria-label"));
            if(label.empty())label=trim(a.get("id"));
            bool hidden=hiddenByAttrs(a);
            bool expose=stack.size()==1||!label.empty()||a.get("groupmode")=="layer"||hidden;
            if(expose&&layers.size()>=4097){expose=false;truncated=true;}
            if(expose){
                int parent=base.layer?int(base.layer):-1;
                int depth=parent>=0?layers[parent].depth+1:0;
                if(label.size()>256)label=label.substr(0,256);
                node.layer=uint32_t(layers.size());node.renamable=label.empty()||label==a.get("id");
                layers.push_back({label.empty()?"群組 "+std::to_string(node.layer):std::string(label),parent,!hidden,depth,0});
            }else if(hidden)node.skip=true;
            node.group=uint32_t(groups.size());
            groups.push_back({start,base.group,node.layer,expose&&hidden});
            if(fast&&node.paint.opacity<1&&!node.skip){
                items.push_back({{},BeginOpacity,0,palette.intern(node.paint),node.layer});
                node.transparency=true;transparencyDepth++;node.paint.opacity=1;
            }
        }else{
            node.kind=1; node.start=opening().a;
            count++; layers[node.layer].objects++;
            if(fast&&!node.skip&&!hiddenByAttrs(a)){
                Paint p=base.paint;p.opacity=1;
                if(!drawable(name)||!p.apply(a,diag)||(p.hasFill()&&p.hasStroke()&&p.opacity!=1))
                    classifySpecial(node,name);
                else if((p.hasFill()||p.hasStroke())&&p.opacity>0){
                    uint32_t begin=uint32_t(commands.size());Path path(commands);
                    if(!shape(path,name,a,uWidth,uHeight))complex();
                    else if(!path.bounds.empty()){
                        if(p.hasStroke())path.bounds.expand(p.width*.5*(p.join==0?p.miter:1.42));
                        Box bounds=path.bounds.map(p.matrix);
                        items.push_back({bounds,begin,uint32_t(commands.size()),palette.intern(p),node.layer});
                    }else commands.resize(begin);
                }
            }
        }
        if(commands.size()>320000000||items.size()>18000000||groups.size()>3000000||
           palette.paints.size()>7000000)throw std::runtime_error("圖形數量超出此版本的記憶體限制。");
        stack.push_back(node);
    }
    void end(){
        if(stack.empty())throw std::runtime_error("SVG 的群組結尾不正確。");
        Scope &node=stack.back();
        if(node.kind==3&&node.renamable&&!trim(titleText).empty()){
            layers[node.layer].name=std::string(trim(titleText));titleText.clear();
        }
        if(node.transparency)transparencyDepth--;
        if(node.transparency&&fast)items.push_back({{},EndOpacity,0,0,node.layer});
        if(node.kind==2){defs.push_back({node.start,position()});}
        if(node.kind==1&&!node.skip){
            uint32_t last=position();
            if(last<=node.start)throw std::runtime_error("無法讀取圖形資料。");
            if(fast&&node.native){
                if(last-node.start>4*1024*1024)complex();
                else{
                    items.push_back({{},NativePaint,uint32_t(fragments.size()),0,node.layer});
                    fragments.push_back({{node.start,last},node.group,1});
                }
            }
            if(!runs.empty()&&runs.back().group==node.group&&runs.back().count<8500&&
               runs.back().bytes.b<=node.start&&node.start-runs.back().bytes.b<=32&&
               last-runs.back().bytes.a<=1536*1024&&trim(file.view().substr(runs.back().bytes.b,node.start-runs.back().bytes.b)).empty()){
                runs.back().bytes.b=last;runs.back().count++;
            }else runs.push_back({{node.start,last},node.group,1});
        }
        stack.pop_back();
    }
    void fail(const char *msg) {
        if(error.empty())error=msg;
        if(parser)xmlStopParser(parser);
    }
    static void onStart(void*user,const xmlChar*name,const xmlChar*,const xmlChar*,int,const xmlChar**,int count,int,const xmlChar**attrs) {
        auto self=(Document*)user;
        try{self->start((const char*)name,{count,attrs});}catch(const std::exception &e){self->fail(e.what());}
    }
    static void onEnd(void*user,const xmlChar*,const xmlChar*,const xmlChar*) {
        auto self=(Document*)user;
        try{self->end();}catch(const std::exception &e){self->fail(e.what());}
    }
    void parse() {
        if(file.size>=2&&((unsigned char)file.ptr[0]>=0xfe||(unsigned char)file.ptr[1]>=0xfe))
            throw std::runtime_error("請將 SVG 轉為 UTF-8 編碼。");
        size_t hint=file.size;
        items.reserve(std::min<size_t>(4500000,hint/76+128));commands.reserve(std::min<size_t>(110000000,hint/9+256));
        stack.reserve(64);
        xmlSAXHandler sax={};
        sax.initialized=XML_SAX2_MAGIC;sax.startElementNs=onStart;sax.endElementNs=onEnd;
        sax.characters=[](void *u,const xmlChar *ch,int len){
            auto *self=(Document*)u;
            if(!self->stack.empty()&&self->stack.back().kind==3&&self->stack.back().renamable&&len>0&&
               self->titleText.size()+size_t(len)<512)self->titleText.append((const char*)ch,size_t(len));
        };
        sax.entityDecl=[](void *u,const xmlChar*,int,const xmlChar*,const xmlChar*,xmlChar*) {
            ((Document*)u)->fail("為避免讀取外部資料，不支援 XML 自訂實體。");
        };
        sax.resolveEntity=[](void *u,const xmlChar*,const xmlChar*)->xmlParserInputPtr{
            ((Document*)u)->fail("SVG 使用外部 XML 資料，已停止載入。");return nullptr;
        };
        sax.getEntity=[](void*,const xmlChar *name)->xmlEntityPtr{return xmlGetPredefinedEntity(name);};
        sax.processingInstruction=[](void *u,const xmlChar *name,const xmlChar*){
            if(Str((const char*)name)=="xml-stylesheet")((Document*)u)->fail("不載入外部樣式表。");
        };
        parser=xmlCreatePushParserCtxt(&sax,this,nullptr,0,nullptr);
        if(!parser)throw std::runtime_error("無法啟動 XML 解碼器。");
        xmlCtxtUseOptions(parser,XML_PARSE_NONET|XML_PARSE_HUGE|XML_PARSE_COMPACT|XML_PARSE_NOERROR|XML_PARSE_NOWARNING);
        int rc=0;size_t n=0,next=0;
        while(n<file.size&&rc==0&&error.empty()){
            size_t len=std::min<size_t>(file.size-n,256*1024);
            rc=xmlParseChunk(parser,file.ptr+n,(int)len,0);n+=len;
            if(progress&&n>=next){progress(double(n)/file.size);next=n+4*1024*1024;}
        }
        if(!rc&&error.empty())rc=xmlParseChunk(parser,nullptr,0,1);
        if(!hasRoot||!parser->wellFormed||!stack.empty()||rc){
            if(error.empty())error="SVG 結構不完整，請檢查第 "+std::to_string(xmlSAX2GetLineNumber(parser))+" 行附近。";
        }
        xmlDocPtr d=parser->myDoc;
        xmlFreeParserCtxt(parser);parser=nullptr;if(d)xmlFreeDoc(d);
        if(!error.empty())throw std::runtime_error(error);
        for(size_t i=layers.size();i-->1;){
            if(layers[i].parent>=0)layers[layers[i].parent].objects+=layers[i].objects;
        }
        if(layers.size()==1)layers[0].name="全部內容";
        palette.lookup.clear();palette.lookup.rehash(0);
        if(fast&&fragments.empty()){
            file.reset();std::vector<Run>().swap(runs);std::vector<Group>().swap(groups);
        }else{
            madvise((void*)file.ptr,file.size,MADV_NORMAL);
            for(auto r:defs){
                auto data=file.view().substr(r.a,r.b-r.a);
                if(data.find("@import")!=Str::npos||data.find("url(")!=Str::npos)checkCSS(data);
            }
        }
    }
    std::vector<uint8_t> visible(const std::vector<int>&hidden)const{
        std::vector<uint8_t> v(layers.size(),1);
        for(int i:hidden)if(i>=0&&size_t(i)<v.size())v[i]=0;
        for(size_t i=1;i<v.size();i++){
            int parent=layers[i].parent;
            if(parent>=0&&!v[parent])v[i]=0;
        }
        return v;
    }
};
} // namespace Meteor
