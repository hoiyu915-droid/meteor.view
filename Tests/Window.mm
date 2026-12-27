#import "../Browser.h"
#include <cstdio>
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL %s line %d\n",#x,__LINE__);return 1;} } while(0)
static BOOL waitUntil(BOOL(^done)(void),double timeout) {
    NSDate *end=[NSDate dateWithTimeIntervalSinceNow:timeout];
    while(!done()&&end.timeIntervalSinceNow>0){
        @autoreleasepool{[NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.035]];}
    }
    return done();
}
static BOOL ready(MVPage *d,double timeout=8){
    BOOL ok=waitUntil(^BOOL{return d.failure!=nil||(d.ready&&(d.detail||d.overview)&&!d.busy&&!d.firstLoad);},timeout);
    if(!ok||d.failure)fprintf(stderr,"Page failed or timed out %s: %s status=%s purpose=%s\n",d.url.lastPathComponent.UTF8String,
        d.failure.UTF8String?:"none",d.status.UTF8String?:"",d.purpose.UTF8String?:"");
    return ok&&!d.failure;
}
static void shot(MVApp *app,NSString *dir,NSString *name){
    @autoreleasepool{
        [app.window.contentView.superview layoutSubtreeIfNeeded];
        [app.window displayIfNeeded];
        NSView *v=app.window.contentView.superview;
        NSRect bounds=v.bounds;
        NSBitmapImageRep *rep=[v bitmapImageRepForCachingDisplayInRect:bounds];
        [v cacheDisplayInRect:bounds toBitmapImageRep:rep];
        NSString *file=[dir stringByAppendingPathComponent:[name stringByAppendingPathExtension:@"png"]];
        [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES];
    }
}
@interface MVGesture : NSObject
@property CGFloat magnification,scrollingDeltaX,scrollingDeltaY;
@property BOOL hasPreciseScrollingDeltas;
@property NSPoint locationInWindow;
@property NSEventModifierFlags modifierFlags;
@property NSEventPhase phase,momentumPhase;
@property(getter=isDirectionInvertedFromDevice) BOOL directionInvertedFromDevice;
@property CGFloat deltaX,deltaY;
@property NSTimeInterval timestamp;
@end
@implementation MVGesture
@end
#include "Browser.inc"
#include "Navigation.inc"
#include "Sidebar.inc"
#include "Reading.inc"
static int run(MVApp *app,NSString *out,NSString *base){
    [NSFileManager.defaultManager createDirectoryAtPath:out withIntermediateDirectories:YES attributes:nil error:nil];
    [app setup];[app layout];shot(app,out,@"00-empty");
    CHECK(sidebarChecks(app,out)==0);
    CHECK(browserChecks(app,out)==0);
    [app sample:nil];MVPage *sample=app.current;
    CHECK(ready(sample));CHECK(sample.layers.count==10);CHECK(sample.hidden.count==1);CHECK(sample.fit);
    [app refreshSidebar];[app layout];
    shot(app,out,@"01-layers");
    CHECK(!app.side.hidden);CHECK(NSWidth(app.canvas.frame)>600);CHECK(app.table.numberOfRows==10);
    CHECK(![sample visible:10]);CHECK([sample visible:8]);
    [sample toggle:8 solo:YES];CHECK(ready(sample));CHECK(sample.solo==8&&[sample visible:8]&&![sample visible:7]);
    app.canvas.backdrop=1;shot(app,out,@"02-solo");
    [sample toggle:8 solo:YES];CHECK(ready(sample));CHECK(sample.hidden.count==1&&sample.solo==-1);
    [sample toggle:3 solo:NO];CHECK(ready(sample));CHECK(![sample visible:4]&&![sample visible:5]);
    [sample toggle:4 solo:NO];CHECK(ready(sample));CHECK([sample visible:4]&&[sample visible:3]);
    [app restoreLayers:nil];CHECK(ready(sample));
    app.canvas.backdrop=0;
    [app.canvas zoomTo:2 around:NSMakePoint(NSMidX(app.canvas.bounds),NSMidY(app.canvas.bounds))];
    MVGesture *gesture=[MVGesture new];
    NSPoint at=NSMakePoint(NSMidX(app.canvas.bounds)+87,NSMidY(app.canvas.bounds)-64);
    gesture.locationInWindow=[app.canvas convertPoint:at toView:nil];gesture.magnification=.75;
    NSRect before=app.canvas.paper;double oldZoom=sample.scale;
    [app.canvas magnifyWithEvent:(NSEvent*)gesture];
    NSRect after=app.canvas.paper;CHECK(fabs(sample.scale-3.5)<.001);
    CHECK(fabs((at.x-before.origin.x)/oldZoom-(at.x-after.origin.x)/sample.scale)<.001);
    CHECK(fabs((at.y-before.origin.y)/oldZoom-(at.y-after.origin.y)/sample.scale)<.001);
    NSPoint c=sample.center;gesture.hasPreciseScrollingDeltas=YES;gesture.scrollingDeltaX=70;gesture.scrollingDeltaY=-105;
    [app.canvas scrollWheel:(NSEvent*)gesture];
    CHECK(fabs(sample.center.x-c.x+20)<.001&&fabs(sample.center.y-c.y-30)<.001);
    [app.canvas refine];CHECK(ready(sample));CHECK(sample.detail!=nil);shot(app,out,@"03-zoom");
    [app.canvas zoomTo:3.e6 around:at];CHECK(sample.scale==10000);[app.canvas refine];CHECK(ready(sample));
    [app fit:nil];CHECK(sample.fit);[app toggleSide:nil];CHECK(app.side.hidden);
    [app toggleSide:nil];CHECK(!app.side.hidden);
    puts("PASS nested visibility, solo, restore, pinch anchor, two-finger pan, zoom limit, fit and sidebar");fflush(stdout);
    NSSize win=app.window.frame.size;[app.window setContentSize:NSMakeSize(752,458)];[app layout];shot(app,out,@"04-compact");
    [app.window setFrame:NSMakeRect(0,0,win.width,win.height) display:NO];[app layout];
    [app closePage:sample];CHECK(!app.tabs.count&&!app.current);
    CHECK(stressBrowser(app,out)==0);
    CHECK(navigationChecks(app,out)==0);
    CHECK(gestureChecks(app,out)==0);
    if(!base.length)return 0;
    auto url=^(NSString *s){return [NSURL fileURLWithPath:[base stringByAppendingPathComponent:s]];};
    if([NSFileManager.defaultManager fileExistsAtPath:url(@"Books/海岸來信.epub").path]){
        CHECK(readingChecks(app,out,url(@"Books"))==0);
    }
    if([NSFileManager.defaultManager fileExistsAtPath:url(@"formats/Pages.pdf").path]){
        [app toggleFolders:nil];CHECK(app.browser.hidden);
        [app showBrowserAt:url(@"formats")];CHECK(galleryWait(app,16,12,14));
        CHECK(!app.current);shot(app,out,@"13-formats");
        [app.browser.filter selectItemWithTitle:@"PSD"];[app.browser updateResults:app.browser.filter];CHECK(galleryWait(app,4,4));
        [app.browser.filter selectItemWithTitle:@"PDF"];[app.browser updateResults:app.browser.filter];CHECK(galleryWait(app,1,1));
        [app.browser.filter selectItemWithTitle:@"TIFF"];[app.browser updateResults:app.browser.filter];CHECK(galleryWait(app,2,2));
        [app.browser.filter selectItemWithTitle:@"HEIF"];[app.browser updateResults:app.browser.filter];CHECK(galleryWait(app,1,1));
        puts("PASS preview wall for PDF, 4 PSD codecs, TIFF aliases and HEIF");fflush(stdout);
        [app application:NSApp openURLs:@[url(@"formats/Pages.pdf"),url(@"formats/Test-1.psd"),url(@"formats/Test.png")]];
        MVPage *pdf=app.current;CHECK(ready(pdf));CHECK(pdf.pages==2&&pdf.page==1);
        CHECK(!app.browser.hidden&&app.browser.foldersOnly&&app.side.hidden&&[selectedDirectory(app.browser) isEqual:url(@"formats").path]);
        CHECK(app.tabs.count==3);[app pageNext:nil];CHECK(ready(pdf));CHECK(pdf.page==2&&pdf.size.height==390);
        shot(app,out,@"05-pdf");[app pageBack:nil];CHECK(ready(pdf));CHECK(pdf.page==1);
        [app nextTab:nil];MVPage *psd=app.current;CHECK(ready(psd));CHECK(psd.layers.count==5);
        [psd toggle:2 solo:YES];CHECK(ready(psd));CHECK(psd.solo==2);shot(app,out,@"06-psd");
        [app nextTab:nil];CHECK(ready(app.current));CHECK(app.side.hidden&&!app.browser.hidden);
        [app prevTab:nil];CHECK(app.current==psd&&psd.solo==2);
        for(MVPage *d in [app.tabs copy])[app closePage:d];
        puts("PASS PDF pages of different sizes, PSD isolate, PNG and tab state");fflush(stdout);
    }
    if([NSFileManager.defaultManager fileExistsAtPath:url(@"layers/Wave-3.svg").path]){
        // Start a large preview, leave while it is working and reenter from history.
        [app openURLs:@[url(@"layers")]];CHECK(galleryWait(app,4,0));
        CHECK(waitUntil(^BOOL{return [[app.browser valueForKey:@"jobs"] count]>0;},2));
        CHECK(!app.current&&app.browsing);
        [app showBrowserAt:MVDemoFolder()];CHECK(galleryWait(app,12,10));
        [app pageBack:nil];CHECK(galleryWait(app,4,4,110));
        CHECK(!app.current&&app.browsing);shot(app,out,@"12-browser-large");
        NSMutableSet *paths=[NSMutableSet set];
        for(int i=0;i<4;i++)[paths addObject:[NSIndexPath indexPathForItem:i inSection:0]];
        app.browser.grid.selectionIndexPaths=paths;
        CHECK(app.browser.selectedFiles.count==4);CHECK(!app.tabs.count);
        [app.browser.grid keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
            modifierFlags:0 timestamp:0 windowNumber:app.window.windowNumber context:nil characters:@"\r"
            charactersIgnoringModifiers:@"\r" isARepeat:NO keyCode:36]];
        CHECK(app.tabs.count==4&&!app.browsing);
        puts("PASS cancelled preview, four 300 MiB thumbnails, multi-selection and Return");fflush(stdout);
        for(MVPage *page in app.tabs){CHECK(ready(page,90));CHECK(page.process.isRunning&&page.overview);CHECK(page.layers.count==6);}
        shot(app,out,@"07-four");
        [app cancel:nil];CHECK(app.browsing);CHECK(galleryWait(app,4,4,2));CHECK(app.browser.selectedFiles.count==4);
        [app toggleBrowser:nil];CHECK(!app.browsing&&app.tabs.count==4);
        MVPage *first=app.current;
        [app.canvas zoomTo:10000 around:NSMakePoint(NSMidX(app.canvas.bounds),NSMidY(app.canvas.bounds))];
        first.center=NSMakePoint(3013,1987);[app.canvas refine];CHECK(ready(first,10));CHECK(first.detail);
        shot(app,out,@"08-10000");
        [app nextTab:nil];[app fit:nil];[app prevTab:nil];CHECK(first==app.current&&first.scale==10000&&first.center.x==3013);
        [app fit:nil];[first toggle:5 solo:YES];CHECK(ready(first,15));CHECK(first.solo==5);
        __block NSImage *outImg=nil;__block BOOL received=NO;
        [first outputAtSize:NSMakeSize(900,600) handler:^(NSImage *img,NSString *err){outImg=img;received=YES;}];
        CHECK(waitUntil(^BOOL{return received;},12));CHECK(outImg&&outImg.size.width==900);
        CGImageRef cg=[outImg CGImageForProposedRect:NULL context:nil hints:nil];
        NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithCGImage:cg];
        CHECK([rep colorAtX:0 y:0].alphaComponent==0);CHECK([rep colorAtX:450 y:300].alphaComponent>.99);
        CHECK([[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[out stringByAppendingPathComponent:@"visible-only.png"] atomically:YES]);
        if([NSFileManager.defaultManager fileExistsAtPath:url(@"formats/Pages.pdf").path]){
            CHECK(MVPrintCheck(url(@"formats/Pages.pdf"),outImg,[NSURL fileURLWithPath:out isDirectory:YES]));
        }
        [first toggle:5 solo:YES];[app closePage:first];
        CHECK(app.tabs.count==3&&app.current.process.running);
        puts("PASS AppKit four resident 300 MiB documents, extreme zoom, tab switch, PNG visibility and cancel");fflush(stdout);
    }
    return 0;
}
int runAppTests(MVApp *app,NSString *out,NSString *fixtures){
    int result=run(app,out,fixtures);
    [app applicationWillTerminate:[NSNotification notificationWithName:NSApplicationWillTerminateNotification object:NSApp]];return result;
}
