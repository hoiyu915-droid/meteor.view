- (void)open:(id)sender{
    NSOpenPanel *panel=NSOpenPanel.openPanel;
    panel.allowedContentTypes=MVContentTypes();panel.canChooseDirectories=NO;panel.allowsMultipleSelection=YES;
    panel.prompt=@"開啟";panel.message=@"選擇一個或多個圖片檔、PDF 或電子書";
    [panel beginSheetModalForWindow:_window completionHandler:^(NSModalResponse response){
        if(response==NSModalResponseOK)[self openURLs:panel.URLs];
    }];
}
- (void)openDefaults:(id)sender{MVShowTypes(_window);}
- (void)reopen:(NSMenuItem*)sender{if(sender.representedObject)[self openURLs:@[sender.representedObject]];}
- (void)sample:(id)sender{
    NSURL *url=[NSBundle.mainBundle URLForResource:@"潮汐" withExtension:@"svg"];
    if(url)[self openURLs:@[url]];
}
- (void)sampleBook:(id)sender{
    NSURL *url=[NSBundle.mainBundle URLForResource:@"海岸來信" withExtension:@"epub" subdirectory:@"電子書"];
    if(url)[self openURLs:@[url]];
}
- (void)retry:(id)sender{
    if(_browsing){[_browser refresh:sender];return;}
    if(_current.outputHandler)return;
    [self cancelImageRequest];if(!_current.fromGallery)_current.imageOrder=nil;
    [_current reload];
}
- (void)selectTab:(id)sender{NSInteger i=[sender tag];if(i>=0&&i<(NSInteger)_tabs.count)[self select:_tabs[i]];}
- (void)closeTab:(id)sender{
    if(_browsing){[self hideBrowser];return;}
    if(!_current){[_window performClose:nil];return;}
    MVPage *target=_current;
    if([sender isKindOfClass:NSButton.class]&&[sender tag]>=0&&[sender tag]<(NSInteger)_tabs.count)target=_tabs[[sender tag]];
    [self closePage:target];
}
- (void)prevTab:(id)sender{if(_tabs.count)[self select:_tabs[([_tabs indexOfObject:_current]+_tabs.count-1)%_tabs.count]];}
- (void)nextTab:(id)sender{if(_tabs.count)[self select:_tabs[([_tabs indexOfObject:_current]+1)%_tabs.count]];}
- (void)openOriginal:(id)sender{
    NSURL *app=MVOriginalApplication(_current.url);if(!app)return;
    [NSWorkspace.sharedWorkspace openURLs:@[_current.url] withApplicationAtURL:app
        configuration:[NSWorkspaceOpenConfiguration configuration] completionHandler:^(NSRunningApplication *running,NSError *error){
        if(error)dispatch_async(dispatch_get_main_queue(),^{MVAlert(self.window,@"無法開啟原本的程式",error.localizedDescription);});
    }];
}
- (void)reveal:(id)sender{
    if(_browsing){[_browser showInFinder:sender];return;}
    if(_current.url)[NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[_current.url]];
}
- (void)pageBack:(id)sender{if(_browsing){[_browser previous:sender];return;}[_current choosePage:_current.page-1];}
- (void)pageNext:(id)sender{if(_browsing){[_browser next:sender];return;}[_current choosePage:_current.page+1];}
- (void)go:(id)sender{
    NSInteger page=_pageText.integerValue;[_window makeFirstResponder:_canvas];
    if(page>=1&&page<=_current.pages)[_current choosePage:page];else [self refresh];
}
- (void)fit:(id)sender{[_canvas applyFit];[_window makeFirstResponder:_canvas];}
- (void)zoom:(double)scale{
    [_canvas zoomTo:scale around:NSMakePoint(NSMidX(_canvas.bounds),NSMidY(_canvas.bounds))];[_window makeFirstResponder:_canvas];[self refresh];
}
- (void)actual:(id)sender{[self zoom:1.];}
- (void)larger:(id)sender{[self zoom:_current.scale*sqrt(2.)];}
- (void)smaller:(id)sender{[self zoom:_current.scale/sqrt(2.)];}
- (void)changeScale:(id)sender{
    NSString *s=[_zoomText.stringValue stringByReplacingOccurrencesOfString:@"," withString:@""];
    double scale=s.doubleValue/100.;[_window makeFirstResponder:_canvas];
    if(scale>0&&isfinite(scale))[self zoom:scale];else [self refresh];
}
- (void)zoomOption:(NSMenuItem*)sender{[self zoom:[sender.representedObject doubleValue]];}
- (void)chooseZoom:(NSButton*)sender{
    NSMenu *menu=[NSMenu new];[self add:menu title:@"符合視窗" action:@selector(fit:) key:@"" mods:0];
    for(NSNumber *n in @[@.125,@.25,@.5,@1,@2,@4,@8,@16,@64,@100,@1000,@10000]){
        NSMenuItem *i=[self add:menu title:MVPercent(n.doubleValue) action:@selector(zoomOption:) key:@"" mods:0];
        i.representedObject=n;if(fabs(n.doubleValue-_current.scale)<.00001)i.state=NSControlStateValueOn;
    }
    [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(-70,-2) inView:sender];
}
- (void)openBackground:(NSButton*)sender{[_backgroundMenu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,-4) inView:sender];}
- (void)changeBackground:(NSMenuItem*)sender{
    _canvas.backdrop=sender.tag;
    for(NSMenuItem *i in _backgroundMenu.itemArray)i.state=i.tag==sender.tag?NSControlStateValueOn:NSControlStateValueOff;
    if(!_testing)[NSUserDefaults.standardUserDefaults setInteger:sender.tag forKey:@"Paper"];
    _canvas.needsDisplay=YES;
}
- (void)cancel:(id)sender{
    if(_browsing)[self hideBrowser];
    else if(_current.outputHandler)[_current cancelOutput];
    else if(_backToBrowser&&sender!=_cancelButton)[self showBrowserAt:nil];
    else if(_current.firstLoad)[self closePage:_current];
    else if(_current.solo>=0)[_current toggle:_current.solo solo:YES];
    else [_canvas applyFit];
}
- (NSSize)outputSize:(MVPage*)d longest:(CGFloat)target{
    double longest=MAX(d.size.width,d.size.height);
    double scale=MIN(target/longest,sqrt(46000000./(d.size.width*d.size.height)));
    return NSMakeSize(MAX(1,round(scale*d.size.width)),MAX(1,round(scale*d.size.height)));
}
- (void)export:(id)sender{
    MVPage *d=_current;if(!d.ready||![d.info[@"copyable"] boolValue]||d.outputHandler)return;
    NSSavePanel *save=NSSavePanel.savePanel;save.allowedContentTypes=@[UTTypePNG];
    NSString *stem=d.url.lastPathComponent.stringByDeletingPathExtension;
    if(d.pages>1)stem=[stem stringByAppendingFormat:@"-%ld",(long)d.page];
    save.nameFieldStringValue=[stem stringByAppendingString:@"-匯出.png"];
    save.title=d.book?@"匯出目前頁面":@"匯出可見圖層";save.prompt=@"匯出";
    NSView *line=[[NSView alloc] initWithFrame:NSMakeRect(0,0,404,54)];
    NSTextField *hint=MVLabel(@"輸出尺寸",13,NSFontWeightRegular);hint.frame=NSMakeRect(7,22,80,21);[line addSubview:hint];
    NSPopUpButton *sizes=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(89,17,300,30) pullsDown:NO];
    double longest=MAX(d.size.width,d.size.height);
    NSMutableArray<NSValue*> *choices=[NSMutableArray array];
    for(NSNumber *n in @[@(MIN(12000.,longest)),@1024,@2048,@4096,@8192]){
        NSSize size=[self outputSize:d longest:n.doubleValue];NSValue *v=[NSValue valueWithSize:size];
        if([choices containsObject:v])continue;
        NSString *suffix=choices.count?@"":(fabs(MAX(size.width,size.height)-longest)<1?@"  ·  原始尺寸":@"  ·  尺寸上限");
        [sizes addItemWithTitle:[NSString stringWithFormat:@"%.0f × %.0f px%@",size.width,size.height,suffix]];[choices addObject:v];
    }
    [line addSubview:sizes];save.accessoryView=line;
    [save beginSheetModalForWindow:_window completionHandler:^(NSModalResponse response){
        if(response!=NSModalResponseOK||d.closed)return;
        NSURL *target=save.URL;
        if([target.URLByResolvingSymlinksInPath.path isEqual:d.url.URLByResolvingSymlinksInPath.path]){
            MVAlert(self.window,@"請另選檔名",@"為保留原始圖片，匯出時請使用另一個檔名。");return;
        }
        [d outputAtSize:choices[sizes.indexOfSelectedItem].sizeValue handler:^(NSImage *image,NSString *error){
            if(!image){MVAlert(self.window,@"無法匯出",error);return;}
            CGImageRef cg=CGImageRetain([image CGImageForProposedRect:NULL context:nil hints:nil]);
            dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
                @autoreleasepool{
                    NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithCGImage:cg];CGImageRelease(cg);
                    NSData *data=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];NSError *err=nil;
                    BOOL ok=data&&[data writeToURL:target options:NSDataWritingAtomic error:&err];
                    dispatch_async(dispatch_get_main_queue(),^{
                        if(ok)[self showMessage:[@"已匯出  " stringByAppendingString:target.lastPathComponent]];
                        else MVAlert(self.window,@"無法儲存 PNG",err.localizedDescription?:@"編碼失敗。");
                    });
                }
            });
        }];
    }];
}
- (void)copyPicture:(id)sender{
    MVPage *d=_current;if(!d.ready||![d.info[@"copyable"] boolValue])return;
    [d outputAtSize:[self outputSize:d longest:MIN(4096.,MAX(d.size.width,d.size.height))] handler:^(NSImage *image,NSString *err){
        if(!image){MVAlert(self.window,@"無法複製",err);return;}
        NSPasteboard *pb=NSPasteboard.generalPasteboard;[pb clearContents];[pb writeObjects:@[image]];
        [self showMessage:@"已複製所顯示的圖片"];
    }];
}
- (void)printDocument:(id)sender{
    MVPage *d=_current;
    if(!d.ready||d.outputHandler||![d.info[@"printable"] boolValue])return;
    if([d.info[@"format"] isEqual:@"PDF"]){MVPrintPDF(d.url,_window);return;}
    double maxEdge=([d.info[@"format"] isEqual:@"SVG"]||[d.info[@"book"][@"reflow"] boolValue])?3600.:MIN(4096.,MAX(d.size.width,d.size.height));
    [d outputAtSize:[self outputSize:d longest:maxEdge] handler:^(NSImage *image,NSString *err){
        if(!image){MVAlert(self.window,@"無法準備列印",err);return;}
        MVPrintImage(image,self.window);
    }];
}
- (void)help:(id)sender{
    NSURL *url=[NSBundle.mainBundle URLForResource:@"使用說明" withExtension:@"txt"];
    if(url)[NSWorkspace.sharedWorkspace openURL:url];
}
