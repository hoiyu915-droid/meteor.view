// Run before any gallery visit. A Finder launch may start with no gallery data.
static NSString *selectedDirectory(MVBrowser *b){
    if(b.tree.selectedRow<0)return nil;
    return [[b.tree itemAtRow:b.tree.selectedRow] valueForKeyPath:@"url.path"];
}
static int sidebarChecks(MVApp *app,NSString *out){
    MVBrowser *b=app.browser;
    NSURL *dir=MVDemoFolder(),*file=[dir URLByAppendingPathComponent:@"02 星夜山林.svg"];
    CHECK(app.foldersShown&&!app.browsing&&b.foldersOnly&&!b.hidden);
    [app application:NSApp openURLs:@[file]];
    CHECK(ready(app.current)&&app.current.fit&&app.current.layers.count>0&&!app.side.hidden);
    [app.root layoutSubtreeIfNeeded];
    CHECK(!b.active&&b.wall.hidden&&!b.directory&&!b.scanning&&!app.current.imageOrder);
    CHECK([[b valueForKey:@"jobs"] count]==0&&[[b valueForKey:@"scans"] operationCount]==0);
    CHECK([selectedDirectory(b) isEqual:dir.path]);
    CHECK(!b.tree.hiddenOrHasHiddenAncestor&&!app.canvas.hidden&&app.window.firstResponder==app.canvas);
    CGFloat left=NSMaxX(b.frame);CHECK(left>=166&&left==NSMinX(app.canvas.frame));
    CHECK(left==NSMinX(app.tabBar.frame)&&left==NSMinX(app.footer.frame));
    CHECK(NSMaxX(app.canvas.frame)==NSMinX(app.side.frame));
    shot(app,out,@"20-finder-sidebar");
    NSMenuItem *item=[[[NSApp.mainMenu itemWithTitle:@"顯示方式"] submenu] itemWithTitle:@"資料夾側邊欄"];
    CHECK(item&&item.action==@selector(toggleFolders:)&&[item.keyEquivalent isEqual:@"s"]);
    CHECK(item.keyEquivalentModifierMask==(NSEventModifierFlagCommand|NSEventModifierFlagControl));
    CHECK([app validateMenuItem:item]&&item.state==NSControlStateValueOn);
    NSButton *button=[app valueForKey:@"folderButton"];
    CHECK(button.enabled&&button.window==app.window&&button.action==item.action);
    [button performClick:nil];
    CHECK(!app.foldersShown&&b.hidden&&!app.side.hidden&&app.current.fit&&NSMinX(app.canvas.frame)==0);
    CHECK([app validateMenuItem:item]&&item.state==NSControlStateValueOff);
    arrow(app,YES);
    CHECK(waitUntil(^BOOL{return [app.current.url.lastPathComponent isEqual:@"03 金色沙丘.svg"];},5));
    CHECK(ready(app.current)&&b.hidden&&!app.foldersShown);
    [app application:NSApp openURLs:@[file]];CHECK(ready(app.current)&&!b.hidden&&app.foldersShown);
    CHECK(!b.active&&b.wall.hidden&&!b.directory&&app.tabs.count==2);
    auto divider=^(NSEventType type,CGFloat x,NSInteger clicks){
        NSPoint p=[b convertPoint:NSMakePoint(x,120) toView:nil];
        return [NSEvent mouseEventWithType:type location:p modifierFlags:0 timestamp:0 windowNumber:app.window.windowNumber
            context:nil eventNumber:1 clickCount:clicks pressure:1];
    };
    [app.root layoutSubtreeIfNeeded];
    CHECK([b hitTest:NSMakePoint(left-3,120)]==b);
    [b mouseDown:divider(NSEventTypeLeftMouseDown,left-3,1)];
    [b mouseDragged:divider(NSEventTypeLeftMouseDragged,left+42,1)];
    [b mouseUp:divider(NSEventTypeLeftMouseUp,left+42,1)];[app.root layoutSubtreeIfNeeded];
    CHECK(fabs(NSMinX(app.canvas.frame)-left-45)<1&&app.current.fit);
    [b mouseDown:divider(NSEventTypeLeftMouseDown,NSMaxX(b.frame)-3,2)];[app.root layoutSubtreeIfNeeded];
    CHECK(fabs(NSMinX(app.canvas.frame)-left)<1);
    [app toggleSide:nil];CHECK(app.side.hidden&&!b.hidden&&app.foldersShown);
    [app toggleSide:nil];CHECK(!app.side.hidden&&!b.hidden);
    id parent=[b.tree itemAtRow:b.tree.selectedRow];
    [b.tree expandItem:parent];
    CHECK(waitUntil(^BOOL{return [b.tree levelForRow:[b.tree rowForItem:parent]+1]==1;},3));
    CHECK(!app.browsing&&!b.directory&&[[b valueForKey:@"jobs"] count]==0);
    [b.tree selectRowIndexes:[NSIndexSet indexSetWithIndex:[b.tree rowForItem:parent]+1] byExtendingSelection:NO];
    CHECK(app.browsing&&!b.foldersOnly&&!b.wall.hidden&&galleryWait(app,3,3));
    CHECK(![app validateMenuItem:item]&&item.state==NSControlStateValueOn);
    NSURL *sub=b.directory;CHECK([sub.lastPathComponent isEqual:@"細節"]);
    CHECK(app.tabs.count==2);
    b.grid.selectionIndexPaths=[NSSet setWithObject:[NSIndexPath indexPathForItem:0 inSection:0]];
    [b openSelection:nil];CHECK(ready(app.current)&&!app.browsing&&b.foldersOnly&&!b.hidden);
    CHECK([selectedDirectory(b) isEqual:sub.path]&&app.tabs.count==3);
    MVPage *child=app.current;
    [app select:app.tabs.firstObject];CHECK([selectedDirectory(b) isEqual:dir.path]);
    CHECK([b.directory.path isEqual:sub.path]&&!b.active&&b.wall.hidden);
    [app select:child];[app cancel:nil];CHECK(galleryWait(app,3,3));
    CHECK([selectedDirectory(b) isEqual:sub.path]&&b.selectedFiles.count==1);
    [b enclosing:nil];CHECK(galleryWait(app,12,8));
    [app hideBrowser];CHECK([selectedDirectory(b) isEqual:sub.path]);
    for(MVPage *d in [app.tabs copy])[app closePage:d];
    if(app.browsing)[app hideBrowser];
    CHECK(!app.current&&app.foldersShown);
    // Unknown Finder locations stay transient until explicitly browsed.
    NSInteger count=b.tree.numberOfRows;
    NSURL *base=[NSURL fileURLWithPath:out isDirectory:YES];
    for(NSString *folder in @[@"Folder A",@"Folder B"]){
        NSURL *temporary=[base URLByAppendingPathComponent:folder isDirectory:YES];
        CHECK([NSFileManager.defaultManager createDirectoryAtURL:temporary withIntermediateDirectories:YES attributes:nil error:nil]);
        NSURL *copy=[temporary URLByAppendingPathComponent:file.lastPathComponent];
        CHECK([NSFileManager.defaultManager copyItemAtURL:file toURL:copy error:nil]);
        [app application:NSApp openURLs:@[copy]];
        CHECK(ready(app.current)&&[selectedDirectory(b) isEqual:temporary.path]&&b.tree.numberOfRows==count+1);
        CHECK(!b.active&&[[b valueForKey:@"jobs"] count]==0&&[b.directory.path isEqual:dir.path]);
    }
    [app prevTab:nil];CHECK([selectedDirectory(b).lastPathComponent isEqual:@"Folder A"]);
    for(MVPage *d in [app.tabs copy])[app closePage:d];
    CHECK(b.tree.numberOfRows==count&&[selectedDirectory(b) isEqual:dir.path]);
    puts("PASS Finder sidebar, lazy disclosure, independent panels, divider, arrow navigation, reopen, tree selection and tab synchronization");fflush(stdout);
    return 0;
}
