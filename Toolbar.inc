- (NSTextField*)entry:(NSString*)hint frame:(NSRect)r action:(SEL)sel{
    NSTextField *t=[[NSTextField alloc] initWithFrame:r];t.bezelStyle=NSTextFieldRoundedBezel;
    t.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];t.alignment=NSTextAlignmentCenter;
    t.bordered=YES;t.bezeled=YES;t.target=self;t.action=sel;t.delegate=self;t.usesSingleLineMode=YES;t.toolTip=hint;
    [t setAccessibilityLabel:hint];return t;
}
- (void)addTool:(NSString*)name label:(NSString*)label view:(NSView*)view width:(CGFloat)width{
    NSToolbarItem *item=[[NSToolbarItem alloc] initWithItemIdentifier:name];item.label=label;item.paletteLabel=label;
    item.autovalidates=NO;view.frame=NSMakeRect(0,0,width,32);
    _toolWidths[name]=[view.widthAnchor constraintEqualToConstant:width];_toolWidths[name].active=YES;[view.heightAnchor constraintEqualToConstant:32].active=YES;
    item.view=view;_tools[name]=item;
}
- (void)makeToolbar{
    _tools=[NSMutableDictionary dictionary];_toolWidths=[NSMutableDictionary dictionary];
    for(NSString *name in @[@"WindowActions",@"BrowserWindowActions"]){
        MVWindowActions *actions=[[MVWindowActions alloc] initWithFrame:NSMakeRect(0,0,66,32)];
        [self addTool:name label:@"視窗控制" view:actions width:66];
        _tools[name].visibilityPriority=NSToolbarItemVisibilityPriorityHigh;
    }
    NSView *leading=[[NSView alloc] initWithFrame:NSMakeRect(0,0,138,32)];
    _folderButton=MVButton(@"sidebar.left",@"顯示或隱藏資料夾側邊欄  ⌃⌘S",self,@selector(toggleFolders:));
    _galleryButton=[self modeButton:@"瀏覽" symbol:@"square.grid.2x2" action:@selector(toggleBrowser:)];
    _galleryButton.toolTip=@"瀏覽資料夾  ⌘B";
    _openTool=MVButton(@"folder",@"開啟…  ⌘O",self,@selector(open:));
    _folderButton.frame=NSMakeRect(0,0,34,32);_galleryButton.frame=NSMakeRect(36,0,66,32);_openTool.frame=NSMakeRect(104,0,34,32);
    for(NSButton *b in @[_folderButton,_galleryButton,_openTool])[leading addSubview:b];
    [self addTool:@"Browse" label:@"資料夾、瀏覽與開啟" view:leading width:138];
    _tools[@"Browse"].visibilityPriority=NSToolbarItemVisibilityPriorityHigh;
    _pageTools=[[NSView alloc] initWithFrame:NSMakeRect(0,0,154,32)];
    _prevButton=MVButton(@"chevron.left",@"上一頁  ←",self,@selector(pageBack:));_prevButton.frame=NSMakeRect(0,0,26,32);
    _nextButton=MVButton(@"chevron.right",@"下一頁  →",self,@selector(pageNext:));_nextButton.frame=NSMakeRect(126,0,26,32);
    _pageText=[self entry:@"輸入頁碼" frame:NSMakeRect(29,4,47,23) action:@selector(go:)];
    _pageCount=MVLabel(@"",12,NSFontWeightRegular);_pageCount.textColor=NSColor.secondaryLabelColor;_pageCount.frame=NSMakeRect(81,6,47,20);
    _imageCount=MVLabel(@"",12,NSFontWeightMedium);_imageCount.alignment=NSTextAlignmentCenter;
    _imageCount.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
    _imageCount.frame=NSMakeRect(26,6,100,20);_imageCount.textColor=NSColor.secondaryLabelColor;
    for(NSView *v in @[_prevButton,_pageText,_pageCount,_imageCount,_nextButton])[_pageTools addSubview:v];
    [self addTool:@"Pages" label:@"切換圖片或頁面" view:_pageTools width:154];
    _tools[@"Pages"].visibilityPriority=NSToolbarItemVisibilityPriorityHigh;
    _zoomTools=[[NSView alloc] initWithFrame:NSMakeRect(0,0,237,32)];
    NSButton *minus=MVButton(@"minus.magnifyingglass",@"縮小  ⌘−",self,@selector(smaller:));
    NSButton *plus=MVButton(@"plus.magnifyingglass",@"放大  ⌘＋",self,@selector(larger:));
    minus.frame=NSMakeRect(0,0,30,32);plus.frame=NSMakeRect(135,0,30,32);
    _zoomText=[self entry:@"輸入縮放百分比，最高 1,000,000%" frame:NSMakeRect(32,4,84,23) action:@selector(changeScale:)];
    NSButton *pick=MVButton(@"chevron.down",@"選擇縮放比例",self,@selector(chooseZoom:));pick.frame=NSMakeRect(115,2,20,28);
    _zoomPlus=plus;_zoomPick=pick;
    pick.image=MVSymbol(@"chevron.down",10);
    _fitButton=MVButton(@"arrow.up.left.and.arrow.down.right",@"符合視窗  ⌘0",self,@selector(fit:));_fitButton.frame=NSMakeRect(168,0,31,32);
    _actualButton=[NSButton buttonWithTitle:@"1:1" target:self action:@selector(actual:)];
    _actualButton.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];_actualButton.bordered=NO;
    _actualButton.frame=NSMakeRect(199,0,36,32);_actualButton.toolTip=@"原始大小  ⌘1";
    for(NSControl *c in @[minus,_zoomText,pick,plus,_fitButton,_actualButton]){[_zoomTools addSubview:c];[_documentControls addObject:c];}
    [self addTool:@"Zoom" label:@"縮放" view:_zoomTools width:237];
    _backgroundButton=MVButton(@"circle.lefthalf.filled",@"畫布背景",self,@selector(openBackground:));
    _printButton=MVButton(@"printer",@"列印…  ⌘P",self,@selector(printDocument:));
    _exportTool=MVButton(@"square.and.arrow.up",@"匯出 PNG…  ⇧⌘S",self,@selector(export:));
    _sidebarButton=MVButton(@"sidebar.right",@"顯示或隱藏圖層  ⌥⌘L",self,@selector(toggleSide:));
    NSView *right=[[NSView alloc] initWithFrame:NSMakeRect(0,0,160,32)];
    int pos=0;
    for(NSButton *b in @[_backgroundButton,_printButton,_exportTool,_sidebarButton]){
        b.frame=NSMakeRect(pos,0,38,32);pos+=40;[right addSubview:b];
    }
    [self addTool:@"Actions" label:@"操作" view:right width:160];
    _toolbarOrder=@[@"Browse",@"Pages",NSToolbarFlexibleSpaceItemIdentifier,@"Zoom",NSToolbarFlexibleSpaceItemIdentifier,@"Actions"];
    NSToolbar *bar=[[NSToolbar alloc] initWithIdentifier:@"MeteorView.MainToolbar"];
    bar.displayMode=NSToolbarDisplayModeIconOnly;bar.allowsUserCustomization=NO;bar.autosavesConfiguration=NO;bar.delegate=self;
    _viewerBar=bar;_window.toolbar=bar;
}
- (void)adaptToolbar{
    CGFloat width=NSWidth(_root.bounds)-(_sharingControls?82:0);
    if(width<1||!_tools)return;
    BOOL compact=width<870;
    if(compact!=_compactViewer||_openTool.hidden!=(width<710)){
        _compactViewer=compact;
        _galleryButton.imagePosition=compact?NSImageOnly:NSImageLeading;
        _openTool.hidden=width<710;
        _toolWidths[@"Browse"].constant=compact?(_openTool.hidden?64:96):138;
        _folderButton.frame=NSMakeRect(0,0,compact?32:34,32);
        _galleryButton.frame=compact?NSMakeRect(32,0,32,32):NSMakeRect(36,0,66,32);
        _openTool.frame=compact?NSMakeRect(64,0,32,32):NSMakeRect(104,0,34,32);
        _toolWidths[@"Pages"].constant=compact?118:154;
        _nextButton.frame=NSMakeRect(compact?92:126,0,26,32);
        _imageCount.frame=NSMakeRect(26,6,compact?66:100,20);
        _imageCount.font=[NSFont monospacedDigitSystemFontOfSize:compact?11:12 weight:NSFontWeightMedium];
        _pageText.frame=compact?NSMakeRect(25,4,37,23):NSMakeRect(29,4,47,23);
        _pageCount.frame=compact?NSMakeRect(64,6,31,20):NSMakeRect(81,6,47,20);
        _toolWidths[@"Zoom"].constant=compact?170:237;
        _zoomText.frame=compact?NSMakeRect(30,4,68,23):NSMakeRect(32,4,84,23);
        _zoomPick.frame=NSMakeRect(compact?98:115,2,compact?15:20,28);
        _zoomPlus.frame=NSMakeRect(compact?113:135,0,compact?27:30,32);
        _fitButton.frame=NSMakeRect(compact?140:168,0,compact?30:31,32);
        _actualButton.hidden=compact;
        _toolWidths[@"Actions"].constant=compact?128:160;
        NSInteger x=0;
        for(NSButton *b in @[_backgroundButton,_printButton,_exportTool,_sidebarButton]){
            b.frame=NSMakeRect(x,0,compact?32:38,32);x+=compact?32:40;
        }
    }
    BOOL tight=width<724;
    if(_browser&&tight!=_compactBrowser){
        _compactBrowser=tight;
        NSButton *viewer=(NSButton*)_tools[@"Viewer"].view;
        viewer.imagePosition=tight?NSImageOnly:NSImageLeading;
        _toolWidths[@"Viewer"].constant=tight?34:67;
        _toolWidths[@"Find"].constant=tight?167:211;
        _browser.query.frame=NSMakeRect(0,3,tight?165:209,25);
    }
}
- (void)syncWindowActions{
    NSToolbar *bar=_window.toolbar;
    if(!bar)return;[self adaptToolbar];
    NSString *name=bar==_browserBar?@"BrowserWindowActions":@"WindowActions";
    NSUInteger i=[bar.items indexOfObjectIdenticalTo:_tools[name]];
    if(_sharingControls&&i==NSNotFound)[bar insertItemWithItemIdentifier:name atIndex:0];
    if(!_sharingControls&&i!=NSNotFound)[bar removeItemAtIndex:i];
    if(_sharingControls){
        BOOL full=(_window.styleMask&NSWindowStyleMaskFullScreen)!=0;
        NSButton *mini=(NSButton*)_tools[name].view.subviews[1];
        mini.enabled=!full;
    }
}
- (void)monitorWindowSharing{
    if(_testing)return;
    if(@available(macOS 13.3,*)){
        __weak MVApp *weak=self;
        // There is no documented change notification on all supported macOS releases.
        _sharingTimer=[NSTimer scheduledTimerWithTimeInterval:.6 repeats:YES block:^(NSTimer *timer){
            MVApp *owner=weak;
            if(!owner||owner.finishing){[timer invalidate];return;}
            if(!owner.window.visible||owner.window.miniaturized)return;
            if(@available(macOS 13.3,*)){
                BOOL sharing=owner.window.hasActiveWindowSharingSession;
                if(sharing!=owner.sharingControls){
                    owner.sharingControls=sharing;[owner syncWindowActions];
                }
            }
        }];
        _sharingTimer.tolerance=.18;
    }
}
- (void)windowDidEnterFullScreen:(NSNotification*)n{[self syncWindowActions];}
- (void)windowDidExitFullScreen:(NSNotification*)n{[self syncWindowActions];}
- (NSArray<NSToolbarItemIdentifier>*)toolbarDefaultItemIdentifiers:(NSToolbar*)bar{
    if(bar==_browserBar)return @[@"Viewer",@"Choose",@"Navigation",NSToolbarFlexibleSpaceItemIdentifier,@"Find"];
    return _toolbarOrder;
}
- (NSArray<NSToolbarItemIdentifier>*)toolbarAllowedItemIdentifiers:(NSToolbar*)bar{
    return [[self toolbarDefaultItemIdentifiers:bar] arrayByAddingObject:bar==_browserBar?@"BrowserWindowActions":@"WindowActions"];
}
- (NSToolbarItem*)toolbar:(NSToolbar*)bar itemForItemIdentifier:(NSToolbarItemIdentifier)identifier willBeInsertedIntoToolbar:(BOOL)flag{
    return _tools[identifier];
}
- (void)controlTextDidEndEditing:(NSNotification *)notification{
    if(notification.object==_zoomText||notification.object==_pageText){
        dispatch_async(dispatch_get_main_queue(),^{[self refresh];});
    }
}
- (NSMenuItem*)add:(NSMenu*)m title:(NSString*)title action:(SEL)sel key:(NSString*)k mods:(NSEventModifierFlags)mods{
    NSMenuItem *item=[m addItemWithTitle:title action:sel keyEquivalent:k];item.keyEquivalentModifierMask=mods;item.target=self;return item;
}
- (NSMenu*)sub:(NSString*)title parent:(NSMenu*)parent{
    NSMenu *m=[[NSMenu alloc] initWithTitle:title];[parent addItemWithTitle:title action:nil keyEquivalent:@""].submenu=m;return m;
}
- (void)buildMenu{
    NSMenu *bar=[NSMenu new],*app=[self sub:@"Meteor View" parent:bar];
    NSUInteger cmd=NSEventModifierFlagCommand,opt=NSEventModifierFlagOption,shift=NSEventModifierFlagShift;
    [app addItemWithTitle:@"關於 Meteor View" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [self add:app title:@"預設開啟程式…" action:@selector(openDefaults:) key:@"," mods:cmd];
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:@"隱藏 Meteor View" action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"隱藏其他程式" action:@selector(hideOtherApplications:) keyEquivalent:@"h"].keyEquivalentModifierMask=cmd|opt;
    [app addItemWithTitle:@"全部顯示" action:@selector(unhideAllApplications:) keyEquivalent:@""];
    [app addItem:NSMenuItem.separatorItem];
    [app addItemWithTitle:@"結束 Meteor View" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *file=[self sub:@"檔案" parent:bar];
    [self add:file title:@"開啟…" action:@selector(open:) key:@"o" mods:cmd];
    [self add:file title:@"開啟資料夾…" action:@selector(chooseFolder:) key:@"o" mods:cmd|shift];
    [self add:file title:@"瀏覽範例圖庫" action:@selector(showDemo:) key:@"" mods:0];
    _recentMenu=[self sub:@"最近開啟" parent:file];[self recents];
    [self add:file title:@"開啟分層範例" action:@selector(sample:) key:@"" mods:0];
    [self add:file title:@"開啟電子書範例" action:@selector(sampleBook:) key:@"" mods:0];
    [self add:file title:@"重新載入" action:@selector(retry:) key:@"r" mods:cmd];
    [self add:file title:@"用原本的程式開啟" action:@selector(openOriginal:) key:@"o" mods:cmd|opt];
    [self add:file title:@"在 Finder 顯示" action:@selector(reveal:) key:@"r" mods:cmd|shift];
    [file addItem:NSMenuItem.separatorItem];
    [self add:file title:@"關閉分頁" action:@selector(closeTab:) key:@"w" mods:cmd];
    [file addItemWithTitle:@"關閉視窗" action:@selector(performClose:) keyEquivalent:@"w"].keyEquivalentModifierMask=cmd|shift;
    [file addItem:NSMenuItem.separatorItem];
    [self add:file title:@"匯出 PNG…" action:@selector(export:) key:@"s" mods:cmd|shift];
    [self add:file title:@"列印…" action:@selector(printDocument:) key:@"p" mods:cmd];
    NSMenu *edit=[self sub:@"編輯" parent:bar];
    [edit addItemWithTitle:@"還原" action:@selector(undo:) keyEquivalent:@"z"];
    [edit addItemWithTitle:@"剪下" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"複製" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"貼上" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"全選" action:@selector(selectAll:) keyEquivalent:@"a"];
    [self add:edit title:@"搜尋檔名" action:@selector(findFile:) key:@"f" mods:cmd];
    [self add:edit title:@"複製圖片" action:@selector(copyPicture:) key:@"c" mods:cmd|shift];
    NSMenu *view=[self sub:@"顯示方式" parent:bar];
    [self add:view title:@"瀏覽模式" action:@selector(toggleBrowser:) key:@"b" mods:cmd];
    [view addItem:NSMenuItem.separatorItem];
    [self add:view title:@"放大" action:@selector(larger:) key:@"+" mods:cmd];
    [self add:view title:@"放大" action:@selector(larger:) key:@"=" mods:cmd].hidden=YES;
    view.itemArray.lastObject.allowsKeyEquivalentWhenHidden=YES;
    [self add:view title:@"縮小" action:@selector(smaller:) key:@"-" mods:cmd];
    [self add:view title:@"符合視窗" action:@selector(fit:) key:@"0" mods:cmd];
    [self add:view title:@"原始大小" action:@selector(actual:) key:@"1" mods:cmd];
    [view addItem:NSMenuItem.separatorItem];
    [self add:view title:@"資料夾側邊欄" action:@selector(toggleFolders:) key:@"s" mods:cmd|NSEventModifierFlagControl];
    [self add:view title:@"圖層側邊欄" action:@selector(toggleSide:) key:@"l" mods:cmd|opt];
    [self add:view title:@"顯示全部圖層" action:@selector(showAll:) key:@"" mods:0];
    [self add:view title:@"還原圖層顯示" action:@selector(restoreLayers:) key:@"0" mods:cmd|opt];
    [view addItem:NSMenuItem.separatorItem];
    [self add:view title:@"放大書中文字" action:@selector(largerText:) key:@">" mods:cmd];
    [self add:view title:@"縮小書中文字" action:@selector(smallerText:) key:@"<" mods:cmd];
    [self add:view title:@"還原書籍字級" action:@selector(resetText:) key:@"" mods:0];
    [view addItem:NSMenuItem.separatorItem];
    _backgroundMenu=[self sub:@"畫布背景" parent:view];
    for(NSString *s in @[@"白色",@"透明格紋",@"深色",@"中灰"]){
        NSInteger tag=_backgroundMenu.numberOfItems;NSMenuItem *i=[self add:_backgroundMenu title:s action:@selector(changeBackground:) key:@"" mods:0];
        i.tag=tag;i.state=_canvas.backdrop==tag?NSControlStateValueOn:NSControlStateValueOff;
    }
    [view addItem:NSMenuItem.separatorItem];
    [view addItemWithTitle:@"進入全螢幕" action:@selector(toggleFullScreen:) keyEquivalent:@"f"].keyEquivalentModifierMask=cmd|NSEventModifierFlagControl;
    NSMenu *go=[self sub:@"前往" parent:bar];
    [self add:go title:@"上一層資料夾" action:@selector(parentFolder:) key:[NSString stringWithFormat:@"%C",(unichar)NSUpArrowFunctionKey] mods:cmd];
    [self add:go title:@"上一張圖片" action:@selector(previousImage:) key:@"" mods:0];
    [self add:go title:@"下一張圖片" action:@selector(nextImage:) key:@"" mods:0];
    [self add:go title:@"上一頁" action:@selector(pageBack:) key:@"[" mods:cmd];
    [self add:go title:@"下一頁" action:@selector(pageNext:) key:@"]" mods:cmd];
    [go addItem:NSMenuItem.separatorItem];
    [self add:go title:@"上一個分頁" action:@selector(prevTab:) key:@"[" mods:cmd|shift];
    [self add:go title:@"下一個分頁" action:@selector(nextTab:) key:@"]" mods:cmd|shift];
    NSMenu *window=[self sub:@"視窗" parent:bar];
    [window addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [window addItemWithTitle:@"縮放" action:@selector(performZoom:) keyEquivalent:@""];
    NSApp.windowsMenu=window;
    NSMenu *help=[self sub:@"輔助說明" parent:bar];[self add:help title:@"Meteor View 使用說明" action:@selector(help:) key:@"?" mods:cmd];
    NSApp.helpMenu=help;NSApp.mainMenu=bar;
}
- (void)recents{
    [_recentMenu removeAllItems];NSArray *urls=_testing?@[]:NSDocumentController.sharedDocumentController.recentDocumentURLs;
    for(NSURL *url in urls){
        if(!MVSupported(url))continue;
        NSMenuItem *item=[self add:_recentMenu title:url.lastPathComponent action:@selector(reopen:) key:@"" mods:0];
        item.representedObject=url;item.toolTip=url.path;
    }
    if(!_recentMenu.numberOfItems)[_recentMenu addItemWithTitle:@"沒有最近開啟的檔案" action:nil keyEquivalent:@""];
    else{[_recentMenu addItem:NSMenuItem.separatorItem];
        [_recentMenu addItemWithTitle:@"清除選單" action:@selector(clearRecent:) keyEquivalent:@""].target=self;}
}
- (void)clearRecent:(id)sender{[NSDocumentController.sharedDocumentController clearRecentDocuments:nil];[self recents];}
- (BOOL)validateMenuItem:(NSMenuItem *)item{
    SEL action=item.action;
    if(action==@selector(toggleFolders:)){
        item.state=(_browsing||_foldersShown)?NSControlStateValueOn:NSControlStateValueOff;return !_browsing;
    }
    if(action==@selector(toggleBrowser:)){item.state=_browsing?NSControlStateValueOn:NSControlStateValueOff;return YES;}
    if(action==@selector(chooseFolder:)||action==@selector(showDemo:))return YES;
    if(action==@selector(findFile:))return _browsing;
    if(action==@selector(parentFolder:))return _browsing&&_browser.up.enabled;
    if(action==@selector(closeTab:))item.title=_browsing?@"關閉瀏覽模式":@"關閉分頁";
    if(action==@selector(pageBack:))item.title=_browsing?@"上一個資料夾":@"上一頁";
    if(action==@selector(pageNext:))item.title=_browsing?@"下一個資料夾":@"下一頁";
    if(action==@selector(retry:))item.title=_browsing?@"重新整理":@"重新載入";
    if(action==@selector(open:)||action==@selector(openDefaults:)||action==@selector(sample:)||action==@selector(sampleBook:)||action==@selector(help:)||
       action==@selector(reopen:)||action==@selector(clearRecent:)||action==@selector(closeTab:))return YES;
    if(_browsing){
        if(action==@selector(pageBack:))return _browser.back.enabled;
        if(action==@selector(pageNext:))return _browser.forward.enabled;
        return action==@selector(retry:)||action==@selector(reveal:);
    }
    if(action==@selector(previousImage:))return [self canStepImage:-1];
    if(action==@selector(nextImage:))return [self canStepImage:1];
    if(action==@selector(changeBackground:))return YES;
    if(action==@selector(openOriginal:)){
        NSURL *original=MVOriginalApplication(_current.url);
        item.title=original?[NSString stringWithFormat:@"用「%@」開啟",original.lastPathComponent.stringByDeletingPathExtension]:@"用原本的程式開啟";
        return original!=nil;
    }
    if(action==@selector(prevTab:)||action==@selector(nextTab:))return _tabs.count>1;
    if(action==@selector(retry:)||action==@selector(reveal:))return _current!=nil&&!_current.outputHandler;
    if(!_current.ready||_current.awaitingPage)return NO;
    if(action==@selector(pageBack:))return _current.page>1&&!_current.outputHandler;
    if(action==@selector(pageNext:))return _current.page<_current.pages&&!_current.outputHandler;
    if(action==@selector(toggleSide:)){
        item.title=_current.book?@"書籍目錄":@"圖層側邊欄";
        item.state=_sidebarShown?NSControlStateValueOn:NSControlStateValueOff;
        return _current.hasSidebar;
    }
    if(action==@selector(smallerText:)||action==@selector(largerText:)||action==@selector(resetText:)){
        if(![_current.info[@"book"][@"reflow"] boolValue]||_current.outputHandler)return NO;
        if(action==@selector(smallerText:))return _current.bookPoint>16;
        if(action==@selector(largerText:))return _current.bookPoint<48;
        return _current.bookPoint!=28;
    }
    if(action==@selector(restoreLayers:)||action==@selector(showAll:))return _current.layers.count>0&&!_current.outputHandler;
    if(action==@selector(printDocument:))return [_current.info[@"printable"] boolValue]&&!_current.outputHandler;
    if(action==@selector(export:)||action==@selector(copyPicture:))return [_current.info[@"copyable"] boolValue]&&!_current.outputHandler;
    return YES;
}
