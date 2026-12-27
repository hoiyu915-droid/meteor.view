#import "Viewer.h"
#import "Browser.h"
#import <QuartzCore/QuartzCore.h>
#import <Carbon/Carbon.h>
#include "WindowControls.inc"

@interface MVPane : NSView
@property(nonatomic,weak) MVApp *owner;
@property(nonatomic) NSInteger kind;
@end
@implementation MVPane
- (BOOL)isFlipped{return YES;}
- (void)layout{[super layout];if(_kind==0)[_owner layout];}
- (void)drawRect:(NSRect)dirty{
    NSRect bounds=self.bounds;
    if(_kind==1||_kind==2||_kind==3){
        [(MVIsDark(self)?MVRGB(0x2b2c2e):MVRGB(0xf5f5f6)) setFill];NSRectFill(bounds);
        MVLine(NSMakeRect(0,_kind==1?0:NSHeight(bounds)-1,NSWidth(bounds),1));
    }
    if(_kind==4)MVLine(NSMakeRect(0,0,1,NSHeight(bounds)));
}
@end
static MVPane *pane(NSInteger kind,MVApp *owner){
    MVPane *p=[[MVPane alloc] initWithFrame:NSZeroRect];p.kind=kind;p.owner=owner;return p;
}
@interface MVTab : NSView
@property(nonatomic) BOOL selected;
@end
@implementation MVTab
- (void)drawRect:(NSRect)dirty{
    NSRect b=self.bounds;
    if(_selected){
        [(MVIsDark(self)?MVRGB(0x3e4144):NSColor.whiteColor) setFill];NSRectFill(b);
        [MVTint() setFill];NSRectFill(NSMakeRect(0,0,NSWidth(b),2));
    }
    MVLine(NSMakeRect(NSWidth(b)-1,6,1,NSHeight(b)-12));
}
@end

@interface MVApp()
@property(nonatomic) NSArray<NSString*> *toolbarOrder;
@property(nonatomic) NSMutableDictionary<NSString*,NSToolbarItem*> *tools;
@property(nonatomic) NSButton *openTool,*exportTool,*folderButton,*galleryButton;
@property(nonatomic) NSButton *fitButton,*actualButton,*backgroundButton,*zoomPlus,*zoomPick;
@property(nonatomic) NSMutableDictionary<NSString*,NSLayoutConstraint*> *toolWidths;
@property(nonatomic) BOOL compactViewer,compactBrowser;
@property(nonatomic) NSTextField *pageCount,*imageCount;
@property(nonatomic) NSView *readingTools;
@property(nonatomic) NSButton *readingSmaller,*readingSize,*readingLarger;
@property(nonatomic) NSTimer *sharingTimer;
@property(nonatomic) BOOL sharingControls,readingImages;
@property(nonatomic) NSInteger imageRequest, queuedSteps;
@property(nonatomic) BOOL opening,laidOut,locateOnBrowse;
@property(nonatomic) NSInteger lastTabWidth;
@end

