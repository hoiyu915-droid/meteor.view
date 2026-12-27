#import "Media.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>
#include <mach/mach.h>
#include <signal.h>
#include <sandbox.h>
using namespace Meteor;

static double footprint(){
    task_vm_info_data_t info={};mach_msg_type_number_t n=TASK_VM_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&info,&n)!=KERN_SUCCESS)return 0;
    return info.phys_footprint/1048576.;
}
static void emit(NSDictionary *header,Pixels *frame=nullptr){
    NSData *json=[NSJSONSerialization dataWithJSONObject:header options:0 error:nil];
    if(!json||fwrite(json.bytes,1,json.length,stdout)!=json.length||fputc('\n',stdout)==EOF)_exit(0);
    if(frame&&fwrite(frame->bytes(),1,frame->size(),stdout)!=frame->size())_exit(0);
    if(fflush(stdout))_exit(0);
}
static NSString *asText(const std::string &s){
    return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding]?:@"圖層";
}
struct Requests {
    std::mutex lock;std::condition_variable cv;std::string pending;
    std::atomic<uint64_t> generation{0};
    void readLoop(){
        char *line=nullptr;size_t capacity=0;
        while(true){
            ssize_t n=getline(&line,&capacity,stdin);
            if(n<=0||n>131072)_exit(0);
            {std::lock_guard<std::mutex> guard(lock);generation++;pending.assign(line,n);}
            cv.notify_one();
        }
    }
    std::pair<uint64_t,std::string> next(){
        std::unique_lock<std::mutex> guard(lock);cv.wait(guard,[this]{return !pending.empty();});
        auto job=std::make_pair(generation.load(),std::string());pending.swap(job.second);return job;
    }
};
static void drawRequest(Document&doc,Requests&requests,uint64_t gen,NSDictionary *job){
    NSNumber *ticket=job[@"id"];
    int w=[job[@"w"] intValue],h=[job[@"h"] intValue];
    CGRect rect=CGRectMake([job[@"x"] doubleValue],[job[@"y"] doubleValue],[job[@"width"] doubleValue],[job[@"height"] doubleValue]);
    std::vector<int> hidden;for(NSNumber *idx in job[@"hidden"])hidden.push_back(idx.intValue);
    double started=now(),last=started;
    auto publish=[&](Pixels &p,NSString *event,double value){
        emit(@{@"event":event,@"id":ticket,@"w":@(p.w),@"h":@(p.h),@"bytes":@(p.size()),
               @"fraction":@(value),@"seconds":@(now()-started),@"memory":@(footprint())},&p);
    };
    if([job[@"draft"] boolValue]&&doc.fast&&doc.items.size()>=220000&&rect.size.width>=doc.width*.25){
        double scale=std::min(1.,850./std::max(w,h));
        Pixels preview(std::max(1,int(w*scale)),std::max(1,int(h*scale)));
        size_t stride=std::max<size_t>(2,doc.items.size()/72000);
        if(!render(doc,preview,rect,hidden,[&](double,bool){return requests.generation.load()==gen;},stride))return;
        if(requests.generation.load()!=gen)return;
        publish(preview,@"draft",.01);
    }
    Pixels pixels(w,h);
    auto feedback=[&](double fraction,bool partial){
        if(requests.generation.load()!=gen)return false;
        if(partial&&!doc.fast&&[job[@"draft"] boolValue]){
            CGContextFlush(pixels.ctx);publish(pixels,@"draft",fraction);last=now();
        }else if(now()-last>.16){
            emit(@{@"id":ticket,@"event":@"drawing",@"fraction":@(fraction)});last=now();
        }
        return requests.generation.load()==gen;
    };
    int threads=[job[@"background"] boolValue]?2:4;
    if(render(doc,pixels,rect,hidden,feedback,1,threads)&&requests.generation.load()==gen)
        publish(pixels,@"frame",1);
}
static void offline(){
    signal(SIGPIPE,SIG_DFL);
    // This helper has no network use. Restrict network access in the child only.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    char *why=nullptr;int result=sandbox_init(kSBXProfileNoNetwork,SANDBOX_NAMED,&why);
    if(why)sandbox_free_error(why);
#pragma clang diagnostic pop
    if(result!=0)throw std::runtime_error("無法啟動離線繪圖程序。");
}
static int run(const char*path,int fontSize){
    offline();
    auto requests=std::make_shared<Requests>();
    std::thread([requests]{requests->readLoop();}).detach();
    auto url=[NSURL fileURLWithFileSystemRepresentation:path isDirectory:NO relativeToURL:nil];
    bool svg=[url.pathExtension.lowercaseString isEqual:@"svg"];
    std::unique_ptr<Document> doc;
    std::unique_ptr<Media> media;
    double started=now(),last=started;
    NSMutableArray *list=[NSMutableArray array];
    double width=0,height=0;uint64_t bytes=0;
    if(svg){
        doc=std::make_unique<Document>(path);
        doc->progress=[&](double p){
            if(now()-last>.12){emit(@{@"event":@"loading",@"fraction":@(p)});last=now();}
        };
        doc->parse();prepareFragments(*doc);doc->progress={};width=doc->width;height=doc->height;bytes=doc->file.size;
    }else{
        media=std::make_unique<Media>(path,false,fontSize);
        auto size=media->size(1);width=size.width;height=size.height;bytes=media->bytes;
    }
    auto layers=svg?&doc->layers:(media->psd?&media->psd->list:nullptr);
    if(layers)for(size_t i=0;i<layers->size();i++){
        auto &l=(*layers)[i];if(svg&&!i&&!l.objects&&layers->size()>1)continue;
        [list addObject:@{@"name":asText(l.name),@"index":@(i),@"parent":@(l.parent),@"depth":@(l.depth),
                         @"visible":@(l.visible),@"objects":@(l.objects)}];
    }
    emit(@{@"event":@"ready",@"w":@(width),@"h":@(height),@"size":@(bytes),
           @"objects":@(svg?doc->count:0),@"nativeFragments":@(svg?doc->nativeXML.size():0),@"layers":list,@"fast":@(svg&&doc->fast),
           @"truncated":@(svg&&doc->truncated),@"pages":@(svg?1:media->pages),
           @"format":svg?@"SVG":media->format,@"animated":@(!svg&&media->animated),
           @"book":(!svg&&media->book)?media->book->metadata():@{},
           @"printable":@(svg||!media->pdf||CGPDFDocumentAllowsPrinting(media->pdf)),
           @"copyable":@(svg||!media->pdf||CGPDFDocumentAllowsCopying(media->pdf)),
           @"seconds":@(now()-started),@"memory":@(footprint())});
    while(true){
        @autoreleasepool{
            auto job=requests->next();
            NSData *json=[NSData dataWithBytesNoCopy:job.second.data() length:job.second.size() freeWhenDone:NO];
            NSDictionary *params=[NSJSONSerialization JSONObjectWithData:json options:0 error:nil];
            if(![params isKindOfClass:NSDictionary.class]||![params[@"id"] isKindOfClass:NSNumber.class])return 2;
            if([params[@"op"] isEqual:@"cancel"])continue;
            try{
                if(svg)drawRequest(*doc,*requests,job.first,params);
                else {
                    int page=std::max(1,[params[@"page"] intValue]);NSNumber *ticket=params[@"id"];
                    if([params[@"op"] isEqual:@"reflow"]&&media->book&&media->book->canResize){
                        int chosen=media->book->layout([params[@"font"] intValue],page);
                        media->pages=media->book->pages();
                        auto size=media->size(chosen);
                        emit(@{@"event":@"page",@"w":@(size.width),@"h":@(size.height),@"page":@(chosen),
                               @"pages":@(media->pages),@"book":media->book->metadata(),@"id":ticket});continue;
                    }
                    if([params[@"op"] isEqual:@"page"]){
                        auto size=media->size(page);
                        emit(@{@"event":@"page",@"w":@(size.width),@"h":@(size.height),@"page":@(page),@"id":ticket});continue;
                    }
                    double t=now();
                    Pixels result([params[@"w"] intValue],[params[@"h"] intValue]);
                    CGRect rect=CGRectMake([params[@"x"] doubleValue],[params[@"y"] doubleValue],
                                          [params[@"width"] doubleValue],[params[@"height"] doubleValue]);
                    std::vector<int> hidden;for(NSNumber *index in params[@"hidden"])hidden.push_back(index.intValue);
                    if(media->draw(result,page,rect,hidden,[&](double,bool){return requests->generation.load()==job.first;})
                       &&requests->generation.load()==job.first)
                        emit(@{@"event":@"frame",@"id":ticket,@"w":@(result.w),@"h":@(result.h),
                               @"bytes":@(result.size()),@"seconds":@(now()-t),@"memory":@(footprint())},&result);
                }
            }
            catch(const std::exception&e){emit(@{@"event":@"renderError",@"id":params[@"id"],@"error":asText(e.what())});}
        }
    }
}
int MeteorWorker(const char *path,int fontSize) {
    @autoreleasepool{
        @try {
            try{return run(path,fontSize);}
            catch(const std::exception&e){emit(@{@"event":@"error",@"error":asText(e.what())});return 1;}
        }@catch(NSException *e){
            emit(@{@"event":@"error",@"error":@"無法顯示此檔案，請檢查檔案格式及內容是否完整。"});return 1;
        }
    }
}
#ifdef WORKER_TEST
int main(int argc,const char**argv){return argc==2?MeteorWorker(argv[1],28):2;}
#endif

