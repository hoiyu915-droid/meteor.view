// The right rail is shared with the layer panel. Chapter rows navigate to
// page numbers but never become layer indices or alter visibility state.
- (void)setupReadingTools{
    _readingTools=[[NSView alloc] initWithFrame:NSZeroRect];
    _readingSmaller=[NSButton buttonWithTitle:@"A−" target:self action:@selector(smallerText:)];
    _readingLarger=[NSButton buttonWithTitle:@"A＋" target:self action:@selector(largerText:)];
    _readingSize=[NSButton buttonWithTitle:@"28 pt" target:self action:@selector(resetText:)];
    _readingSmaller.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    _readingLarger.font=[NSFont systemFontOfSize:16 weight:NSFontWeightMedium];
    _readingSize.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
    _readingSmaller.toolTip=@"縮小文字";_readingLarger.toolTip=@"放大文字";_readingSize.toolTip=@"還原預設字級";
    for(NSButton *b in @[_readingSmaller,_readingSize,_readingLarger]){
        [b setAccessibilityLabel:b.toolTip];b.bezelStyle=NSBezelStyleTexturedRounded;
        b.focusRingType=NSFocusRingTypeNone;[_readingTools addSubview:b];
    }
    [_sideBody addSubview:_readingTools];_readingTools.hidden=YES;
}
- (void)layoutReadingTools:(CGFloat)width{
    _readingTools.frame=NSMakeRect(12,45,width-24,31);
    CGFloat side=floor((width-24-80)/2);
    _readingSmaller.frame=NSMakeRect(0,1,side,28);
    _readingSize.frame=NSMakeRect(side+4,1,72,28);
    _readingLarger.frame=NSMakeRect(side+80,1,side,28);
}
- (void)refreshBookSidebar{
    MVPage *d=_current;
    NSDictionary *book=d.info[@"book"];
    BOOL text=[book[@"reflow"] boolValue],comic=[book[@"comic"] boolValue];
    _sideTitle.stringValue=comic?@"頁面":@"目錄";
    _layerCount.stringValue=[NSString stringWithFormat:@"%ld / %lu",(long)(d.chapterIndex+1),(unsigned long)d.chapters.count];
    _layerCount.toolTip=comic?@"目前頁面 / 總頁數":@"目前章節 / 章節總數";
    _search.placeholderString=comic?@"搜尋頁面檔名":@"搜尋章節";
    _resetButton.hidden=_showAllButton.hidden=YES;_readingTools.hidden=!text;
    _readingSize.title=[NSString stringWithFormat:@"%ld pt",(long)d.bookPoint];
    _readingSmaller.enabled=d.bookPoint>16;_readingLarger.enabled=d.bookPoint<48;
    _readingSize.enabled=d.bookPoint!=28;
    _infoLabel.stringValue=book[@"bookTitle"]?:d.url.lastPathComponent;_infoLabel.toolTip=_infoLabel.stringValue;
    _layerTip.stringValue=text?@"按章節跳頁。A− 和 A＋會重新排版，按中間的字級可還原。":@"按名稱跳到該頁。整頁檢視時，雙指左右滑動即可翻頁。";
    NSString *keyword=_search.stringValue;
    NSMutableArray *rows=[NSMutableArray array];
    for(NSDictionary *r in d.chapters){
        if(!keyword.length||[r[@"name"] localizedCaseInsensitiveContainsString:keyword])[rows addObject:r];
    }
    _rows=rows;
    [self layoutSidebar];[_table reloadData];
    if(!rows.count)_layerTip.stringValue=@"找不到符合的項目，請試試其他字詞。";
    if(!keyword.length&&d.chapterIndex<(NSInteger)_rows.count)[_table scrollRowToVisible:d.chapterIndex];
}
- (NSView*)chapterCell:(NSDictionary*)row width:(CGFloat)width{
    NSInteger number=[row[@"page"] integerValue];
    BOOL active=number==[_current.chapters[_current.chapterIndex][@"page"] integerValue];
    NSTableCellView *line=[[NSTableCellView alloc] initWithFrame:NSMakeRect(0,0,width,33)];
    line.wantsLayer=YES;line.layer.cornerRadius=7;
    if(active)line.layer.backgroundColor=[MVTint() colorWithAlphaComponent:.15].CGColor;
    NSColor *accent=MVIsDark(_sideBody)?MVRGB(0x70d2d8):MVRGB(0x086871);
    NSString *name=row[@"name"];
    NSButton *title=[NSButton buttonWithTitle:name target:self action:@selector(jumpChapter:)];
    title.bordered=NO;title.tag=number;title.alignment=NSTextAlignmentLeft;
    title.lineBreakMode=NSLineBreakByTruncatingTail;
    title.font=[NSFont systemFontOfSize:13 weight:active?NSFontWeightSemibold:NSFontWeightRegular];
    title.contentTintColor=active?accent:NSColor.labelColor;
    title.toolTip=[NSString stringWithFormat:@"%@  ·  第 %ld 頁",name,(long)number];
    [title setAccessibilityLabel:title.toolTip];title.frame=NSMakeRect(9,2,MAX(25,width-68),29);
    title.autoresizingMask=NSViewWidthSizable;[line addSubview:title];
    NSButton *page=[NSButton buttonWithTitle:[NSString stringWithFormat:@"%ld",(long)number] target:self action:@selector(jumpChapter:)];
    page.bordered=NO;page.tag=number;page.alignment=NSTextAlignmentRight;
    page.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightRegular];
    page.contentTintColor=active?accent:NSColor.secondaryLabelColor;page.toolTip=title.toolTip;
    page.frame=NSMakeRect(width-57,2,47,29);page.autoresizingMask=NSViewMinXMargin;
    [line addSubview:page];return line;
}
- (void)jumpChapter:(id)sender{
    [_current choosePage:[sender tag]];[_window makeFirstResponder:_canvas];
}
- (void)smallerText:(id)sender{[_current chooseBookPoint:_current.bookPoint-2];[_window makeFirstResponder:_canvas];}
- (void)largerText:(id)sender{[_current chooseBookPoint:_current.bookPoint+2];[_window makeFirstResponder:_canvas];}
- (void)resetText:(id)sender{[_current chooseBookPoint:28];[_window makeFirstResponder:_canvas];}