@implementation MVApp
- (void)applicationDidFinishLaunching:(NSNotification*)n {
    [self setup];[self.window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
    if(_early.count){[self openURLs:[_early copy]];[_early removeAllObjects];}
    else if(!_tabs.count)[self showBrowserAt:MVDemoFolder()];
}
- (BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)flag{
    [_window makeKeyAndOrderFront:nil];return YES;
}
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls{
    if(!_window){if(!_early)_early=[NSMutableArray array];[_early addObjectsFromArray:urls];return;}
    _foldersShown=YES;
    if(!_testing)[_window makeKeyAndOrderFront:nil];
    [self openURLs:urls];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender{return YES;}
- (void)applicationWillTerminate:(NSNotification*)notification{
    _finishing=YES;[_sharingTimer invalidate];[_browser suspend];[_canvas.timer invalidate];for(MVPage*doc in _tabs){doc.closed=YES;[doc stop];}
}
- (void)setup{
    _tabs=[NSMutableArray array];_recent=[NSMutableArray array];_documentControls=[NSMutableArray array];
    _foldersShown=YES;
    _sidebarShown=![NSUserDefaults.standardUserDefaults boolForKey:@"HideSide"];
    [NSWindow setAllowsAutomaticWindowTabbing:NO];
    NSRect screen=NSScreen.mainScreen.visibleFrame;
    CGFloat w=MAX(744,MIN(1260,floor(screen.size.width*.88))),h=MAX(475,MIN(808,floor(screen.size.height*.83)));
    if(_testing){w=1150;h=710;}
    _window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,w,h)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskResizable|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    _window.title=@"Meteor View";_window.releasedWhenClosed=NO;_window.delegate=self;
    _window.minSize=NSMakeSize(740,478);_window.collectionBehavior=NSWindowCollectionBehaviorFullScreenPrimary;
    _window.toolbarStyle=NSWindowToolbarStyleUnified;
    _window.titleVisibility=NSWindowTitleHidden;_window.tabbingMode=NSWindowTabbingModeDisallowed;
    _root=pane(0,self);_window.contentView=_root;
    _canvas=[[MVCanvas alloc] initWithFrame:_root.bounds];_canvas.owner=self;[_root addSubview:_canvas];
    _tabBar=pane(2,self);[_root addSubview:_tabBar];
    _tabScroll=[[NSScrollView alloc] initWithFrame:NSZeroRect];_tabScroll.borderType=NSNoBorder;
    _tabScroll.drawsBackground=NO;_tabScroll.hasHorizontalScroller=NO;_tabScroll.hasVerticalScroller=NO;
    _tabScroll.horizontalScrollElasticity=NSScrollElasticityAllowed;_tabScroll.verticalScrollElasticity=NSScrollElasticityNone;
    [_tabBar addSubview:_tabScroll];
    _footer=pane(1,self);[_root addSubview:_footer];
    _status=MVLabel(@"",11.5,NSFontWeightRegular);_status.textColor=NSColor.secondaryLabelColor;
    _dimensions=MVLabel(@"",11.5,NSFontWeightRegular);_dimensions.textColor=NSColor.secondaryLabelColor;
    _dimensions.alignment=NSTextAlignmentRight;
    _progress=[[NSProgressIndicator alloc] initWithFrame:NSZeroRect];_progress.controlSize=NSControlSizeSmall;
    _progress.style=NSProgressIndicatorStyleBar;_progress.indeterminate=NO;_progress.maxValue=1;
    _cancelButton=MVButton(@"xmark.circle",@"取消目前工作",self,@selector(cancel:));
    for(NSView *v in @[_status,_dimensions,_progress,_cancelButton])[_footer addSubview:v];
    [self setupSidebar];[self buildMenu];[self makeToolbar];[self makeBrowser];[self monitorWindowSharing];[_window center];
    if(!_testing)[_window setFrameAutosaveName:@"MeteorView.Main.1"];
    [self layout];[self refreshSidebar];[_canvas sync];[self refresh];
    [_window makeFirstResponder:_canvas];
}
- (void)windowDidResize:(NSNotification*)n{[self layout];}
- (void)windowDidChangeBackingProperties:(NSNotification*)n{[_canvas schedule];}
- (void)windowWillClose:(NSNotification*)n{
    if(n.object!=_window)return;
    _finishing=YES;[_sharingTimer invalidate];[_browser suspend];for(MVPage *d in _tabs){d.closed=YES;[d stop];}
}
- (void)layout{
    if(_inLayout||!_canvas||!_side)return;_inLayout=YES;
    NSSize s=_root.bounds.size;[self adaptToolbar];
    _canvas.hidden=_footer.hidden=_browsing;
    _browser.foldersOnly=!_browsing;_browser.hidden=!_browsing&&!_foldersShown;
    if(_browsing){
        _tabBar.hidden=_side.hidden=YES;_browser.frame=_root.bounds;_browser.needsLayout=YES;
        _inLayout=NO;return;
    }
    CGFloat top=_tabs.count>0?35:0,bottom=29;
    BOOL show=_sidebarShown&&_current.hasSidebar;
    CGFloat rail=show?(s.width<900?229:262):0;
    _side.hidden=!show;_side.frame=NSMakeRect(s.width-rail,top,MAX(rail,1),MAX(1,s.height-top-bottom));
    CGFloat left=_foldersShown?[_browser folderWidth]+1:0;
    if(_foldersShown){_browser.frame=NSMakeRect(0,0,left,s.height);_browser.needsLayout=YES;}
    CGFloat content=MAX(1,s.width-left);
    _tabBar.hidden=top==0;_tabBar.frame=NSMakeRect(left,0,content,top);
    _tabScroll.frame=NSMakeRect(0,0,content,MAX(0,top-1));
    if((NSInteger)content!=_lastTabWidth){_lastTabWidth=(NSInteger)content;[self buildTabs];}
    NSRect before=_canvas.frame;
    _canvas.frame=NSMakeRect(left,top,MAX(1,content-rail),MAX(1,s.height-top-bottom));
    _sideBody.frame=_side.bounds;
    if(show)[self layoutSidebar];
    _footer.frame=NSMakeRect(left,s.height-bottom,content,bottom);
    _progress.frame=NSMakeRect(15,11,82,8);_cancelButton.frame=NSMakeRect(103,2,24,25);
    if(!NSEqualRects(before,_canvas.frame)&&_current.ready){
        if(_current.fit)[_canvas applyFit];else {[_canvas constrain];[_canvas schedule];}
    }
    [self refresh];_inLayout=NO;
}
- (void)buildTabs{
    if(!_tabScroll)return;
    CGFloat width=NSWidth(_tabScroll.bounds),height=34;
    CGFloat unit=MAX(148,floor(width/MAX(1,_tabs.count)));
    NSView *body=[[NSView alloc] initWithFrame:NSMakeRect(0,0,MAX(width,unit*_tabs.count),height)];
    NSRect focus=NSZeroRect;
    for(NSUInteger i=0;i<_tabs.count;i++){
        MVPage *doc=_tabs[i];BOOL active=doc==_current;
        CGFloat segment=(i+1==_tabs.count)?NSWidth(body.bounds)-i*unit:unit;
        MVTab *tab=[[MVTab alloc] initWithFrame:NSMakeRect(i*unit,0,segment,height)];
        tab.selected=active;[body addSubview:tab];if(active)focus=tab.frame;
        NSButton *title=[NSButton buttonWithTitle:doc.url.lastPathComponent target:self action:@selector(selectTab:)];
        title.tag=i;title.bordered=NO;title.font=[NSFont systemFontOfSize:12 weight:active?NSFontWeightSemibold:NSFontWeightRegular];
        title.contentTintColor=active?NSColor.labelColor:NSColor.secondaryLabelColor;
        title.lineBreakMode=NSLineBreakByTruncatingMiddle;title.alignment=NSTextAlignmentCenter;
        title.frame=NSMakeRect(26,4,MAX(1,segment-52),26);title.toolTip=doc.url.path;
        title.image=(doc.failure||_tabs.count>1)?MVSymbol(doc.failure?@"exclamationmark.triangle":(doc.book?@"book":(doc.pages>1?@"doc.on.doc":@"photo")),12):nil;
        title.imagePosition=NSImageLeft;title.imageScaling=NSImageScaleProportionallyDown;[tab addSubview:title];
        NSButton *close=MVButton(@"xmark",@"關閉分頁",self,@selector(closeTab:));close.image=MVSymbol(@"xmark",10);
        close.contentTintColor=NSColor.secondaryLabelColor;close.frame=NSMakeRect(4,5,23,24);close.tag=i;[tab addSubview:close];
    }
    _tabScroll.documentView=body;
    if(!NSIsEmptyRect(focus))[body scrollRectToVisible:focus];
}
- (void)openURLs:(NSArray<NSURL*>*)urls{
    if(!urls.count)return;
    NSURL *folder=nil;
    for(NSURL *url in urls)if(MVFolderURL(url)){folder=url;break;}
    if(folder){[self showBrowserAt:folder];return;}
    _backToBrowser=NO;_locateOnBrowse=YES;
    if(_browsing)[self hideBrowser];
    MVPage *first=nil;NSUInteger rejected=0;
    for(NSURL *url in urls){
        if(!MVSupported(url)){rejected++;continue;}
        NSURL *file=url.URLByStandardizingPath;MVPage *existing=nil;
        for(MVPage *d in _tabs)if([d.url.path isEqual:file.path]){existing=d;break;}
        if(!existing){
            existing=[[MVPage alloc] initWithURL:file owner:self];[_tabs addObject:existing];
            if(!_testing&&![file.path hasPrefix:NSBundle.mainBundle.bundlePath]){
                [NSDocumentController.sharedDocumentController noteNewRecentDocumentURL:file];
            }
        }
        existing.fromGallery=NO;existing.revealOnReturn=NO;existing.imageOrder=nil;
        if(!first)first=existing;
    }
    if(first){[self recents];[self select:first];[self advanceLoads];}
    if(rejected&&!_testing)[self showMessage:[NSString stringWithFormat:@"%lu 個檔案格式不支援",(unsigned long)rejected]];
}
- (void)advanceLoads{
    if(_finishing||_opening)return;
    _opening=YES;
    NSUInteger workers=0,initial=0;
    for(MVPage *d in _tabs){if(d.process)workers++;if(d.firstLoad)initial++;}
    NSMutableArray *order=[_tabs mutableCopy];
    if(_current){[order removeObject:_current];[order insertObject:_current atIndex:0];}
    for(MVPage *d in order){
        if(d.started||d.failure||d.closed)continue;
        if(initial>=2&&d!=_current)break;
        if(workers>=4){
            if(d!=_current)break;
            MVPage *victim=nil;
            for(MVPage *p in _tabs)
                if(p.process&&p!=d&&!p.outputHandler&&(!victim||p.touch<victim.touch))victim=p;
            if(!victim)break;
            [victim stop];victim.detail=nil;victim.overview=nil;victim.overviewScale=0;victim.status=@"切換分頁時重新載入";workers--;
        }
        [d start];if(d.process){workers++;initial++;}
    }
    _opening=NO;
}
- (void)select:(MVPage*)doc{
    if(!doc||doc.closed||![_tabs containsObject:doc])return;
    [self cancelImageRequest];_backToBrowser=doc.fromGallery;_locateOnBrowse=!doc.fromGallery;
    if(_current&&_current!=doc&&_current.detail){_current.detail=nil;_current.detailScale=0;}
    [_canvas.timer invalidate];_current=doc;doc.touch=++_counter;_canvas.document=doc;[_canvas resetPageGesture];
    _window.title=doc.url.lastPathComponent;_window.representedURL=doc.url;
    [_browser indicateFile:doc.url];
    _search.stringValue=@"";_message=nil;[self buildTabs];[self layout];[self refreshSidebar];
    if(doc.ready){if(doc.fit)[_canvas applyFit];else{[_canvas constrain];[_canvas schedule];}}
    [_canvas sync];[_window makeFirstResponder:_canvas];[self refresh];[self advanceLoads];
}
- (void)closePage:(MVPage*)doc{
    NSUInteger i=[_tabs indexOfObjectIdenticalTo:doc];if(i==NSNotFound)return;
    BOOL active=doc==_current;
    if(active)[self cancelImageRequest];
    doc.closed=YES;[doc stop];[_tabs removeObjectAtIndex:i];
    if(active){
        _current=nil;_canvas.document=nil;
        if(_tabs.count){[self select:_tabs[MIN(i,_tabs.count-1)]];return;}
        _window.title=@"Meteor View";_window.representedURL=nil;_message=nil;[_browser indicateFile:nil];
        [_canvas sync];[self refreshSidebar];
    }
    [self buildTabs];[self layout];[self refresh];[self advanceLoads];
    if(!_current&&_backToBrowser&&!_finishing){_backToBrowser=NO;[self showBrowserAt:nil];}
}
- (void)pageChanged:(MVPage*)doc structure:(BOOL)structure{
    if(_finishing||doc.closed)return;
    if(structure)[self buildTabs];
    if(doc!=_current)return;
    if(structure){
        [self layout];[self refreshSidebar];
        if(doc.ready&&doc.fit)[_canvas applyFit];
        [_canvas sync];
    }
    [self refresh];_canvas.needsDisplay=YES;
}
- (void)refresh{
    if(!_status)return;
    MVPage *d=_current;BOOL loaded=d.ready&&!d.awaitingPage;
    BOOL working=d.busy&&(d.firstLoad||d.loading||d.outputHandler||!d.overview||d.draft||d.progress>.04);
    _progress.hidden=!working;_progress.doubleValue=d.progress;
    _cancelButton.hidden=!working||(!d.outputHandler&&!d.firstLoad);
    _cancelButton.toolTip=d.outputHandler?@"取消輸出":@"停止載入並關閉此分頁";
    CGFloat left=working?(_cancelButton.hidden?109:133):14;
    CGFloat w=NSWidth(_footer.bounds);
    double zoom=d.ready?d.scale:1;
    if(!_zoomText.currentEditor)_zoomText.stringValue=loaded?MVPercent(zoom):@"—";
    for(NSControl *item in _documentControls)item.enabled=loaded;
    _folderButton.contentTintColor=_foldersShown?MVTint():NSColor.labelColor;
    _sidebarButton.enabled=d.hasSidebar;
    _sidebarButton.contentTintColor=_sidebarShown&&d.hasSidebar?MVTint():NSColor.labelColor;
    _sidebarButton.toolTip=d.book?@"顯示或隱藏書籍目錄  ⌥⌘L":@"顯示或隱藏圖層  ⌥⌘L";
    [_sidebarButton setAccessibilityLabel:_sidebarButton.toolTip];
    _printButton.enabled=loaded&&[d.info[@"printable"] boolValue]&&!d.outputHandler;
    _exportTool.enabled=loaded&&[d.info[@"copyable"] boolValue]&&!d.outputHandler;
    [self refreshNavigation];
    NSString *label=@"";
    if(!d)label=@"⌘O  開啟檔案     ·     ⌘B  瀏覽資料夾";
    else if(d.status.length)label=d.status;
    else if(d.solo>=0)label=@"正在單獨顯示圖層";
    else if([d.info[@"animated"] boolValue])label=@"動圖 · 靜態預覽";
    else if([d.info[@"format"] isEqual:@"PSD"])label=d.layers.count?@"PSD · 可切換像素圖層":@"PSD · 合成預覽";
    else if([d.info[@"format"] isEqual:@"SVG"])label=[d.info[@"fast"] boolValue]?@"SVG · 向量檢視":@"SVG · 相容檢視";
    else if(d.book&&d.chapters.count)label=d.chapters[d.chapterIndex][@"name"];
    else if(d.pages>1)label=[NSString stringWithFormat:@"第 %ld 頁，共 %ld 頁",(long)d.page,(long)d.pages];
    else label=d.info[@"format"]?:@"";
    if(d.ready&&d.paged&&d.pages>1&&!d.status.length)
        label=[label stringByAppendingString:[_canvas allowsPageSwipe]?@"    ·    雙指左右滑動翻頁":@"    ·    雙指平移，⌘0 回到整頁"];
    if(d.busy&&d.progress>.001&&d.progress<1.)label=[label stringByAppendingFormat:@"  %.0f%%",d.progress*100];
    _status.stringValue=_message?:label;_status.toolTip=_status.stringValue;
    if(d.ready){
        NSString *unit=[d.info[@"format"] isEqual:@"PDF"]?@"pt":@"px";
        NSString *objects=[d.info[@"objects"] longLongValue]>0?[NSString stringWithFormat:@"    ·    %@ 個圖形",MVNumber([d.info[@"objects"] longLongValue])]:@"";
        _dimensions.stringValue=[NSString stringWithFormat:@"%.0f × %.0f %@    ·    %@%@",d.size.width,d.size.height,unit,
                                   MVFileSize([d.info[@"size"] longLongValue]),objects];
        if(d.book)_dimensions.stringValue=[NSString stringWithFormat:@"%@    ·    %ld / %ld 頁    ·    %@",
            d.info[@"format"],(long)d.page,(long)d.pages,MVFileSize([d.info[@"size"] longLongValue])];
    }else _dimensions.stringValue=d?@"":@"雙指縮放  ·  滑動平移";
    CGFloat right=MIN(410.,ceil(_dimensions.intrinsicContentSize.width)+4.);
    _dimensions.frame=NSMakeRect(w-14-right,6,right,18);
    _status.frame=NSMakeRect(left,6,MAX(0,w-right-left-29),18);
}
- (void)showMessage:(NSString*)text{
    _message=text;[_messageTimer invalidate];[self refresh];
    __weak MVApp *weak=self;
    _messageTimer=[NSTimer scheduledTimerWithTimeInterval:3.4 repeats:NO block:^(NSTimer *n){weak.message=nil;[weak refresh];}];
}
#include "Navigation.inc"
#include "Browser.inc"
#include "Toolbar.inc"
#include "BookSidebar.inc"
#include "Layers.inc"
#include "Actions.inc"
@end
