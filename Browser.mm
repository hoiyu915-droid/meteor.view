#import "Browser.h"
#import <QuartzCore/QuartzCore.h>

NSURL *MVDemoFolder(void){
    return [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"範例圖庫" isDirectory:YES];
}
BOOL MVFolderURL(NSURL *url){
    if(!url.fileURL)return NO;
    if(url.hasDirectoryPath)return YES;
    NSNumber *dir=nil;
    return [url getResourceValue:&dir forKey:NSURLIsDirectoryKey error:nil]&&dir.boolValue;
}
NSArray<NSURL*> *MVDropURLs(id<NSDraggingInfo> sender){
    NSArray *urls=[sender.draggingPasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    NSMutableArray *files=[NSMutableArray array];
    for(NSURL *url in urls)if(MVSupported(url)||MVFolderURL(url))[files addObject:url];
    return files;
}
static BOOL insideDemo(NSURL *url){
    NSString *base=MVDemoFolder().path;
    return [url.path isEqual:base]||[url.path hasPrefix:[base stringByAppendingString:@"/"]];
}
static NSColor *wallColor(NSView *view){return MVIsDark(view)?MVRGB(0x212224):MVRGB(0xf9f9fb);}
static NSString *folderName(NSURL *url){
    return [url.path isEqual:@"/"]?@"Macintosh HD":url.lastPathComponent;
}

@interface MVAsset : NSObject
@property(nonatomic) NSURL *url;
@property(nonatomic) NSString *name,*label,*key,*type;
@property(nonatomic) NSDate *date;
@property(nonatomic) long long bytes;
@property(nonatomic) BOOL cloud,failed;
@end
@implementation MVAsset
@end

// Enumerate exactly one directory. Both entry points share the same rules
// for packages, aliases, hidden files, cloud placeholders and filename order.
static NSArray<MVAsset*> *MVFolderFiles(NSURL *dir,NSMutableArray<NSURL*> *dirs,NSError **error){
    NSArray *keys=@[NSURLIsDirectoryKey,NSURLIsPackageKey,NSURLIsRegularFileKey,NSURLIsSymbolicLinkKey,
        NSURLContentModificationDateKey,NSURLFileSizeKey,NSURLIsUbiquitousItemKey];
    NSArray<NSURL*> *urls=[NSFileManager.defaultManager contentsOfDirectoryAtURL:dir includingPropertiesForKeys:keys
        options:NSDirectoryEnumerationSkipsHiddenFiles|NSDirectoryEnumerationSkipsPackageDescendants error:error];
    NSMutableArray<MVAsset*> *files=[NSMutableArray array];
    for(NSURL *url in urls)@autoreleasepool{
        NSDictionary *values=[url resourceValuesForKeys:keys error:nil];
        if([values[NSURLIsSymbolicLinkKey] boolValue])continue;
        if([values[NSURLIsDirectoryKey] boolValue]){
            if(dirs&&![values[NSURLIsPackageKey] boolValue])[dirs addObject:[dir URLByAppendingPathComponent:url.lastPathComponent isDirectory:YES]];
            continue;
        }
        if(![values[NSURLIsRegularFileKey] boolValue]||!MVSupported(url))continue;
        MVAsset *a=[MVAsset new];a.name=url.lastPathComponent;a.url=[dir URLByAppendingPathComponent:a.name isDirectory:NO];
        a.bytes=[values[NSURLFileSizeKey] longLongValue];a.date=values[NSURLContentModificationDateKey]?:NSDate.distantPast;
        a.type=url.pathExtension.uppercaseString;
        if([a.type isEqual:@"JPG"])a.type=@"JPEG";if([a.type isEqual:@"TIF"])a.type=@"TIFF";
        if(dirs){
            a.label=[NSString stringWithFormat:@"%@  ·  %@",a.type,MVFileSize(a.bytes)];
            a.key=[NSString stringWithFormat:@"%@|%lld|%.9f",url.path,a.bytes,a.date.timeIntervalSinceReferenceDate];
        }
        if([values[NSURLIsUbiquitousItemKey] boolValue]){
            NSString *cloud=nil;[url getResourceValue:&cloud forKey:NSURLUbiquitousItemDownloadingStatusKey error:nil];
            a.cloud=[cloud isEqual:NSURLUbiquitousItemDownloadingStatusNotDownloaded];
        }
        [files addObject:a];
    }
    [dirs sortUsingComparator:^NSComparisonResult(NSURL *a,NSURL *b){return [a.lastPathComponent localizedStandardCompare:b.lastPathComponent];}];
    [files sortUsingComparator:^NSComparisonResult(MVAsset *a,MVAsset *b){return [a.name localizedStandardCompare:b.name];}];
    return files;
}
static NSArray<NSURL*> *MVImageFiles(NSArray<MVAsset*> *assets){
    NSMutableArray<NSURL*> *images=[NSMutableArray arrayWithCapacity:assets.count];
    for(MVAsset *asset in assets)if(!asset.cloud&&!MVBookURL(asset.url)&&![asset.type isEqual:@"PDF"])[images addObject:asset.url];
    return [images copy];
}
void MVReadImages(NSURL *dir,void (^finish)(NSArray<NSURL*>*,NSError*)){
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool{
            NSError *error=nil;
            NSArray<NSURL*> *images=MVImageFiles(MVFolderFiles(dir,nil,&error));
            dispatch_async(dispatch_get_main_queue(),^{finish(images,error);});
        }
    });
}

@interface MVFolder : NSObject
@property(nonatomic) NSURL *url;
@property(nonatomic) NSString *title,*symbol;
@property(nonatomic) NSArray<MVFolder*> *children;
@property(nonatomic) BOOL scanning;
@property(nonatomic) NSUInteger generation;
@property(nonatomic,weak) MVFolder *parent;
+ (instancetype)folder:(NSURL*)url title:(NSString*)title symbol:(NSString*)symbol;
@end
@implementation MVFolder
+ (instancetype)folder:(NSURL*)url title:(NSString*)title symbol:(NSString*)symbol{
    MVFolder *node=[MVFolder new];node.url=url.URLByStandardizingPath;
    node.title=title?:folderName(node.url);node.symbol=symbol?:@"folder";return node;
}
@end