// Thumbnail subprocesses intentionally have no navigation or document UI.
// They return a small PNG over stdout, and never create or modify source files.
int MeteorThumbnail(const char *path){
    @autoreleasepool{
        @try{try{
            alarm(55);offline();
            NSURL *url=[NSURL fileURLWithFileSystemRepresentation:path isDirectory:NO relativeToURL:nil];
            bool svg=[url.pathExtension.lowercaseString isEqual:@"svg"];
            std::unique_ptr<Document>doc;std::unique_ptr<Media>media;
            double w=0,h=0;std::vector<int> hidden;
            if(svg){
                doc=std::make_unique<Document>(path);
                doc->parse();prepareFragments(*doc);
                w=doc->width;h=doc->height;
                for(size_t i=0;i<doc->layers.size();++i)if(!doc->layers[i].visible)hidden.push_back(int(i));
            }else{
                media=std::make_unique<Media>(path,true);
                auto size=media->size(1);w=size.width;h=size.height;
                if(media->pdf&&!CGPDFDocumentAllowsCopying(media->pdf))return 3;
                if(media->psd)for(size_t i=0;i<media->psd->list.size();i++)if(!media->psd->list[i].visible)hidden.push_back(int(i));
            }
            // Sharper previews for an expanded Retina grid. Cap work on
            // particularly large files and avoid upscaling tiny bitmaps.
            uint64_t bytes=svg?doc->file.size:media->bytes;
            double scale=(bytes>=20*1024*1024?480.:960.)/std::max(w,h);
            if(!svg&&!media->pdf)scale=std::min(1.,scale);
            Pixels pixels(std::max(1,int(round(w*scale))),std::max(1,int(round(h*scale))));
            CGRect r=CGRectMake(0,0,w,h);
            if(svg)render(*doc,pixels,r,hidden,{},1,3);else media->draw(pixels,1,r,hidden,{});
            auto cg=CGBitmapContextCreateImage(pixels.ctx);if(!cg)return 2;
            NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithCGImage:cg];CGImageRelease(cg);
            NSData *png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];if(!png)return 2;
            return fwrite(png.bytes,1,png.length,stdout)==png.length?0:2;
        }catch(const std::exception&){return 2;}}@catch(NSException *e){return 2;}
    }
}
