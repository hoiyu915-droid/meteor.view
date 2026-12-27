- (NSButton*)modeButton:(NSString*)title symbol:(NSString*)symbol action:(SEL)action{
    NSButton *button=[NSButton buttonWithTitle:title image:MVSymbol(symbol,14) target:self action:action];
    button.imagePosition=NSImageLeading;button.imageScaling=NSImageScaleProportionallyDown;
    button.bordered=NO;button.bezelStyle=NSBezelStyleRegularSquare;button.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    button.focusRingType=NSFocusRingTypeNone;[button setAccessibilityLabel:title];return button;
}
- (void)makeBrowser{
    _browser=[[MVBrowser alloc] initWithOwner:self];_browser.hidden=YES;[_root addSubview:_browser];
    NSButton *viewer=[self modeButton:@"檢視" symbol:@"photo" action:@selector(toggleBrowser:)];
    viewer.toolTip=@"返回檢視模式  ⌘B";[self addTool:@"Viewer" label:@"檢視模式" view:viewer width:67];
    NSButton *choose=[self modeButton:@"選擇資料夾…" symbol:@"folder.badge.plus" action:@selector(chooseFolder:)];
    choose.toolTip=@"選擇資料夾…  ⇧⌘O";[self addTool:@"Choose" label:@"選擇資料夾" view:choose width:116];
    NSView *navigation=[[NSView alloc] initWithFrame:NSMakeRect(0,0,144,32)];
    NSInteger x=0;
    for(NSButton *b in @[_browser.back,_browser.forward,_browser.up,_browser.reload]){
        b.frame=NSMakeRect(x,0,36,32);x+=36;[navigation addSubview:b];
    }
    [self addTool:@"Navigation" label:@"前往資料夾" view:navigation width:144];
    NSView *searchHost=[[NSView alloc] initWithFrame:NSMakeRect(0,0,211,32)];
    _browser.query.frame=NSMakeRect(0,3,209,25);[searchHost addSubview:_browser.query];
    [self addTool:@"Find" label:@"搜尋資料夾" view:searchHost width:211];
    _browserBar=[[NSToolbar alloc] initWithIdentifier:@"MeteorView.BrowserToolbar"];
    _browserBar.displayMode=NSToolbarDisplayModeIconOnly;_browserBar.allowsUserCustomization=NO;
    _browserBar.autosavesConfiguration=NO;_browserBar.delegate=self;
}
- (void)showBrowserAt:(NSURL*)folder{
    [self cancelImageRequest];
    if(!_browsing){
        _browsing=YES;[_canvas.timer invalidate];_window.toolbar=_browserBar;[self syncWindowActions];
        [self layout];
    }
    NSURL *locate=nil;
    if(!folder&&_locateOnBrowse&&_current.url&&![_current.url.path hasPrefix:NSBundle.mainBundle.bundlePath]){
        locate=_current.url;folder=locate.URLByDeletingLastPathComponent;
    }
    if(!folder&&_current.fromGallery&&_current.revealOnReturn){
        locate=_current.url;
        NSURL *parent=locate.URLByDeletingLastPathComponent;
        if(![_browser.directory.path isEqual:parent.path])folder=parent;
    }
    _current.revealOnReturn=NO;_locateOnBrowse=NO;
    if(!folder&&!_browser.directory){
        NSURL *current=_current.url;
        if(current&&![current.path hasPrefix:NSBundle.mainBundle.bundlePath])folder=current.URLByDeletingLastPathComponent;
        else folder=MVDemoFolder();
    }
    if(folder)[_browser browse:folder];
    if(locate)[_browser revealFile:locate];
    [_browser resume];
}
- (void)hideBrowser{
    if(!_browsing)return;
    [_browser suspend];_browsing=NO;
    _window.toolbar=_viewerBar;[self syncWindowActions];_window.title=_current.url.lastPathComponent?:@"Meteor View";_window.representedURL=_current.url;
    [self layout];[_browser indicateFile:_current.url];[self refreshSidebar];[_canvas sync];[_window makeFirstResponder:_canvas];
    if(_current.ready)[_canvas schedule];
}
- (void)toggleFolders:(id)sender{
    if(_browsing)return;
    _foldersShown=!_foldersShown;[self layout];
    [_window makeFirstResponder:_canvas];
}
- (void)toggleBrowser:(id)sender{if(_browsing)[self hideBrowser];else [self showBrowserAt:nil];}
- (void)chooseFolder:(id)sender{
    NSOpenPanel *panel=NSOpenPanel.openPanel;panel.canChooseDirectories=YES;panel.canChooseFiles=NO;
    panel.allowsMultipleSelection=NO;panel.canCreateDirectories=NO;panel.prompt=@"瀏覽";panel.message=@"選擇圖片、PDF 或電子書所在的資料夾";
    NSURL *dir=_browsing?_browser.directory:_current.url.URLByDeletingLastPathComponent;
    if(dir&&![dir.path hasPrefix:NSBundle.mainBundle.bundlePath])panel.directoryURL=dir;
    [panel beginSheetModalForWindow:_window completionHandler:^(NSModalResponse response){
        if(response==NSModalResponseOK&&panel.URL)[self showBrowserAt:panel.URL];
    }];
}
- (void)openGalleryFiles:(NSArray<NSURL*>*)files{
    if(!files.count)return;
    NSArray<NSURL*> *order=_browser.imageFiles;
    [self openURLs:files];
    NSSet *names=[NSSet setWithArray:[files valueForKey:@"lastPathComponent"]];
    NSMutableDictionary *positions=[NSMutableDictionary dictionaryWithCapacity:files.count];
    for(NSUInteger i=0;i<order.count;i++){
        NSString *name=order[i].lastPathComponent;
        if([names containsObject:name])positions[name]=@(i);
    }
    for(MVPage *d in _tabs){
        if(![d.url.URLByDeletingLastPathComponent.path isEqual:_browser.directory.path])continue;
        NSString *name=d.url.lastPathComponent;
        if(![names containsObject:name])continue;
        d.fromGallery=YES;d.revealOnReturn=NO;
        if(positions[name]){d.imageIndex=[positions[name] integerValue];d.imageOrder=order;}
    }
    _backToBrowser=YES;_locateOnBrowse=NO;[self refresh];
}
- (void)parentFolder:(id)sender{if(_browsing)[_browser enclosing:sender];}
- (void)findFile:(id)sender{if(_browsing){[_window makeFirstResponder:_browser.query];[_browser.query selectText:sender];}}
- (void)showDemo:(id)sender{[self showBrowserAt:MVDemoFolder()];}