// Each preview is isolated from the UI and can be interrupted even in a long SVG parse.
@interface MVPreviewJob : NSOperation
@property(nonatomic) MVAsset *asset;
@property(nonatomic) NSTask *task;
@property(nonatomic,copy) void (^deliver)(MVPreviewJob*,NSData*);
@end
@implementation MVPreviewJob
- (void)cancel{
    [super cancel];
    @synchronized(self){
        if(_task.running){@try{[_task terminate];}@catch(NSException *e){}}
    }
}
- (void)main{
    @autoreleasepool{
        if(self.cancelled)return;
        NSTask *child=[NSTask new];child.executableURL=NSBundle.mainBundle.executableURL;
        child.arguments=@[@"--thumbnail",_asset.url.path];child.qualityOfService=NSQualityOfServiceUtility;
        NSPipe *out=NSPipe.pipe;child.standardOutput=out;
        child.standardInput=child.standardError=NSFileHandle.fileHandleWithNullDevice;
        NSData *result=nil;BOOL launched=NO;
        @try{
            @synchronized(self){
                if(self.cancelled)return;
                _task=child;launched=[child launchAndReturnError:nil];
            }
            if(launched){
                result=[out.fileHandleForReading readDataToEndOfFileAndReturnError:nil];[child waitUntilExit];
                if(child.terminationStatus!=0)result=nil;
            }
        }@catch(NSException *error){result=nil;}
        @synchronized(self){_task=nil;}
        if(!self.cancelled)dispatch_async(dispatch_get_main_queue(),^{if(!self.cancelled&&self.deliver)self.deliver(self,result);});
    }
}
@end

static void titleLine(NSString *s,NSRect area,NSFont *font,NSColor *color,NSLineBreakMode mode){
    NSMutableParagraphStyle *p=[NSMutableParagraphStyle new];p.alignment=NSTextAlignmentCenter;p.lineBreakMode=mode;
    [s drawInRect:area withAttributes:@{NSFontAttributeName:font,NSForegroundColorAttributeName:color,NSParagraphStyleAttributeName:p}];
}

@interface MVTile : NSView
@property(nonatomic) MVAsset *asset;
@property(nonatomic) NSImage *preview;
@property(nonatomic) BOOL selected;
@end
@implementation MVTile
- (BOOL)isFlipped{return YES;}
- (void)drawRect:(NSRect)dirty{
    CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    NSRect b=NSInsetRect(self.bounds,1,1);
    if(_selected){
        NSBezierPath *box=[NSBezierPath bezierPathWithRoundedRect:b xRadius:10 yRadius:10];
        [[NSColor.controlAccentColor colorWithAlphaComponent:MVIsDark(self)?.27:.12] setFill];[box fill];
        [[NSColor.controlAccentColor colorWithAlphaComponent:.7] setStroke];box.lineWidth=1.5;[box stroke];
    }
    CGFloat margin=10;
    NSRect area=NSMakeRect(margin,margin,MAX(1,w-margin*2),MAX(1,h-57));
    if(_preview){
        NSSize s=_preview.size;CGFloat ratio=MIN(area.size.width/MAX(1,s.width),area.size.height/MAX(1,s.height));
        CGFloat iw=round(s.width*ratio),ih=round(s.height*ratio);
        NSRect paper=NSMakeRect(round((w-iw)*.5),round(NSMidY(area)-ih*.5),MAX(1,iw),MAX(1,ih));
        NSBezierPath *shape=[NSBezierPath bezierPathWithRoundedRect:paper xRadius:4 yRadius:4];
        [NSGraphicsContext saveGraphicsState];
        NSShadow *shadow=[NSShadow new];shadow.shadowColor=[NSColor.blackColor colorWithAlphaComponent:.2];
        shadow.shadowOffset=NSMakeSize(0,-1);shadow.shadowBlurRadius=3;[shadow set];
        [NSColor.whiteColor setFill];[shape fill];[NSGraphicsContext restoreGraphicsState];
        [NSGraphicsContext saveGraphicsState];[shape addClip];
        [_preview drawInRect:paper fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES
                       hints:@{NSImageHintInterpolation:@(NSImageInterpolationHigh)}];
        [NSGraphicsContext restoreGraphicsState];
        [[NSColor.blackColor colorWithAlphaComponent:.11] setStroke];shape.lineWidth=.6;[shape stroke];
    }else{
        [(MVIsDark(self)?MVRGB(0x363739):MVRGB(0xedeef0)) setFill];
        [[NSBezierPath bezierPathWithRoundedRect:area xRadius:7 yRadius:7] fill];
        NSString *symbol=_asset.cloud?@"icloud.and.arrow.down":(_asset.failed?@"exclamationmark.triangle":@"photo");
        NSImage *icon=MVSymbol(symbol,22);
        [icon drawInRect:NSMakeRect(round(w*.5-14),round(NSMidY(area)-23),28,24) fromRect:NSZeroRect
               operation:NSCompositingOperationSourceOver fraction:.45 respectFlipped:YES hints:nil];
        NSString *state=_asset.cloud?@"尚未下載":(_asset.failed?@"無法預覽":@"建立縮圖中…");
        titleLine(state,NSMakeRect(3,round(NSMidY(area)+7),w-6,16),[NSFont systemFontOfSize:11],NSColor.secondaryLabelColor,NSLineBreakByTruncatingTail);
    }
    titleLine(_asset.name,NSMakeRect(6,h-40,w-12,19),[NSFont systemFontOfSize:12.5 weight:_selected?NSFontWeightSemibold:NSFontWeightMedium],
              NSColor.labelColor,NSLineBreakByTruncatingMiddle);
    titleLine(_asset.label,NSMakeRect(5,h-22,w-10,16),[NSFont systemFontOfSize:11],NSColor.secondaryLabelColor,NSLineBreakByTruncatingTail);
}
@end
@interface MVGalleryItem : NSCollectionViewItem
@property(nonatomic) MVTile *tile;
@end
@implementation MVGalleryItem
- (void)loadView{
    _tile=[[MVTile alloc] initWithFrame:NSMakeRect(0,0,200,178)];self.view=_tile;
    [_tile setAccessibilityElement:YES];[_tile setAccessibilityRole:NSAccessibilityImageRole];
}
- (void)setSelected:(BOOL)selected{
    [super setSelected:selected];_tile.selected=selected;_tile.needsDisplay=YES;
}
- (void)prepareForReuse{
    [super prepareForReuse];_tile.asset=nil;_tile.preview=nil;_tile.selected=NO;
}
@end
@interface MVGrid : NSCollectionView
@property(nonatomic,weak) MVBrowser *browser;
@end
@implementation MVGrid
- (BOOL)acceptsFirstResponder{return YES;}
- (void)mouseDown:(NSEvent*)event{
    if(event.clickCount==2){
        NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
        NSIndexPath *path=[self indexPathForItemAtPoint:point];
        if(!path)for(NSCollectionViewItem *cell in self.visibleItems){
            if(NSPointInRect(point,cell.view.frame)){path=[self indexPathForItem:cell];break;}
        }
        if(path){
            if(![self.selectionIndexPaths containsObject:path])self.selectionIndexPaths=[NSSet setWithObject:path];
            [_browser openSelection:self];return;
        }
    }
    [super mouseDown:event];
}
- (void)keyDown:(NSEvent*)event{
    if(event.keyCode==36||event.keyCode==76){[_browser openSelection:self];return;}
    if(event.keyCode==53){[_browser.owner hideBrowser];return;}
    [super keyDown:event];
}
- (void)magnifyWithEvent:(NSEvent*)event{
    _browser.sizeControl.doubleValue=MVClamp(_browser.sizeControl.doubleValue*(1+event.magnification),
        _browser.sizeControl.minValue,_browser.sizeControl.maxValue);
    [_browser zoom:self];
}
@end

