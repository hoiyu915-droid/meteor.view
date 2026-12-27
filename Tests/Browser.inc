static BOOL galleryWait(MVApp *app,NSUInteger n,NSUInteger thumbnails,double timeout=8){
    BOOL ok=waitUntil(^BOOL{
        [app.window.contentView.superview layoutSubtreeIfNeeded];[app.window displayIfNeeded];
        [app.browser queueVisible];
        return !app.browser.scanning&&app.browser.displayed.count==n&&app.browser.readyCount>=thumbnails;
    },timeout);
    if(!ok)fprintf(stderr,"Gallery timeout: files %lu / %lu, ready %lu / %lu, visible %lu, tree %ld, wall %s grid %s\n",
        app.browser.displayed.count,n,app.browser.readyCount,thumbnails,app.browser.grid.visibleItems.count,
        app.browser.tree.numberOfRows,NSStringFromRect(app.browser.wall.contentView.documentVisibleRect).UTF8String,
        NSStringFromRect(app.browser.grid.frame).UTF8String);
    return ok;
}
static NSEvent *doubleClick(MVApp *app,NSIndexPath *path){
    NSCollectionView *grid=app.browser.grid;
    NSRect item=[grid layoutAttributesForItemAtIndexPath:path].frame;
    NSPoint point=[grid convertPoint:NSMakePoint(NSMidX(item),NSMidY(item)) toView:nil];
    return [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:point modifierFlags:0 timestamp:0
        windowNumber:app.window.windowNumber context:nil eventNumber:1 clickCount:2 pressure:1];
}
static int browserChecks(MVApp *app,NSString *out){
    [app showBrowserAt:nil];MVBrowser *browser=app.browser;
    CHECK(app.browsing&&app.window.toolbar==app.browserBar);
    CHECK(app.canvas.hidden&&app.side.hidden&&app.tabBar.hidden&&app.footer.hidden);
    BOOL initial=galleryWait(app,12,12);shot(app,out,@"09-browser");
    CHECK(initial);CHECK(app.tabs.count==0);CHECK(browser.tree.numberOfRows>=8);
    NSTextField *heading=[browser valueForKey:@"heading"];
    CHECK(NSWidth(heading.frame)>=[heading.stringValue sizeWithAttributes:@{NSFontAttributeName:heading.font}].width+4);
    NSRect original=app.window.frame;
    [app.window setContentSize:NSMakeSize(2222,1388)];[app layout];CHECK(galleryWait(app,12,12));
    shot(app,out,@"14-browser-wide");
    CHECK(browser.sizeControl.doubleValue>300);
    [app.window setFrame:original display:NO];[app layout];CHECK(galleryWait(app,12,12));
    CGFloat width=NSMinX(browser.wall.frame)-1;
    auto dragEvent=^(NSEventType type,CGFloat offset,NSInteger clicks){
        NSPoint p=[browser convertPoint:NSMakePoint(width+offset,200) toView:nil];
        return [NSEvent mouseEventWithType:type location:p modifierFlags:0 timestamp:0 windowNumber:app.window.windowNumber
            context:nil eventNumber:1 clickCount:clicks pressure:1];
    };
    [browser mouseDown:dragEvent(NSEventTypeLeftMouseDown,0,1)];
    [browser mouseDragged:dragEvent(NSEventTypeLeftMouseDragged,85,1)];
    [browser mouseUp:dragEvent(NSEventTypeLeftMouseUp,85,1)];
    [browser layoutSubtreeIfNeeded];CHECK(fabs(NSMinX(browser.wall.frame)-width-86)<1);
    [browser mouseDown:dragEvent(NSEventTypeLeftMouseDown,85,2)];[browser layoutSubtreeIfNeeded];
    CHECK(fabs(NSMinX(browser.wall.frame)-width-1)<1);
    NSCollectionView *grid=browser.grid;
    NSIndexPath *first=[NSIndexPath indexPathForItem:0 inSection:0];
    grid.selectionIndexPaths=[NSSet setWithObject:first];
    CHECK(browser.selectedFiles.count==1&&app.tabs.count==0&&app.browsing);
    [grid mouseDown:doubleClick(app,first)];
    CHECK(!app.browsing);CHECK(app.tabs.count==1);CHECK(app.window.toolbar==app.viewerBar);CHECK(ready(app.current));
    CHECK(app.current.layers.count==10&&!app.side.hidden&&!app.canvas.hidden);
    [app cancel:nil];CHECK(app.browsing&&[grid.selectionIndexPaths containsObject:first]&&browser.active);
    CHECK(galleryWait(app,12,8));
    browser.query.stringValue=@"燈塔";[browser updateResults:nil];CHECK(galleryWait(app,1,1));
    CHECK(!browser.selectedFiles.count);[browser.filter selectItemAtIndex:2];[browser updateResults:nil];CHECK(browser.displayed.count==0);
    [browser.filter selectItemAtIndex:0];browser.query.stringValue=@"";[browser.sort selectItemAtIndex:2];
    [browser updateResults:browser.sort];CHECK(galleryWait(app,12,8));
    [browser.sort selectItemAtIndex:0];[browser updateResults:browser.sort];CHECK(galleryWait(app,12,8));
    [browser.tree selectRowIndexes:[NSIndexSet indexSetWithIndex:browser.tree.selectedRow+1] byExtendingSelection:NO];
    CHECK(galleryWait(app,3,3));CHECK([browser.directory.lastPathComponent isEqual:@"細節"]);
    CHECK(browser.back.enabled&&browser.up.enabled&&!browser.forward.enabled);
    shot(app,out,@"10-tree");
    [app pageBack:nil];CHECK(galleryWait(app,12,8));CHECK(browser.forward.enabled);
    [app pageNext:nil];CHECK(galleryWait(app,3,3));[browser enclosing:nil];CHECK(galleryWait(app,12,8));
    CHECK(!browser.up.enabled);
    NSRect win=app.window.frame;
    [app.window setContentSize:NSMakeSize(752,458)];[app layout];CHECK(galleryWait(app,12,3));
    NSIndexPath *last=[NSIndexPath indexPathForItem:11 inSection:0];
    grid.selectionIndexPaths=[NSSet setWithObject:last];
    [grid scrollToItemsAtIndexPaths:grid.selectionIndexPaths scrollPosition:NSCollectionViewScrollPositionBottom];
    CHECK(galleryWait(app,12,3));shot(app,out,@"11-browser-compact");
    CGFloat y=browser.wall.contentView.bounds.origin.y;CHECK(y>50);
    [grid mouseDown:doubleClick(app,last)];CHECK(!app.browsing&&ready(app.current));
    CHECK([app.current.url.lastPathComponent hasPrefix:@"12 "]);
    [app cancel:nil];CHECK(galleryWait(app,12,3));
    CHECK(fabs(browser.wall.contentView.bounds.origin.y-y)<2);CHECK([grid.selectionIndexPaths containsObject:last]);
    MVGesture *pinch=[MVGesture new];pinch.magnification=.55;[browser.grid magnifyWithEvent:(NSEvent*)pinch];
    CHECK(browser.sizeControl.doubleValue>280);CHECK(galleryWait(app,12,1));
    browser.sizeControl.doubleValue=190;[browser zoom:nil];
    [app.window setFrame:win display:NO];[app layout];[app hideBrowser];app.backToBrowser=NO;
    for(MVPage *d in [app.tabs copy])[app closePage:d];
    puts("PASS gallery selection, double-click, Escape, nested folders, history, filters, thumbnail sizes and scroll return");fflush(stdout);
    return 0;
}
// Deterministic synthetic directories. Tests do not enumerate personal folders.
static int stressBrowser(MVApp *app,NSString *out){
    NSURL *root=[NSURL fileURLWithPath:[out stringByAppendingPathComponent:@"Browser fixtures"] isDirectory:YES];
    NSURL *sub=[root URLByAppendingPathComponent:@"Nested" isDirectory:YES];
    NSURL *inner=[sub URLByAppendingPathComponent:@"Empty" isDirectory:YES];
    NSFileManager *fm=NSFileManager.defaultManager;
    CHECK([fm createDirectoryAtURL:inner withIntermediateDirectories:YES attributes:nil error:nil]);
    NSURL *source=[MVDemoFolder() URLByAppendingPathComponent:@"03 金色沙丘.svg"];
    NSData *asset=[NSData dataWithContentsOfURL:source];CHECK(asset.length>400);
    for(int i=0;i<360;i++){
        NSString *name=[NSString stringWithFormat:@"圖 %d.SVG",i];
        CHECK([asset writeToURL:[root URLByAppendingPathComponent:name] atomically:NO]);
    }
    CHECK([asset writeToURL:[root URLByAppendingPathComponent:@".hidden.svg"] atomically:NO]);
    CHECK([asset writeToURL:[root URLByAppendingPathComponent:@"skip.bin"] atomically:NO]);
    CHECK([asset writeToURL:[sub URLByAppendingPathComponent:@"Sub.svg"] atomically:NO]);
    [app showBrowserAt:root];MVBrowser *browser=app.browser;CHECK(galleryWait(app,360,8,12));
    CHECK(browser.readyCount<32&&browser.grid.visibleItems.count<32);
    NSInteger row=browser.tree.selectedRow+1;id nested=[browser.tree itemAtRow:row];CHECK(nested);
    [browser.tree expandItem:nested];
    CHECK(waitUntil(^BOOL{return [browser.tree levelForRow:row+1]==2;},3));
    CHECK([browser.directory.path isEqual:root.path]);
    [browser.tree selectRowIndexes:[NSIndexSet indexSetWithIndex:row+1] byExtendingSelection:NO];
    CHECK(galleryWait(app,0,0));CHECK([browser.directory.path isEqual:inner.path]);
    [browser enclosing:nil];CHECK(galleryWait(app,1,1));CHECK([browser.directory.path isEqual:sub.path]);
    [browser enclosing:nil];CHECK(galleryWait(app,360,8));
    NSIndexPath *end=[NSIndexPath indexPathForItem:359 inSection:0];
    [browser.grid scrollToItemsAtIndexPaths:[NSSet setWithObject:end] scrollPosition:NSCollectionViewScrollPositionBottom];
    CHECK(galleryWait(app,360,8));CHECK(browser.readyCount<32&&browser.wall.contentView.bounds.origin.y>1000);
    [browser browse:inner];[browser browse:sub];[browser browse:root];[browser browse:sub];
    CHECK(galleryWait(app,1,1));CHECK([browser.directory.path isEqual:sub.path]);
    [app openURLs:@[[root URLByAppendingPathComponent:@"圖 330.SVG"]]];
    CHECK(ready(app.current));CHECK(!app.browsing);
    [app toggleBrowser:nil];CHECK(galleryWait(app,360,6));
    CHECK([browser.selectedFiles.firstObject.lastPathComponent isEqual:@"圖 330.SVG"]);
    CHECK(browser.wall.contentView.bounds.origin.y>500);
    [app hideBrowser];[app closePage:app.current];CHECK(!app.tabs.count);
    puts("PASS 360 files, natural order, lazy loading, lazy tree expansion, empty folder, rapid switching, reveal current document");fflush(stdout);
    return 0;
}
