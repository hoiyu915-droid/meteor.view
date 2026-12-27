#import "Viewer.h"
#include <string.h>
#ifdef VIEWER_TEST
extern int runAppTests(MVApp *app,NSString *out,NSString *fixtures);
#endif
int main(int argc,const char **argv){
    @autoreleasepool{
        if((argc==3||argc==4)&&!strcmp(argv[1],"--worker"))return MeteorWorker(argv[2],argc==4?atoi(argv[3]):28);
        if(argc==3&&!strcmp(argv[1],"--thumbnail"))return MeteorThumbnail(argv[2]);
        [NSApplication sharedApplication];
        if(argc>=3&&!strcmp(argv[1],"--associations")){
            [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
            return MVAssociations([NSString stringWithUTF8String:argv[2]],argc==4?[NSString stringWithUTF8String:argv[3]]:nil);
        }
        __attribute__((objc_precise_lifetime)) MVApp *app=[MVApp new];
#ifdef VIEWER_TEST
        if(argc==4&&!strcmp(argv[1],"--run-tests")){
            [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
            app.testing=YES;
            return runAppTests(app,[NSString stringWithUTF8String:argv[2]],[NSString stringWithUTF8String:argv[3]]);
        }
#endif
        NSApp.delegate=app;[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];[NSApp run];
        return 0;
    }
}
