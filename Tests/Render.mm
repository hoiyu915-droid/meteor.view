#import "../Renderer.hpp"
#include <mach/mach.h>
using namespace Meteor;
static void stats(const char *what,double t){
 task_vm_info_data_t inf={};mach_msg_type_number_t n=TASK_VM_INFO_COUNT;
 task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&inf,&n);
 fprintf(stderr,"%s elapsed %.3f memory %.2f MiB\n",what,now()-t,inf.phys_footprint/1048576.0);
}
int main(int argc,char**argv){
 @autoreleasepool{
  if(argc<3)return 2;
  try{
   auto t=now();Document d(argv[1]);d.parse();stats("load",t);
   printf("%s via %s, %zu layers\n",argv[1],d.fast?"index":"native",d.layers.size());fflush(stdout);
   for(int i=0;i<2;i++){
    t=now();double k=i?16:1; Pixels pix(1500,std::max(1,(int)round(1500*d.height/d.width)));
    auto rect=CGRectMake((1-1/k)*d.width*.5,(1-1/k)*d.height*.5,d.width/k,d.height/k);
    std::vector<int> hidden;
    if(argc==3){for(size_t j=0;j<d.layers.size();j++)if(!d.layers[j].visible)hidden.push_back(j);}
    else {for(int arg=3;arg<argc;++arg)hidden.push_back(atoi(argv[arg]));}
    render(d,pix,rect,hidden);stats(i?"zoom 16x":"overview",t);
    CGImageRef img=CGBitmapContextCreateImage(pix.ctx);
    NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithCGImage:img];CGImageRelease(img);
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s-%d.png",argv[2],i] atomically:YES];
   }
  }catch(const std::exception &e){fprintf(stderr,"error %s\n",e.what());return 1;}
 }
}
