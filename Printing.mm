#import "Viewer.h"
#import <PDFKit/PDFKit.h>
@interface MVPrintSheet : NSView
@property(nonatomic) NSImage *picture;
@end
@implementation MVPrintSheet
- (void)drawRect:(NSRect)rect{
    [NSColor.whiteColor setFill];NSRectFill(self.bounds);
    NSGraphicsContext.currentContext.imageInterpolation=NSImageInterpolationHigh;
    [_picture drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
}
@end
static NSPrintOperation *imageJob(NSImage *image,NSPrintInfo *info){
    info.horizontalPagination=NSPrintingPaginationModeFit;info.verticalPagination=NSPrintingPaginationModeFit;
    info.horizontallyCentered=YES;info.verticallyCentered=YES;
    NSSize s=image.size;
    info.orientation=s.width>s.height?NSPaperOrientationLandscape:NSPaperOrientationPortrait;
    NSSize paper=info.paperSize;
    double w=MAX(10,paper.width-info.leftMargin-info.rightMargin);
    double h=MAX(10,paper.height-info.topMargin-info.bottomMargin);
    if(w<30||h<30){w=540;h=720;}
    double scale=MIN(w/s.width,h/s.height);
    MVPrintSheet *view=[[MVPrintSheet alloc] initWithFrame:NSMakeRect(0,0,floor(s.width*scale),floor(s.height*scale))];
    view.picture=image;
    return [NSPrintOperation printOperationWithView:view printInfo:info];
}
static NSPrintOperation *pdfJob(NSURL *url,NSPrintInfo *info){
    PDFDocument *doc=[[PDFDocument alloc] initWithURL:url];
    if(!doc||doc.isLocked||!doc.allowsPrinting)return nil;
    return [doc printOperationForPrintInfo:info scalingMode:kPDFPrintPageScaleToFit autoRotate:YES];
}
static void presentPrint(NSPrintOperation *op,NSWindow *window){
    if(!op){MVAlert(window,@"無法準備列印",@"請確認檔案允許列印。");return;}
    op.showsPrintPanel=YES;op.showsProgressPanel=YES;
    op.printPanel.options|=NSPrintPanelShowsPageRange|NSPrintPanelShowsPreview|NSPrintPanelShowsOrientation|NSPrintPanelShowsPaperSize|NSPrintPanelShowsScaling;
    [op runOperationModalForWindow:window delegate:nil didRunSelector:NULL contextInfo:NULL];
}
void MVPrintPDF(NSURL *url,NSWindow *window){presentPrint(pdfJob(url,[NSPrintInfo.sharedPrintInfo copy]),window);}
void MVPrintImage(NSImage *image,NSWindow *window){presentPrint(imageJob(image,[NSPrintInfo.sharedPrintInfo copy]),window);}
// Self-test exercises pagination with file output only. Abort if AppKit chooses
// any destination other than these explicit temporary PDF files.
BOOL MVPrintCheck(NSURL *pdf,NSImage *image,NSURL *dir){
    for(int i=0;i<2;i++){
        NSURL *target=[dir URLByAppendingPathComponent:i?@"print-pages.pdf":@"print-image.pdf"];
        if([NSFileManager.defaultManager fileExistsAtPath:target.path])return NO;
        NSPrintInfo *info=[NSPrintInfo.sharedPrintInfo copy];
        info.jobDisposition=NSPrintSaveJob;
        info.dictionary[NSPrintJobSavingURL]=target;
        NSPrintOperation *op=i?pdfJob(pdf,info):imageJob(image,info);
        op.showsPrintPanel=NO;op.showsProgressPanel=NO;
        if(![op.printInfo.jobDisposition isEqual:NSPrintSaveJob]||![op.printInfo.dictionary[NSPrintJobSavingURL] isEqual:target])return NO;
        if(![op runOperation])return NO;
        PDFDocument *result=[[PDFDocument alloc] initWithURL:target];
        if(result.pageCount!=(i?2:1))return NO;
        printf("PASS print to PDF %lu pages\n",(unsigned long)result.pageCount);
    }
    return YES;
}
