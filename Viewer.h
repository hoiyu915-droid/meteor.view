#pragma once
#import <Cocoa/Cocoa.h>
#import "BookTypes.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <ImageIO/ImageIO.h>
@class MVApp, MVPage, MVCanvas, MVBrowser;
extern int MeteorThumbnail(const char *path);
extern int MeteorWorker(const char *path,int fontSize);
static const CGFloat MVMaxZoom=10000.;
static inline CGFloat MVClamp(CGFloat v,CGFloat l,CGFloat h){return MIN(h,MAX(l,v));}
static inline NSString *MVPercent(double zoom){
    double p=100*zoom;
    return [NSString stringWithFormat:p>=100||fabs(p-round(p))<.000001?@"%.0f%%":(p>=1?@"%.1f%%":@"%.4g%%"),p];
}
static inline NSString *MVNumber(long long v) {
    return [NSNumberFormatter localizedStringFromNumber:@(v) numberStyle:NSNumberFormatterDecimalStyle];
}
static inline NSColor *MVRGB(unsigned rgb){
    return [NSColor colorWithSRGBRed:(rgb>>16&255)/255. green:(rgb>>8&255)/255. blue:(rgb&255)/255. alpha:1];
}
static inline NSColor *MVTint(void){return [NSColor colorWithSRGBRed:.065 green:.49 blue:.58 alpha:1];}
static inline NSImage *MVSymbol(NSString *name,CGFloat pt){
    NSImage *symbol=[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil];
    return [symbol imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:pt weight:NSFontWeightMedium]];
}
static inline NSTextField *MVLabel(NSString *s,CGFloat pt,NSFontWeight weight){
    NSTextField *label=[NSTextField labelWithString:s];label.font=[NSFont systemFontOfSize:pt weight:weight];
    label.lineBreakMode=NSLineBreakByTruncatingTail;label.maximumNumberOfLines=1;label.drawsBackground=NO;
    return label;
}
static inline NSButton *MVButton(NSString *symbol,NSString *a11y,id target,SEL action){
    NSButton *b=[NSButton buttonWithImage:MVSymbol(symbol,15) target:target action:action];
    b.toolTip=a11y;[b setAccessibilityLabel:a11y];b.bordered=NO;b.imagePosition=NSImageOnly;
    b.bezelStyle=NSBezelStyleRegularSquare;b.focusRingType=NSFocusRingTypeNone;
    b.contentTintColor=NSColor.labelColor;return b;
}
static inline void MVLine(NSRect rect){[NSColor.separatorColor setFill];NSRectFillUsingOperation(rect,NSCompositingOperationSourceOver);}
static inline NSRect MVDocRect(NSSize size){return NSMakeRect(0,0,size.width,size.height);}
static inline NSString *MVFileSize(long long bytes){
    return [NSByteCountFormatter stringFromByteCount:bytes countStyle:NSByteCountFormatterCountStyleFile];
}
static inline BOOL MVIsDark(NSView *view){
    return [[view.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]] isEqual:NSAppearanceNameDarkAqua];
}
NSArray<NSDictionary*> *MVTypes(void);
NSArray<UTType*> *MVContentTypes(void);
BOOL MVSupported(NSURL *url);
int MVAssociations(NSString *command,NSString *file);
void MVShowTypes(NSWindow *parent);
NSURL *MVOriginalApplication(NSURL *url);
void MVPrintPDF(NSURL *url,NSWindow *window);
void MVPrintImage(NSImage *image,NSWindow *window);
BOOL MVPrintCheck(NSURL *pdf,NSImage *image,NSURL *dir);
void MVAlert(NSWindow *window,NSString *headline,NSString *details);
@interface MVPage : NSObject
@property(nonatomic,weak) MVApp *owner;
@property(nonatomic) NSURL *url;
@property(nonatomic,readonly) BOOL pdf,book,paged,hasSidebar;
@property(nonatomic,readonly) NSArray<NSDictionary*> *chapters;
@property(nonatomic,readonly) NSInteger chapterIndex;
@property(nonatomic) NSInteger bookPoint;
@property(nonatomic,copy) NSArray<NSURL*> *imageOrder;
@property(nonatomic) NSInteger imageIndex;
@property(nonatomic) BOOL fromGallery,revealOnReturn;
@property(nonatomic) NSTask *process;
@property(nonatomic) NSFileHandle *input;
@property(nonatomic) NSMutableIndexSet *hidden,*collapsed,*savedHidden;
@property(nonatomic) NSInteger solo;
@property(nonatomic) NSArray<NSDictionary*> *layers;
@property(nonatomic) NSDictionary *info;
@property(nonatomic) NSSize size;
@property(nonatomic) NSPoint center;
@property(nonatomic) double scale,progress;
@property(nonatomic) BOOL fit,loading,started,ready,busy,draft,closed,awaitingPage,firstLoad,needOverview;
@property(nonatomic) NSString *failure,*status,*purpose;
@property(nonatomic) NSImage *overview,*detail;
@property(nonatomic) NSRect detailRect,requestRect;
@property(nonatomic) NSInteger ticket,page,pages;
@property(nonatomic) CGFloat requestScale,detailScale,overviewScale;
@property(nonatomic) NSInteger touch;
@property(nonatomic,copy) void (^outputHandler)(NSImage *,NSString *);
- (instancetype)initWithURL:(NSURL*)url owner:(MVApp*)owner;
- (void)start;
- (void)stop;
- (void)reload;
- (void)choosePage:(NSInteger)page;
- (void)chooseBookPoint:(NSInteger)point;
- (void)setOriginalLayers;
- (BOOL)visible:(NSInteger)index;
- (void)toggle:(NSInteger)index solo:(BOOL)solo;
- (void)requestOverview;
- (void)requestDetail:(NSRect)rect density:(double)scale;
- (void)outputAtSize:(NSSize)dimensions handler:(void (^)(NSImage*,NSString*))handler;
- (void)cancelOutput;
- (void)refreshLayers;
@end
@interface MVCanvas : NSView<NSDraggingDestination>
@property(nonatomic,weak) MVApp *owner;
@property(nonatomic,weak) MVPage *document;
@property(nonatomic) NSInteger backdrop;
@property(nonatomic) BOOL dropping,panning;
@property(nonatomic) NSPoint dragPoint,dragCenter;
@property(nonatomic) NSTimer *timer;
@property(nonatomic) NSButton *openButton,*sampleButton,*retryButton;
- (BOOL)allowsPageSwipe;
- (void)resetPageGesture;
- (void)applyFit;
- (void)zoomTo:(double)scale around:(NSPoint)cursor;
- (void)panBy:(NSPoint)delta;
- (void)constrain;
- (void)schedule;
- (void)refine;
- (void)sync;
- (NSRect)paper;
@end
@interface MVApp : NSObject<NSApplicationDelegate,NSWindowDelegate,NSTableViewDataSource,NSTableViewDelegate,NSMenuItemValidation,NSToolbarDelegate,NSSearchFieldDelegate,NSTextFieldDelegate>
@property(nonatomic) NSWindow *window;
@property(nonatomic) MVCanvas *canvas;
@property(nonatomic) MVBrowser *browser;
@property(nonatomic) BOOL browsing,backToBrowser;
@property(nonatomic) NSToolbar *viewerBar,*browserBar;
@property(nonatomic) NSView *root,*tabBar,*footer,*sideBody,*sideHeader;
@property(nonatomic) NSVisualEffectView *side;
@property(nonatomic) NSScrollView *layerScroll,*tabScroll;
@property(nonatomic) NSTableView *table;
@property(nonatomic) NSMutableArray<MVPage*> *tabs;
@property(nonatomic) NSMutableArray<NSURL*> *early;
@property(nonatomic) NSArray<NSDictionary*> *rows;
@property(nonatomic) MVPage *current;
@property(nonatomic) NSSearchField *search;
@property(nonatomic) NSTextField *status,*dimensions,*zoomText,*pageText,*sideTitle,*layerTip,*layerCount,*infoLabel;
@property(nonatomic) NSButton *prevButton,*nextButton,*resetButton,*showAllButton,*sidebarButton,*cancelButton,*printButton;
@property(nonatomic) NSProgressIndicator *progress;
@property(nonatomic) NSView *zoomTools,*pageTools;
@property(nonatomic) NSMutableArray<NSControl*> *documentControls;
@property(nonatomic) BOOL foldersShown,sidebarShown,testing,finishing,inLayout;
@property(nonatomic) NSInteger counter;
@property(nonatomic) NSMenu *backgroundMenu,*recentMenu;
@property(nonatomic) NSMutableArray<NSURL*> *recent;
@property(nonatomic) NSString *message;
@property(nonatomic) NSTimer *messageTimer;
- (void)setup;
- (void)toggleBrowser:(id)sender;
- (void)toggleFolders:(id)sender;
- (void)chooseFolder:(id)sender;
- (void)showBrowserAt:(NSURL*)folder;
- (void)hideBrowser;
- (void)openGalleryFiles:(NSArray<NSURL*>*)files;
- (void)layout;
- (void)buildMenu;
- (void)setupSidebar;
- (void)layoutSidebar;
- (void)buildTabs;
- (void)refresh;
- (void)refreshSidebar;
- (void)openURLs:(NSArray<NSURL*>*)files;
- (void)select:(MVPage *)document;
- (void)closePage:(MVPage *)document;
- (void)advanceLoads;
- (void)pageChanged:(MVPage*)doc structure:(BOOL)structure;
- (void)showMessage:(NSString*)text;
- (void)open:(id)sender;
- (void)sample:(id)sender;
- (void)sampleBook:(id)sender;
- (void)retry:(id)sender;
- (void)fit:(id)sender;
- (void)actual:(id)sender;
- (void)larger:(id)sender;
- (void)smaller:(id)sender;
- (void)previousImage:(id)sender;
- (void)nextImage:(id)sender;
- (void)pageBack:(id)sender;
- (void)pageNext:(id)sender;
- (void)toggleSide:(id)sender;
- (void)smallerText:(id)sender;
- (void)largerText:(id)sender;
- (void)resetText:(id)sender;
- (void)jumpChapter:(id)sender;
- (void)export:(id)sender;
- (void)printDocument:(id)sender;
- (void)openBackground:(id)sender;
- (void)changeBackground:(id)sender;
- (void)restoreLayers:(id)sender;
- (void)showAll:(id)sender;
- (void)toggleLayer:(id)sender;
- (void)soloLayer:(id)sender;
- (void)collapse:(id)sender;
- (void)selectTab:(id)sender;
- (void)closeTab:(id)sender;
- (void)prevTab:(id)sender;
- (void)nextTab:(id)sender;
- (void)openDefaults:(id)sender;
- (void)reveal:(id)sender;
- (void)copyPicture:(id)sender;
- (void)cancel:(id)sender;
- (void)help:(id)sender;
- (void)go:(id)sender;
- (void)chooseZoom:(id)sender;
- (void)changeScale:(id)sender;
- (void)reopen:(id)sender;
- (void)recents;
@end