@interface MVBrowser ()
@property(nonatomic) NSVisualEffectView *sidebar;
@property(nonatomic) NSScrollView *folders;
@property(nonatomic) NSTextField *sideTitle,*heading,*summary,*empty,*status;
@property(nonatomic) NSImageView *smallIcon,*largeIcon,*folderIcon,*emptyIcon;
@property(nonatomic) NSButton *pick,*ancestors;
@property(nonatomic) NSURL *pendingSelection;
@property(nonatomic) NSCollectionViewFlowLayout *flow;
@property(nonatomic) NSMutableArray<MVFolder*> *roots;
@property(nonatomic) MVFolder *selectedFolder,*indicatedFolder,*temporaryFolder;
@property(nonatomic) NSMutableArray<NSURL*> *history;
@property(nonatomic) NSInteger cursor;
@property(nonatomic) BOOL changing,queued,applying;
@property(nonatomic) NSString *problem;
@property(nonatomic) NSCache<NSString*,NSImage*> *cache;
@property(nonatomic) NSOperationQueue *workers;
@property(nonatomic) NSMutableDictionary<NSString*,MVPreviewJob*> *jobs;
@property(nonatomic,weak) MVPreviewJob *lastLarge;
@property(nonatomic) NSOperationQueue *scans;
@property(nonatomic) NSPoint savedPosition;
@property(nonatomic) CGFloat sidebarWidth,preferredWidth,dragOffset;
@property(nonatomic) BOOL resizing,automaticSize;
@end
@implementation MVBrowser
- (BOOL)isFlipped{return YES;}
- (BOOL)isOpaque{return YES;}
- (instancetype)initWithOwner:(MVApp*)owner{
    if((self=[super initWithFrame:owner.root.bounds])){
        _owner=owner;
        if(!owner.testing)_preferredWidth=[NSUserDefaults.standardUserDefaults doubleForKey:@"Browser.RailWidth"];
        _assets=@[];_displayed=@[];_roots=[NSMutableArray array];
        _history=[NSMutableArray array];_cursor=-1;
        _jobs=[NSMutableDictionary dictionary];_workers=[NSOperationQueue new];
        _workers.name=@"Meteor View thumbnails";_workers.maxConcurrentOperationCount=2;_workers.qualityOfService=NSQualityOfServiceUtility;
        _scans=[NSOperationQueue new];_scans.maxConcurrentOperationCount=2;_scans.qualityOfService=NSQualityOfServiceUserInitiated;
        _cache=[NSCache new];_cache.totalCostLimit=96*1024*1024;_cache.countLimit=320;
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        [self setupFolders];[self setupGrid];[self setupControls];[self layout];
    }
    return self;
}
- (void)dealloc{[_workers cancelAllOperations];[_scans cancelAllOperations];[NSNotificationCenter.defaultCenter removeObserver:self];}
- (void)drawRect:(NSRect)dirty{
    [wallColor(self) setFill];NSRectFill(self.bounds);
    CGFloat x=_sidebarWidth,w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    MVLine(NSMakeRect(x,0,1,h));
    if(!_foldersOnly){MVLine(NSMakeRect(x+1,51,w-x-1,1));MVLine(NSMakeRect(x+1,h-37,w-x-1,1));}
}
- (void)viewDidChangeEffectiveAppearance{[super viewDidChangeEffectiveAppearance];_grid.backgroundColors=@[wallColor(self)];self.needsDisplay=YES;}
// Keep the actual outline, its expansion state and divider in both modes.
// The resting gallery retains its scroll position without rendering previews.
- (void)setFoldersOnly:(BOOL)value{
    if(_foldersOnly==value)return;
    _foldersOnly=value;
    for(NSView *v in self.subviews)
        if(v!=_sidebar&&v!=_sideTitle&&v!=_pick&&v!=_folders)v.hidden=value;
    if(!value){[self updateLocation];[self updateSummary];}
    self.needsLayout=YES;self.needsDisplay=YES;
}
- (CGFloat)maximumFolderWidth{
    CGFloat right=_foldersOnly&&!_owner.side.hidden?NSWidth(_owner.side.frame):0;
    CGFloat available=NSWidth(_owner.root.bounds)-MAX(449,right+341);
    return MAX(165,MIN(510,available));
}
- (CGFloat)folderWidth{
    CGFloat normal=MVClamp(NSWidth(_owner.root.bounds)*.208,184,286);
    return round(MVClamp(_preferredWidth>0?_preferredWidth:normal,165,[self maximumFolderWidth]));
}
- (void)layout{
    [super layout];if(!_grid)return;
    CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    CGFloat width=_foldersOnly?MAX(1,w-1):[self folderWidth];
    if(_sidebarWidth!=width){_sidebarWidth=width;[self.window invalidateCursorRectsForView:self];self.needsDisplay=YES;}
    CGFloat x=_sidebarWidth,a=w-x;
    _sidebar.frame=NSMakeRect(0,0,x,h);
    _sideTitle.frame=NSMakeRect(18,17,x-60,22);_pick.frame=NSMakeRect(x-46,9,34,32);
    _folders.frame=NSMakeRect(5,49,x-10,MAX(10,h-56));
    _tree.tableColumns.firstObject.width=MAX(1,NSWidth(_folders.contentView.bounds));
    if(_foldersOnly)return;
    _folderIcon.frame=NSMakeRect(x+19,14,25,24);
    CGFloat buttons=218;
    CGFloat textWidth=[_heading.stringValue sizeWithAttributes:@{NSFontAttributeName:_heading.font}].width;
    CGFloat titleWidth=MIN(MAX(1,ceil(textWidth)+12),MAX(1,a-buttons-93));
    _heading.frame=NSMakeRect(x+52,13,titleWidth,26);
    _ancestors.frame=NSMakeRect(x+54+titleWidth,13,25,25);
    _filter.frame=NSMakeRect(w-216,12,100,28);_sort.frame=NSMakeRect(w-112,12,100,28);
    _wall.frame=NSMakeRect(x+1,52,MAX(1,a-1),MAX(1,h-89));
    _empty.frame=NSMakeRect(x+14,round(h*.5)+9,a-28,52);
    _emptyIcon.frame=NSMakeRect(round(x+a*.5)-23,round(h*.5)-50,46,44);
    _smallIcon.frame=NSMakeRect(w-178,h-27,16,17);_sizeControl.frame=NSMakeRect(w-155,h-32,116,27);
    _largeIcon.frame=NSMakeRect(w-31,h-28,20,19);
    _status.frame=NSMakeRect(x+15,h-27,MAX(1,a-210),19);
    [self updateGeometry];[self queueVisible];
}
- (NSView*)hitTest:(NSPoint)point{
    if(!self.hidden&&NSPointInRect(point,self.frame)&&fabs([self convertPoint:point fromView:self.superview].x-_sidebarWidth)<=(_foldersOnly?5:3))return self;
    return [super hitTest:point];
}
- (void)resetCursorRects{
    [super resetCursorRects];
    [self addCursorRect:NSMakeRect(_sidebarWidth-(_foldersOnly?5:3),0,_foldersOnly?6:7,NSHeight(self.bounds)) cursor:NSCursor.resizeLeftRightCursor];
}
- (void)mouseDown:(NSEvent*)event{
    CGFloat x=[self convertPoint:event.locationInWindow fromView:nil].x;
    if(fabs(x-_sidebarWidth)>(_foldersOnly?5:4)){[super mouseDown:event];return;}
    if(event.clickCount==2){
        _preferredWidth=0;[self resizeFolders];
        if(!_owner.testing)[NSUserDefaults.standardUserDefaults removeObjectForKey:@"Browser.RailWidth"];return;
    }
    _dragOffset=x-_sidebarWidth;_resizing=YES;
}
- (void)resizeFolders{
    if(_foldersOnly)[_owner layout];
    self.needsLayout=YES;
}
- (void)mouseDragged:(NSEvent*)event{
    if(!_resizing){[super mouseDragged:event];return;}
    _preferredWidth=MVClamp([self convertPoint:event.locationInWindow fromView:nil].x-_dragOffset,165,[self maximumFolderWidth]);
    [self resizeFolders];
}
- (void)mouseUp:(NSEvent*)event{
    if(!_resizing){[super mouseUp:event];return;}
    _resizing=NO;
    if(!_owner.testing&&_preferredWidth>0)[NSUserDefaults.standardUserDefaults setDouble:_preferredWidth forKey:@"Browser.RailWidth"];
}
- (void)setupFolders{
    _sidebar=[[NSVisualEffectView alloc] initWithFrame:NSZeroRect];_sidebar.material=NSVisualEffectMaterialSidebar;
    _sidebar.blendingMode=NSVisualEffectBlendingModeBehindWindow;[self addSubview:_sidebar];
    _sideTitle=MVLabel(@"資料夾",14,NSFontWeightSemibold);[self addSubview:_sideTitle];
    _pick=MVButton(@"folder.badge.plus",@"選擇資料夾…  ⇧⌘O",_owner,@selector(chooseFolder:));_pick.contentTintColor=MVTint();[self addSubview:_pick];
    _tree=[[NSOutlineView alloc] initWithFrame:NSMakeRect(0,0,220,500)];
    NSTableColumn *col=[[NSTableColumn alloc] initWithIdentifier:@"Directory"];col.minWidth=70;
    [_tree addTableColumn:col];_tree.outlineTableColumn=col;_tree.headerView=nil;_tree.style=NSTableViewStyleSourceList;
    _tree.rowHeight=30;_tree.intercellSpacing=NSMakeSize(0,2);_tree.indentationPerLevel=13;
    _tree.target=self;_tree.action=@selector(folderClicked:);
    _tree.backgroundColor=NSColor.clearColor;_tree.dataSource=self;_tree.delegate=self;
    _tree.allowsMultipleSelection=NO;_tree.allowsEmptySelection=YES;_tree.focusRingType=NSFocusRingTypeNone;
    [_tree setAccessibilityLabel:@"資料夾樹"];_tree.autoresizesOutlineColumn=NO;
    _folders=[[NSScrollView alloc] initWithFrame:NSZeroRect];_folders.borderType=NSNoBorder;
    _folders.hasVerticalScroller=YES;_folders.autohidesScrollers=YES;_folders.drawsBackground=NO;_folders.documentView=_tree;
    [self addSubview:_folders];
    NSArray *locations=@[@[@(NSPicturesDirectory),@"圖片",@"photo.on.rectangle.angled"],@[@(NSDesktopDirectory),@"桌面",@"desktopcomputer"],
        @[@(NSDownloadsDirectory),@"下載項目",@"arrow.down.circle"],@[@(NSDocumentDirectory),@"文件",@"doc.text"]];
    for(NSArray *entry in locations){
        NSURL *url=[NSFileManager.defaultManager URLsForDirectory:(NSSearchPathDirectory)[entry[0] unsignedIntegerValue] inDomains:NSUserDomainMask].firstObject;
        if(url)[_roots addObject:[MVFolder folder:url title:entry[1] symbol:entry[2]]];
    }
    [_roots addObject:[MVFolder folder:NSFileManager.defaultManager.homeDirectoryForCurrentUser title:@"個人專屬" symbol:@"house"]];
    [_roots addObject:[MVFolder folder:[NSURL fileURLWithPath:@"/Volumes" isDirectory:YES] title:@"磁碟" symbol:@"externaldrive"]];
    [_roots addObject:[MVFolder folder:MVDemoFolder() title:@"範例圖庫" symbol:@"photo.stack"]];
    [_tree reloadData];
}
- (void)setupGrid{
    _flow=[NSCollectionViewFlowLayout new];_flow.scrollDirection=NSCollectionViewScrollDirectionVertical;
    _flow.minimumInteritemSpacing=6;_flow.minimumLineSpacing=10;_flow.sectionInset=NSEdgeInsetsMake(13,14,16,14);
    MVGrid *grid=[[MVGrid alloc] initWithFrame:NSMakeRect(0,0,760,520)];_grid=grid;grid.browser=self;
    grid.collectionViewLayout=_flow;grid.selectable=YES;grid.allowsMultipleSelection=YES;
    grid.backgroundColors=@[wallColor(self)];grid.focusRingType=NSFocusRingTypeNone;
    [grid registerClass:MVGalleryItem.class forItemWithIdentifier:@"Asset"];
    [grid setAccessibilityLabel:@"檔案縮圖"];grid.delegate=self;grid.dataSource=self;
    _wall=[[NSScrollView alloc] initWithFrame:NSZeroRect];_wall.borderType=NSNoBorder;
    _wall.hasVerticalScroller=YES;_wall.autohidesScrollers=YES;_wall.hasHorizontalScroller=NO;_wall.drawsBackground=NO;
    _wall.documentView=grid;[self addSubview:_wall];_wall.contentView.postsBoundsChangedNotifications=YES;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(scrolled:) name:NSViewBoundsDidChangeNotification object:_wall.contentView];
}
- (void)setupControls{
    _back=MVButton(@"chevron.left",@"上一個資料夾  ⌘[",self,@selector(previous:));
    _forward=MVButton(@"chevron.right",@"下一個資料夾  ⌘]",self,@selector(next:));
    _up=MVButton(@"arrow.up",@"上一層  ⌘↑",self,@selector(enclosing:));
    _reload=MVButton(@"arrow.clockwise",@"重新整理  ⌘R",self,@selector(refresh:));
    _query=[[NSSearchField alloc] initWithFrame:NSMakeRect(0,0,215,25)];_query.placeholderString=@"搜尋這個資料夾";
    _query.delegate=self;_query.sendsSearchStringImmediately=YES;_query.target=self;_query.action=@selector(updateResults:);
    _heading=MVLabel(@"",16,NSFontWeightSemibold);_heading.lineBreakMode=NSLineBreakByTruncatingMiddle;
    _ancestors=MVButton(@"chevron.down.circle",@"前往上層資料夾",self,@selector(listAncestors:));
    _ancestors.image=MVSymbol(@"chevron.down.circle",12);_ancestors.contentTintColor=NSColor.secondaryLabelColor;
    [self addSubview:_ancestors];
    _folderIcon=[NSImageView imageViewWithImage:MVSymbol(@"folder.fill",20)];_folderIcon.contentTintColor=MVTint();
    _sort=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];_filter=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [_sort addItemsWithTitles:@[@"按名稱",@"最新修改",@"最大檔案",@"按格式"]];
    [_filter addItemWithTitle:@"所有格式"];for(NSDictionary *type in MVTypes())[_filter addItemWithTitle:[type[@"label"] isEqual:@"Photoshop PSD"]?@"PSD":type[@"label"]];
    for(NSString *ext in MVBookExtensions())[_filter addItemWithTitle:ext.uppercaseString];
    _sort.toolTip=@"檔案排序";_filter.toolTip=@"篩選檔案格式";[_sort setAccessibilityLabel:_sort.toolTip];[_filter setAccessibilityLabel:_filter.toolTip];
    for(NSPopUpButton *button in @[_sort,_filter]){button.target=self;button.action=@selector(updateResults:);button.font=[NSFont systemFontOfSize:12];}
    _status=MVLabel(@"",11.5,NSFontWeightRegular);_status.textColor=NSColor.secondaryLabelColor;
    _automaticSize=YES;
    _sizeControl=[NSSlider sliderWithValue:190 minValue:123 maxValue:490 target:self action:@selector(zoom:)];
    if(!_owner.testing){
        CGFloat stored=[NSUserDefaults.standardUserDefaults doubleForKey:@"Browser.ThumbnailSize"];
        if(stored>=_sizeControl.minValue&&stored<=_sizeControl.maxValue){_sizeControl.doubleValue=stored;_automaticSize=NO;}
    }
    _sizeControl.continuous=YES;_sizeControl.controlSize=NSControlSizeSmall;_sizeControl.toolTip=@"縮圖大小";[_sizeControl setAccessibilityLabel:@"縮圖大小"];
    _smallIcon=[NSImageView imageViewWithImage:MVSymbol(@"square.grid.3x3",12)];
    _largeIcon=[NSImageView imageViewWithImage:MVSymbol(@"square.grid.2x2",15)];
    _smallIcon.contentTintColor=_largeIcon.contentTintColor=NSColor.secondaryLabelColor;
    _empty=MVLabel(@"",14,NSFontWeightMedium);_empty.alignment=NSTextAlignmentCenter;_empty.maximumNumberOfLines=2;_empty.lineBreakMode=NSLineBreakByWordWrapping;
    _empty.textColor=NSColor.secondaryLabelColor;_emptyIcon=[NSImageView imageViewWithImage:MVSymbol(@"photo.on.rectangle",34)];
    _emptyIcon.contentTintColor=NSColor.tertiaryLabelColor;
    for(NSView *v in @[_heading,_folderIcon,_filter,_sort,_status,_sizeControl,_smallIcon,_largeIcon,_empty,_emptyIcon])[self addSubview:v];
}
- (void)updateGeometry{
    CGFloat available=MAX(1,_wall.contentSize.width-28);
    // Start with a readable contact sheet on both laptop and desktop displays.
    // Once the user adjusts the slider, keep their selected density.
    if(_automaticSize){
        CGFloat byWidth=floor((available+6)/4.-9);
        CGFloat byHeight=floor(((_wall.contentSize.height-52)/3.-49)/.655);
        _sizeControl.doubleValue=MVClamp(MIN(byWidth,byHeight),190,_sizeControl.maxValue);
    }
    NSUInteger cols=MAX(1,(NSInteger)floor((available+6)/(_sizeControl.doubleValue+6)));
    CGFloat item=floor((available+6)/cols-6);
    NSSize size=NSMakeSize(MAX(1,item),MAX(94,round(item*.655)+49));
    if(!NSEqualSizes(_flow.itemSize,size)){_flow.itemSize=size;[_flow invalidateLayout];}
}
- (void)zoom:(id)sender{
    _automaticSize=NO;
    NSSet *visible=_grid.indexPathsForVisibleItems;
    NSIndexPath *anchor=nil;
    for(NSIndexPath *p in _grid.selectionIndexPaths)if([visible containsObject:p]){anchor=p;break;}
    if(!anchor)anchor=[visible.allObjects sortedArrayUsingSelector:@selector(compare:)].firstObject;
    NSSize old=_flow.itemSize;[self updateGeometry];
    if(anchor&&!NSEqualSizes(old,_flow.itemSize)){
        [_grid layoutSubtreeIfNeeded];
        [_grid scrollToItemsAtIndexPaths:[NSSet setWithObject:anchor] scrollPosition:NSCollectionViewScrollPositionNearestVerticalEdge];
    }
    if(!_owner.testing)[NSUserDefaults.standardUserDefaults setDouble:_sizeControl.doubleValue forKey:@"Browser.ThumbnailSize"];
    [self queueVisible];
}
- (void)scrolled:(NSNotification*)note{[self queueVisible];}

