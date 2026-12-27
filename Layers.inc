- (void)setupSidebar{
    _side=[[NSVisualEffectView alloc] initWithFrame:NSZeroRect];_side.material=NSVisualEffectMaterialSidebar;
    _side.blendingMode=NSVisualEffectBlendingModeWithinWindow;_side.state=NSVisualEffectStateFollowsWindowActiveState;
    [_root addSubview:_side];
    _sideBody=pane(4,self);[_side addSubview:_sideBody];
    _sideTitle=MVLabel(@"圖層",15,NSFontWeightSemibold);
    _layerCount=MVLabel(@"",12,NSFontWeightRegular);_layerCount.textColor=NSColor.secondaryLabelColor;
    _layerCount.alignment=NSTextAlignmentRight;
    _resetButton=MVButton(@"arrow.counterclockwise",@"還原原始顯示狀態  ⌥⌘0",self,@selector(restoreLayers:));
    _showAllButton=MVButton(@"eye",@"顯示全部圖層",self,@selector(showAll:));
    _search=[[NSSearchField alloc] initWithFrame:NSZeroRect];_search.placeholderString=@"搜尋圖層";
    _search.delegate=self;_search.sendsSearchStringImmediately=YES;
    _layerScroll=[[NSScrollView alloc] initWithFrame:NSZeroRect];_layerScroll.drawsBackground=NO;
    _layerScroll.hasVerticalScroller=YES;_layerScroll.autohidesScrollers=YES;_layerScroll.borderType=NSNoBorder;
    _table=[[NSTableView alloc] initWithFrame:NSMakeRect(0,0,240,440)];_table.headerView=nil;
    _table.intercellSpacing=NSMakeSize(0,2);_table.rowHeight=33;_table.style=NSTableViewStylePlain;
    _table.backgroundColor=NSColor.clearColor;_table.selectionHighlightStyle=NSTableViewSelectionHighlightStyleNone;
    _table.usesAlternatingRowBackgroundColors=NO;_table.allowsEmptySelection=YES;_table.focusRingType=NSFocusRingTypeNone;
    _table.delegate=self;_table.dataSource=self;_table.columnAutoresizingStyle=NSTableViewUniformColumnAutoresizingStyle;
    NSTableColumn *column=[[NSTableColumn alloc] initWithIdentifier:@"Layer"];column.resizingMask=NSTableColumnAutoresizingMask;
    [_table addTableColumn:column];_layerScroll.documentView=_table;
    _layerTip=MVLabel(@"",11.5,NSFontWeightRegular);_layerTip.textColor=NSColor.secondaryLabelColor;_layerTip.maximumNumberOfLines=3;
    _layerTip.lineBreakMode=NSLineBreakByWordWrapping;_layerTip.cell.wraps=YES;
    _infoLabel=MVLabel(@"",11.5,NSFontWeightMedium);_infoLabel.textColor=NSColor.secondaryLabelColor;
    for(NSView *v in @[_sideTitle,_layerCount,_resetButton,_showAllButton,_search,_layerScroll,_layerTip,_infoLabel])[_sideBody addSubview:v];
    [self setupReadingTools];
}
- (void)layoutSidebar{
    CGFloat w=NSWidth(_sideBody.bounds),h=NSHeight(_sideBody.bounds);if(w<150)return;
    _sideTitle.frame=NSMakeRect(16,15,65,24);_layerCount.frame=NSMakeRect(68,17,w-150,19);
    _showAllButton.frame=NSMakeRect(w-74,9,30,32);_resetButton.frame=NSMakeRect(w-40,9,30,32);
    BOOL book=_current.book;
    BOOL searchable=book?_current.chapters.count>5:_current.layers.count>7;
    CGFloat start=book&&!_readingTools.hidden?85:48;
    [self layoutReadingTools:w];
    if(book)_layerCount.frame=NSMakeRect(76,17,w-94,19);
    _search.hidden=!searchable;_search.frame=NSMakeRect(12,start,w-24,24);
    CGFloat top=start+(searchable?37:1);_layerScroll.frame=NSMakeRect(6,top,w-12,MAX(10,h-top-86));
    CGFloat tw=MAX(80,_layerScroll.contentSize.width);
    [_table.tableColumns.firstObject setWidth:tw];
    [_table setFrameSize:NSMakeSize(tw,MAX(_layerScroll.contentSize.height,_rows.count*35))];
    _infoLabel.frame=NSMakeRect(16,h-72,w-29,19);_layerTip.frame=NSMakeRect(16,h-50,w-29,45);
}
- (void)refreshSidebar{
    if(!_table)return;
    if(_current.book&&_current.chapters.count){[self refreshBookSidebar];return;}
    _readingTools.hidden=YES;_resetButton.hidden=_showAllButton.hidden=NO;
    _search.placeholderString=@"搜尋圖層";_sideTitle.stringValue=@"圖層";_infoLabel.toolTip=nil;
    NSString *keyword=_search.stringValue;
    NSArray *layers=_current.layers?:@[];
    NSMutableArray *visible=[NSMutableArray array];
    NSInteger fold=NSIntegerMax;NSUInteger n=0;
    for(NSUInteger i=0;i<layers.count;i++){
        NSDictionary *r=layers[i];NSInteger index=[r[@"index"] integerValue],depth=[r[@"depth"] integerValue];
        if([_current visible:index])n++;
        if(keyword.length){if(![r[@"name"] localizedCaseInsensitiveContainsString:keyword])continue;}
        else{
            if(depth>fold)continue;
            fold=[_current.collapsed containsIndex:index]?depth:NSIntegerMax;
        }
        BOOL children=i+1<layers.count&&[layers[i+1][@"parent"] integerValue]==index;
        NSMutableDictionary *row=[r mutableCopy];row[@"group"]=@(children);[visible addObject:row];
    }
    _rows=visible;
    _layerCount.stringValue=[NSString stringWithFormat:@"%lu / %lu",(unsigned long)n,(unsigned long)layers.count];
    _layerCount.toolTip=@"可見圖層及群組數 / 總數";
    _infoLabel.stringValue=_current.solo>=0?@"只顯示所選圖層":@"⌥ 點眼睛可單獨顯示";
    if([_current.info[@"truncated"] boolValue])_layerTip.stringValue=@"圖層過多，僅列出前 4,096 組。其餘內容按原狀繪製。";
    else if([_current.info[@"format"] isEqual:@"PSD"])_layerTip.stringValue=@"切換後為像素預覽。遮色片和部分特效可能不同。";
    else if(_current.solo>=0)_layerTip.stringValue=@"再按一次獨顯按鈕，即可返回之前的顯示組合。";
    else if(layers.count==1&&[layers.firstObject[@"index"] intValue]==0)_layerTip.stringValue=@"原圖沒有獨立群組，只有一個內容圖層。";
    else _layerTip.stringValue=@"按右側圓點可獨顯。切換圖層不會修改原檔。";
    [self layoutSidebar];[_table reloadData];
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView{return (NSInteger)_rows.count;}
- (BOOL)tableView:(NSTableView*)table shouldSelectRow:(NSInteger)row{return NO;}
- (NSView*)tableView:(NSTableView*)table viewForTableColumn:(NSTableColumn*)column row:(NSInteger)i{
    if(i<0||i>=(NSInteger)_rows.count)return nil;
    if(_current.book&&_current.chapters.count)return [self chapterCell:_rows[i] width:column.width];
    NSDictionary *r=_rows[i];NSInteger index=[r[@"index"] integerValue];BOOL shown=[_current visible:index];
    BOOL group=[r[@"group"] boolValue],solo=_current.solo==index,fold=[_current.collapsed containsIndex:index];
    CGFloat w=column.width;NSTableCellView *line=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,w,33)];
    line.wantsLayer=YES;line.layer.cornerRadius=6;
    if(solo)line.layer.backgroundColor=[MVTint() colorWithAlphaComponent:.13].CGColor;
    NSButton *eye=MVButton(shown?@"eye":@"eye.slash",shown?@"隱藏圖層，按住 ⌥ 可獨顯":@"顯示圖層，按住 ⌥ 可獨顯",self,@selector(toggleLayer:));
    eye.contentTintColor=shown?NSColor.labelColor:NSColor.tertiaryLabelColor;
    eye.frame=NSMakeRect(2,2,30,29);eye.tag=index;[line addSubview:eye];
    CGFloat x=34+MIN(5,[r[@"depth"] integerValue])*12;
    if(group){
        NSButton *arrow=MVButton(fold?@"chevron.right":@"chevron.down",fold?@"展開群組":@"收起群組",self,@selector(collapse:));
        arrow.image=MVSymbol(fold?@"chevron.right":@"chevron.down",10);arrow.tag=index;
        arrow.frame=NSMakeRect(x-2,4,16,25);arrow.contentTintColor=NSColor.secondaryLabelColor;[line addSubview:arrow];x+=15;
    }
    NSImageView *icon=[NSImageView imageViewWithImage:MVSymbol(group?@"folder":@"square.on.square",13)];
    icon.contentTintColor=shown?(group?MVTint():NSColor.secondaryLabelColor):NSColor.tertiaryLabelColor;
    icon.frame=NSMakeRect(x,7,17,19);[line addSubview:icon];x+=22;
    NSString *name=r[@"name"];
    NSButton *title=[NSButton buttonWithTitle:name target:self action:@selector(toggleLayer:)];
    title.bordered=NO;title.tag=index;title.alignment=NSTextAlignmentLeft;title.lineBreakMode=NSLineBreakByTruncatingMiddle;
    title.font=[NSFont systemFontOfSize:13 weight:group?NSFontWeightSemibold:NSFontWeightRegular];
    title.contentTintColor=shown?NSColor.labelColor:NSColor.tertiaryLabelColor;
    title.toolTip=[NSString stringWithFormat:@"%@   ·   %@ 個物件",name,MVNumber([r[@"objects"] longLongValue])];
    title.frame=NSMakeRect(x,2,MAX(16,w-x-33),29);title.autoresizingMask=NSViewWidthSizable;[line addSubview:title];
    NSButton *isolate=MVButton(solo?@"record.circle":@"circle",solo?@"取消獨顯":@"只顯示這一層",self,@selector(soloLayer:));
    isolate.tag=index;isolate.frame=NSMakeRect(w-31,2,28,29);isolate.autoresizingMask=NSViewMinXMargin;
    isolate.contentTintColor=solo?MVTint():NSColor.tertiaryLabelColor;
    [line addSubview:isolate];return line;
}
- (void)controlTextDidChange:(NSNotification*)n{if(n.object==_search)[self refreshSidebar];}
- (void)toggleSide:(id)sender{
    if(!_current.hasSidebar)return;
    _sidebarShown=!_sidebarShown;if(!_testing)[NSUserDefaults.standardUserDefaults setBool:!_sidebarShown forKey:@"HideSide"];
    [self layout];[self refreshSidebar];[_window makeFirstResponder:_canvas];
}
- (void)collapse:(id)sender{
    NSInteger i=[sender tag];
    if([_current.collapsed containsIndex:i])[_current.collapsed removeIndex:i];else [_current.collapsed addIndex:i];
    [self refreshSidebar];
}
- (void)toggleLayer:(id)sender{[_current toggle:[sender tag] solo:(NSApp.currentEvent.modifierFlags&NSEventModifierFlagOption)!=0];}
- (void)soloLayer:(id)sender{[_current toggle:[sender tag] solo:YES];}
- (void)restoreLayers:(id)sender{
    if(_current.outputHandler)return;
    [_current setOriginalLayers];[_current refreshLayers];
}
- (void)showAll:(id)sender{
    if(_current.outputHandler)return;
    [_current.hidden removeAllIndexes];_current.solo=-1;_current.savedHidden=nil;[_current refreshLayers];
}
