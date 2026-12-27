// A gallery tab follows its filtered, sorted wall. A Finder tab enumerates
// only on the first navigation request and never starts thumbnail renderers.
- (void)cancelImageRequest{
    _imageRequest++;_readingImages=NO;_queuedSteps=0;
}
- (void)previousImage:(id)sender{[self stepImage:-1];}
- (void)nextImage:(id)sender{[self stepImage:1];}
- (BOOL)canStepImage:(NSInteger)delta{
    MVPage *d=_current;
    if(!d||d.paged||d.outputHandler||_browsing||_finishing||d.closed)return NO;
    if(!d.imageOrder)return YES;
    NSInteger pos=d.imageIndex+delta;
    return pos>=0&&pos<(NSInteger)d.imageOrder.count;
}
- (void)stepImage:(NSInteger)delta{
    MVPage *d=_current;
    if(!delta||!d||_finishing||_browsing||d.closed||d.paged||d.outputHandler)return;
    if(!d.imageOrder){
        _queuedSteps+=delta;
        if(_readingImages)return;
        _readingImages=YES;NSInteger request=++_imageRequest;
        [self refresh];
        __weak MVApp *weak=self;__weak MVPage *prior=d;
        MVReadImages(d.url.URLByDeletingLastPathComponent,^(NSArray<NSURL*> *files,NSError *error){
            MVApp *app=weak;MVPage *page=prior;
            if(!app||app.imageRequest!=request)return;
            NSInteger steps=app.queuedSteps;[app cancelImageRequest];
            if(!page||page.closed||app.current!=page||app.browsing||app.finishing)return;
            NSUInteger index=[files indexOfObjectPassingTest:^BOOL(NSURL *url,NSUInteger i,BOOL *stop){
                return [url.lastPathComponent isEqual:page.url.lastPathComponent];
            }];
            if(error||index==NSNotFound){
                [app showMessage:error?@"無法讀取同一資料夾的圖片":@"找不到目前圖片，請重新開啟資料夾"];return;
            }
            page.imageOrder=files;page.imageIndex=index;
            [app refresh];[app stepImage:steps];
        });
        return;
    }
    if(![self canStepImage:delta>0?1:-1]){
        [self showMessage:d.imageOrder.count<=1?@"只有這一張圖片":(delta>0?@"已是最後一張圖片":@"已是第一張圖片")];return;
    }
    NSInteger next=MAX(0,MIN((NSInteger)d.imageOrder.count-1,d.imageIndex+delta));
    NSURL *target=[d.imageOrder[next] URLByStandardizingPath];
    NSUInteger slot=[_tabs indexOfObjectIdenticalTo:d];
    if(slot==NSNotFound)return;
    MVPage *replacement=nil;
    for(MVPage *open in _tabs)if([open.url.path isEqual:target.path]){replacement=open;break;}
    if(!replacement){
        replacement=[[MVPage alloc] initWithURL:target owner:self];
        d.closed=YES;[d stop];_tabs[slot]=replacement;
    }
    replacement.fromGallery=d.fromGallery;replacement.revealOnReturn=YES;
    replacement.imageOrder=d.imageOrder;replacement.imageIndex=next;
    [self select:replacement];
}
- (void)refreshNavigation{
    MVPage *d=_current;
    BOOL images=d&&!d.paged&&d.pages<2;
    BOOL visible=images||d.pages>1;
    BOOL pagesReady=d.ready&&!d.awaitingPage&&!d.outputHandler;
    _prevButton.enabled=images?[self canStepImage:-1]:(pagesReady&&d.page>1);
    _nextButton.enabled=images?[self canStepImage:1]:(pagesReady&&d.page<d.pages);
    _prevButton.action=images?@selector(previousImage:):@selector(pageBack:);
    _nextButton.action=images?@selector(nextImage:):@selector(pageNext:);
    _prevButton.toolTip=images?@"上一張圖片  ←":(d.paged?@"上一頁  ←":@"上一頁  Page Up");
    _nextButton.toolTip=images?@"下一張圖片  →":(d.paged?@"下一頁  →":@"下一頁  Page Down");
    [_prevButton setAccessibilityLabel:_prevButton.toolTip];[_nextButton setAccessibilityLabel:_nextButton.toolTip];
    _pageText.hidden=_pageCount.hidden=images;_imageCount.hidden=!images;
    _pageTools.hidden=!visible;
    if(images){
        _imageCount.stringValue=d.imageOrder?[NSString stringWithFormat:@"%ld / %lu",(long)d.imageIndex+1,(unsigned long)d.imageOrder.count]:
            (_readingImages?@"讀取中…":@"同資料夾");
        _imageCount.toolTip=d.fromGallery?@"依縮圖牆的搜尋、篩選與排序切換圖片":@"按檔案名稱順序切換圖片";
    }else{
        if(!_pageText.currentEditor)_pageText.stringValue=[NSString stringWithFormat:@"%ld",(long)MAX(1,d.page)];
        _pageCount.stringValue=[NSString stringWithFormat:@"/ %ld",(long)MAX(1,d.pages)];
    }
    if(!_browsing&&_viewerBar&&_window.toolbar==_viewerBar){
        NSUInteger i=[_viewerBar.items indexOfObjectIdenticalTo:_tools[@"Pages"]];
        if(i!=NSNotFound&&!visible)[_viewerBar removeItemAtIndex:i];
        if(i==NSNotFound&&visible){
            NSUInteger browse=[_viewerBar.items indexOfObjectIdenticalTo:_tools[@"Browse"]];
            [_viewerBar insertItemWithItemIdentifier:@"Pages" atIndex:browse==NSNotFound?0:browse+1];
        }
    }
}