// A directory is enumerated only when it is opened or explicitly expanded.
// Keep descendant objects stable so a refresh preserves expanded branches.
- (NSInteger)outlineView:(NSOutlineView*)view numberOfChildrenOfItem:(MVFolder*)node{
    return node?(NSInteger)node.children.count:(NSInteger)_roots.count;
}
- (id)outlineView:(NSOutlineView*)view child:(NSInteger)i ofItem:(MVFolder*)node{
    return node?node.children[i]:_roots[i];
}
- (BOOL)outlineView:(NSOutlineView*)view isItemExpandable:(MVFolder*)node{return !node.children||node.children.count>0;}
- (NSView*)outlineView:(NSOutlineView*)view viewForTableColumn:(NSTableColumn*)column item:(MVFolder*)node{
    NSTableCellView *cell=[view makeViewWithIdentifier:@"Folder" owner:self];
    if(!cell){
        cell=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,154,30)];cell.identifier=@"Folder";
        NSImageView *icon=[[NSImageView alloc] initWithFrame:NSMakeRect(2,5,21,20)];
        icon.imageScaling=NSImageScaleProportionallyDown;icon.contentTintColor=NSColor.controlAccentColor;
        [cell addSubview:icon];cell.imageView=icon;
        NSTextField *label=MVLabel(@"",13,NSFontWeightRegular);label.frame=NSMakeRect(30,5,120,20);
        label.lineBreakMode=NSLineBreakByTruncatingMiddle;label.autoresizingMask=NSViewWidthSizable;
        [cell addSubview:label];cell.textField=label;
    }
    cell.imageView.image=MVSymbol(node.symbol,15);cell.textField.stringValue=node.title;
    cell.toolTip=insideDemo(node.url)?node.title:node.url.path;[cell setAccessibilityLabel:node.title];
    return cell;
}
- (void)outlineViewItemDidExpand:(NSNotification*)note{
    MVFolder *node=note.userInfo[@"NSObject"];
    if(!_changing&&node&&!node.children&&!node.scanning)[self scan:node];
}
- (void)showFolder:(MVFolder*)node{
    if(!node)return;
    BOOL current=node==_indicatedFolder;
    BOOL resume=current&&_owner.current.fromGallery&&[_directory.path isEqual:node.url.path];
    [_owner showBrowserAt:resume?nil:node.url];
    if(current&&!resume)[self revealFile:_owner.current.url];
}
- (void)folderClicked:(id)sender{
    // Clicking the already highlighted folder does not change the selection.
    if(_foldersOnly&&!_changing&&_tree.clickedRow>=0)[self showFolder:[_tree itemAtRow:_tree.clickedRow]];
}
- (void)outlineViewSelectionDidChange:(NSNotification*)note{
    if(_changing||_tree.selectedRow<0)return;
    MVFolder *node=[_tree itemAtRow:_tree.selectedRow];
    if(_foldersOnly)[self showFolder:node];
    else if(node&&node!=_selectedFolder)[self choose:node record:YES];
}
- (MVFolder*)find:(NSURL*)url among:(NSArray<MVFolder*>*)nodes{
    for(MVFolder *node in nodes)if([node.url.path isEqual:url.path])return node;
    for(MVFolder *node in nodes){
        if(!node.children.count)continue;
        MVFolder *found=[self find:url among:node.children];if(found)return found;
    }
    return nil;
}
- (void)markFolder:(MVFolder*)node{
    BOOL previous=_changing;_changing=YES;
    if(!node){[_tree deselectAll:nil];_changing=previous;return;}
    if([_tree rowForItem:node]<0){
        NSMutableArray *parents=[NSMutableArray array];
        for(MVFolder *p=node.parent;p;p=p.parent)[parents insertObject:p atIndex:0];
        for(MVFolder *p in parents)[_tree expandItem:p];
    }
    NSInteger row=[_tree rowForItem:node];
    if(row>=0){
        [_tree selectRowIndexes:[NSIndexSet indexSetWithIndex:row] byExtendingSelection:NO];
        [_tree scrollRowToVisible:row];
    }
    _changing=previous;
}
- (MVFolder*)nodeFor:(NSURL*)url{
    NSURL *dir=url.URLByStandardizingPath;
    MVFolder *node=[self find:dir among:_roots];if(node)return node;
    node=[MVFolder folder:dir title:nil symbol:@"folder"];
    if(_foldersOnly)_temporaryFolder=node;
    [_roots insertObject:node atIndex:0];_changing=YES;[_tree reloadData];_changing=NO;
    return node;
}
- (void)indicateFile:(NSURL*)file{
    // Highlighting a Finder file must not list its siblings, change history,
    // or discard a previously filtered gallery.
    NSURL *dir=file.URLByDeletingLastPathComponent;
    if([dir.path isEqual:NSBundle.mainBundle.resourceURL.path])dir=MVDemoFolder();
    // A folder that was only highlighted should not become a permanent
    // sidebar shortcut each time a tab from another directory is selected.
    if(_temporaryFolder&&![_temporaryFolder.url.path isEqual:dir.path]){
        [_roots removeObjectIdenticalTo:_temporaryFolder];_temporaryFolder=nil;
        _changing=YES;[_tree reloadData];_changing=NO;
    }
    _indicatedFolder=dir?[self nodeFor:dir]:_selectedFolder;
    if(_foldersOnly)[self markFolder:_indicatedFolder];
}
- (void)browse:(NSURL*)url{
    if(!url.fileURL)return;
    [self choose:[self nodeFor:url] record:YES];
}
- (void)choose:(MVFolder*)node record:(BOOL)record{
    if(node==_temporaryFolder)_temporaryFolder=nil;
    if(record&&![_directory.path isEqual:node.url.path]){
        if(_cursor+1<(NSInteger)_history.count)[_history removeObjectsInRange:NSMakeRange(_cursor+1,_history.count-_cursor-1)];
        [_history addObject:node.url];if(_history.count>100)[_history removeObjectAtIndex:0];
        _cursor=(NSInteger)_history.count-1;
    }
    [self stopPreviews];_pendingSelection=nil;_selectedFolder=node;_directory=node.url;_problem=nil;_scanning=YES;
    _savedPosition=NSZeroPoint;_query.stringValue=@"";[_filter selectItemAtIndex:0];_assets=@[];
    [self updateResults:nil];[self markFolder:node];[self updateLocation];
    if(!node.scanning)[self scan:node];
}
- (void)updateLocation{
    _back.enabled=_cursor>0;_forward.enabled=_cursor+1<(NSInteger)_history.count;
    _up.enabled=![_directory.path isEqual:@"/"]&&![_directory.path isEqual:MVDemoFolder().path];
    _heading.stringValue=_selectedFolder.title?:@"";_heading.toolTip=insideDemo(_directory)?@"範例圖庫":_directory.path;
    _ancestors.hidden=_foldersOnly||!_up.enabled;self.needsLayout=YES;
    if(_active){self.window.title=[@"瀏覽 · " stringByAppendingString:_heading.stringValue];self.window.representedURL=insideDemo(_directory)?nil:_directory;}
}
- (void)goToAncestor:(NSMenuItem*)sender{[self browse:sender.representedObject];}
- (void)listAncestors:(NSButton*)sender{
    NSMenu *menu=[NSMenu new];NSURL *dir=_directory;
    while(dir&&!([dir.path isEqual:@"/"]||[dir.path isEqual:MVDemoFolder().path])){
        NSURL *parent=dir.URLByDeletingLastPathComponent;
        if(!parent||[dir.path isEqual:parent.path])break;
        dir=parent;
        NSMenuItem *item=[menu addItemWithTitle:folderName(dir) action:@selector(goToAncestor:) keyEquivalent:@""];
        item.image=MVSymbol(@"folder",13);item.target=self;item.representedObject=dir;item.toolTip=dir.path;
    }
    [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,-1) inView:sender];
}
- (void)revealFile:(NSURL*)file{
    _pendingSelection=file;
    if(_scanning||!file)return;
    _pendingSelection=nil;
    NSUInteger item=[_displayed indexOfObjectPassingTest:^BOOL(MVAsset *a,NSUInteger i,BOOL *stop){
        // The directory has already been selected. A mounted volume can
        // return a different canonical path for that same directory.
        return [a.name isEqual:file.lastPathComponent];
    }];
    if(item==NSNotFound)return;
    NSIndexPath *path=[NSIndexPath indexPathForItem:item inSection:0];
    _grid.selectionIndexPaths=[NSSet setWithObject:path];
    [_grid layoutSubtreeIfNeeded];
    NSRect tile=[_grid layoutAttributesForItemAtIndexPath:path].frame;
    if(!NSContainsRect(_wall.contentView.documentVisibleRect,tile))
        [_grid scrollToItemsAtIndexPaths:_grid.selectionIndexPaths scrollPosition:NSCollectionViewScrollPositionCenteredVertically];
    _savedPosition=_wall.contentView.bounds.origin;[self updateSummary];[self queueVisible];
}
- (void)previous:(id)sender{if(_cursor>0)[self choose:[self nodeFor:_history[--_cursor]] record:NO];}
- (void)next:(id)sender{if(_cursor+1<(NSInteger)_history.count)[self choose:[self nodeFor:_history[++_cursor]] record:NO];}
- (void)enclosing:(id)sender{
    if(!_up.enabled)return;
    NSURL *parent=_directory.URLByDeletingLastPathComponent;
    if(_selectedFolder.parent&&[_selectedFolder.parent.url.path isEqual:parent.path])[self choose:_selectedFolder.parent record:YES];
    else [self browse:parent];
}
- (void)refresh:(id)sender{
    if(!_selectedFolder)return;
    _problem=nil;_scanning=YES;[self updateSummary];[self scan:_selectedFolder];
}
- (void)scan:(MVFolder*)node{
    if(!node)return;
    if(node==_temporaryFolder)_temporaryFolder=nil;
    node.scanning=YES;NSUInteger generation=++node.generation;NSURL *dir=node.url;
    __weak MVBrowser *weak=self;
    [_scans addOperationWithBlock:^{
        @autoreleasepool{
            NSError *error=nil;
            NSMutableArray<NSURL*> *dirs=[NSMutableArray array];
            NSArray<MVAsset*> *files=MVFolderFiles(dir,dirs,&error);
            dispatch_async(dispatch_get_main_queue(),^{
                MVBrowser *browser=weak;
                if(!browser||generation!=node.generation)return;
                node.scanning=NO;
                [browser loaded:node folders:dirs assets:files error:error];
            });
        }
    }];
}
- (void)loaded:(MVFolder*)node folders:(NSArray<NSURL*>*)dirs assets:(NSArray<MVAsset*>*)files error:(NSError*)error{
    NSMutableDictionary *old=[NSMutableDictionary dictionary];
    for(MVFolder *child in node.children)old[child.url.path]=child;
    NSMutableArray *children=[NSMutableArray array];
    for(NSURL *url in dirs){
        MVFolder *child=old[url.path]?:[MVFolder folder:url title:nil symbol:nil];child.parent=node;[children addObject:child];
    }
    BOOL initial=node.children==nil;node.children=error?nil:children;
    _changing=YES;
    [_tree reloadItem:node reloadChildren:YES];
    if(!_foldersOnly&&node==_selectedFolder&&children.count&&initial)[_tree expandItem:node];
    if(_foldersOnly){
        if(_tree.selectedRow<0||[_tree itemAtRow:_tree.selectedRow]!=_indicatedFolder)[self markFolder:_indicatedFolder];
    }else if(node==_selectedFolder)[self markFolder:node];
    _changing=NO;
    if(node!=_selectedFolder)return;
    _assets=files;_scanning=NO;
    _problem=error?([@"無法讀取這個資料夾\n" stringByAppendingString:error.localizedDescription]):nil;
    [self updateResults:nil];[self updateLocation];
    if(_pendingSelection)[self revealFile:_pendingSelection];
}
- (void)controlTextDidChange:(NSNotification*)notification{if(notification.object==_query)[self updateResults:_query];}
- (void)updateResults:(id)sender{
    NSString *query=[_query.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSString *type=_filter.indexOfSelectedItem>0?_filter.titleOfSelectedItem:nil;
    NSSet *selected=[NSSet setWithArray:self.selectedFiles];
    NSArray<MVAsset*> *matches=_assets;
    if(type||query.length)matches=[matches filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(MVAsset *asset,NSDictionary *bindings){
        return (!type||[asset.type isEqual:type])&&(!query.length||[asset.name localizedStandardContainsString:query]);
    }]];
    NSInteger order=_sort.indexOfSelectedItem;
    if(order>0)matches=[matches sortedArrayWithOptions:NSSortStable usingComparator:^NSComparisonResult(MVAsset *a,MVAsset *b){
        if(order==1)return [b.date compare:a.date];
        if(order==2)return a.bytes>b.bytes?NSOrderedAscending:(a.bytes<b.bytes?NSOrderedDescending:NSOrderedSame);
        return [a.type compare:b.type];
    }];
    _applying=YES;_displayed=matches;
    [_grid reloadData];NSMutableSet *selection=[NSMutableSet set];
    if(selected.count)for(NSUInteger i=0;i<matches.count;i++)if([selected containsObject:matches[i].url])
        [selection addObject:[NSIndexPath indexPathForItem:i inSection:0]];
    _grid.selectionIndexPaths=selection;
    [_grid layoutSubtreeIfNeeded];
    if(sender||!selection.count)[_grid scrollPoint:NSZeroPoint];
    _applying=NO;[self updateSummary];[self queueVisible];
}
- (void)updateSummary{
    BOOL empty=!_displayed.count;_emptyIcon.hidden=_empty.hidden=_foldersOnly||!empty;
    if(empty)_empty.stringValue=_problem?:(_scanning?@"正在讀取資料夾…":(_assets.count?@"沒有符合條件的檔案":
        (_selectedFolder.children.count?@"這層沒有可預覽的檔案\n請在左邊選擇子資料夾":@"這個資料夾沒有支援的圖片、PDF 或電子書")));
    NSUInteger n=_grid.selectionIndexPaths.count;
    NSString *count=_displayed.count==_assets.count?[NSString stringWithFormat:@"%@ 個檔案",MVNumber(_assets.count)]:
        [NSString stringWithFormat:@"%@ / %@ 個檔案",MVNumber(_displayed.count),MVNumber(_assets.count)];
    if(_scanning)_status.stringValue=@"正在讀取資料夾…";
    else if(n)_status.stringValue=[NSString stringWithFormat:@"已選 %@ 個，共 %@ 個檔案     ·     按兩下或 Return 開啟",MVNumber(n),MVNumber(_displayed.count)];
    else _status.stringValue=empty?count:[count stringByAppendingString:@"     ·     按兩下開啟大圖"];
}
- (NSInteger)collectionView:(NSCollectionView*)view numberOfItemsInSection:(NSInteger)section{return (NSInteger)_displayed.count;}
- (NSCollectionViewItem*)collectionView:(NSCollectionView*)view itemForRepresentedObjectAtIndexPath:(NSIndexPath*)path{
    MVGalleryItem *item=(MVGalleryItem*)[view makeItemWithIdentifier:@"Asset" forIndexPath:path];
    MVAsset *a=_displayed[path.item];MVTile *tile=(MVTile*)item.view;
    tile.asset=a;tile.preview=[_cache objectForKey:a.key];tile.toolTip=insideDemo(a.url)?a.name:a.url.path;
    tile.selected=[view.selectionIndexPaths containsObject:path];tile.needsDisplay=YES;
    [tile setAccessibilityLabel:[NSString stringWithFormat:@"%@，%@",a.name,a.label]];
    [self queueVisible];return item;
}
- (void)collectionView:(NSCollectionView*)view didSelectItemsAtIndexPaths:(NSSet<NSIndexPath*>*)paths{[self updateSummary];}
- (void)collectionView:(NSCollectionView*)view didDeselectItemsAtIndexPaths:(NSSet<NSIndexPath*>*)paths{[self updateSummary];}
- (NSArray<NSURL*>*)imageFiles{return MVImageFiles(_displayed);}
- (NSArray<NSURL*>*)selectedFiles{
    NSArray *paths=[_grid.selectionIndexPaths.allObjects sortedArrayUsingSelector:@selector(compare:)];
    NSMutableArray *urls=[NSMutableArray array];
    for(NSIndexPath *p in paths)if((NSUInteger)p.item<_displayed.count)[urls addObject:_displayed[p.item].url];
    return urls;
}
- (void)openSelection:(id)sender{
    NSArray *urls=self.selectedFiles;if(!urls.count||!_active)return;
    [_owner openGalleryFiles:urls];
}
- (void)showInFinder:(id)sender{
    NSArray *urls=self.selectedFiles;
    if(!urls.count&&_directory)urls=@[_directory];
    if(urls.count)[NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:urls];
}
- (void)queueVisible{
    if(_queued||!_active||_applying)return;
    _queued=YES;__weak MVBrowser *weak=self;
    dispatch_async(dispatch_get_main_queue(),^{
        MVBrowser *selfRef=weak;selfRef.queued=NO;
        if(selfRef.active)[selfRef synchronizeVisible];
    });
}
- (void)synchronizeVisible{
    [_grid layoutSubtreeIfNeeded];
    NSRect visible=_wall.contentView.documentVisibleRect;
    NSMutableSet *needed=[NSMutableSet set];NSMutableArray<MVAsset*> *pending=[NSMutableArray array];
    NSArray *paths=[_grid.indexPathsForVisibleItems.allObjects sortedArrayUsingSelector:@selector(compare:)];
    for(NSIndexPath *path in paths){
        MVGalleryItem *cell=(MVGalleryItem*)[_grid itemAtIndexPath:path];
        if(!cell||!NSIntersectsRect(cell.view.frame,visible))continue;
        MVAsset *a=cell.tile.asset;
        if(!a||a.cloud||a.failed||cell.tile.preview)continue;
        NSImage *ready=[_cache objectForKey:a.key];
        if(ready){cell.tile.preview=ready;cell.tile.needsDisplay=YES;continue;}
        [needed addObject:a.key];if(!_jobs[a.key])[pending addObject:a];
    }
    for(NSString *key in _jobs.allKeys)if(![needed containsObject:key]){
        [_jobs[key] cancel];[_jobs removeObjectForKey:key];
    }
    for(MVAsset *a in pending){
        if(a.bytes>=20*1024*1024&&_lastLarge&&!_lastLarge.cancelled&&!_lastLarge.finished)continue;
        [self schedule:a];
    }
}
- (void)schedule:(MVAsset*)a{
    MVPreviewJob *job=[MVPreviewJob new];job.asset=a;_jobs[a.key]=job;
    if(a.bytes>=20*1024*1024)_lastLarge=job;
    __weak MVBrowser *weak=self;
    job.deliver=^(MVPreviewJob *done,NSData *data){
        MVBrowser *browser=weak;if(!browser||browser.jobs[done.asset.key]!=done)return;
        [browser complete:done data:data];
    };
    [_workers addOperation:job];
}
- (void)complete:(MVPreviewJob*)job data:(NSData*)data{
    MVAsset *asset=job.asset;[_jobs removeObjectForKey:asset.key];
    if(_lastLarge==job){_lastLarge=nil;[self queueVisible];}
    NSImage *image=data.length?[[NSImage alloc] initWithData:data]:nil;
    if(image)[_cache setObject:image forKey:asset.key cost:(NSUInteger)(image.size.width*image.size.height*4+data.length)];
    else asset.failed=YES;
    for(MVGalleryItem *cell in _grid.visibleItems){
        if(![cell.tile.asset.key isEqual:asset.key])continue;
        cell.tile.asset.failed=!image;cell.tile.preview=image;cell.tile.needsDisplay=YES;
    }
}
- (NSUInteger)readyCount{
    NSUInteger n=0;for(MVGalleryItem *cell in _grid.visibleItems)if(cell.tile.preview)n++;return n;
}
- (void)stopPreviews{[_workers cancelAllOperations];[_jobs removeAllObjects];_lastLarge=nil;}
- (void)suspend{
    if(_active)_savedPosition=_wall.contentView.bounds.origin;
    _active=NO;[self stopPreviews];
}
- (void)resume{
    _active=YES;[self markFolder:_selectedFolder];[self updateLocation];[self layoutSubtreeIfNeeded];[_grid layoutSubtreeIfNeeded];
    [_grid scrollPoint:_savedPosition];[self queueVisible];[self.window makeFirstResponder:_grid];
}
- (void)cancelOperation:(id)sender{[_owner hideBrowser];}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender{return MVDropURLs(sender).count?NSDragOperationCopy:NSDragOperationNone;}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender{
    NSArray *urls=MVDropURLs(sender);if(!urls.count)return NO;
    [_owner openURLs:urls];return YES;
}
@end
