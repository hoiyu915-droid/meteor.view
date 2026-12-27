@interface MVApp (MVTestNavigation)
- (void)syncWindowActions;
@end
static void arrow(MVApp *app,BOOL right,NSEventModifierFlags mods=0){
    unichar ch=right?NSRightArrowFunctionKey:NSLeftArrowFunctionKey;
    NSString *s=[NSString stringWithCharacters:&ch length:1];
    [app.canvas keyDown:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:mods timestamp:0 windowNumber:app.window.windowNumber context:nil characters:s
        charactersIgnoringModifiers:s isARepeat:NO keyCode:right?124:123]];
}
static int checkControls(MVApp *app,NSString *out){
    const NSWindowStyleMask required=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable;
    CHECK((app.window.styleMask&required)==required);
    NSWindowButton controls[]={NSWindowCloseButton,NSWindowMiniaturizeButton,NSWindowZoomButton};
    for(auto type:controls){
        NSButton *native=[app.window standardWindowButton:type];
        CHECK(native&&native.enabled&&!native.hidden);
    }
    [app setValue:@YES forKey:@"sharingControls"];[app syncWindowActions];[app syncWindowActions];
    auto check=^BOOL(NSString *key){
        [app.window.contentView.superview layoutSubtreeIfNeeded];[app.window displayIfNeeded];
        NSArray *items=app.window.toolbar.items;
        NSToolbarItem *item=items.firstObject;
        if(![item.itemIdentifier isEqual:key]||item.view.subviews.count!=3||item.view.window!=app.window){
            NSLog(@"Missing controls %@, items %@, children %lu, attached %d",key,[items valueForKey:@"itemIdentifier"],item.view.subviews.count,item.view.window==app.window);
            return NO;
        }
        NSUInteger matches=0;
        for(NSToolbarItem *other in items)if([other.itemIdentifier isEqual:key])matches++;
        for(NSInteger i=0;i<3;i++){
            NSButton *button=(NSButton*)item.view.subviews[i];
            if(button.tag!=i||!button.enabled||!button.accessibilityLabel.length||!button.action||!button.target)return NO;
        }
        return matches==1;
    };
    [app.window.contentView.superview layoutSubtreeIfNeeded];
    CHECK(check(@"BrowserWindowActions"));[app hideBrowser];CHECK(check(@"WindowActions"));
    shot(app,out,@"17-shared-preview");
    NSRect full=app.window.frame;[app.window setContentSize:NSMakeSize(740,474)];[app layout];
    shot(app,out,@"18-sharing-compact");CHECK(check(@"WindowActions"));
    CHECK([app.viewerBar.visibleItems containsObject:app.viewerBar.items.lastObject]);
    [app toggleBrowser:nil];CHECK(check(@"BrowserWindowActions"));
    shot(app,out,@"19-gallery-compact");CHECK([app.browserBar.visibleItems containsObject:app.browserBar.items.lastObject]);
    [app.window setFrame:full display:NO];[app layout];
    [app setValue:@NO forKey:@"sharingControls"];[app syncWindowActions];
    CHECK([app.browserBar.items.firstObject.itemIdentifier isEqual:@"Viewer"]);
    [app hideBrowser];CHECK([app.viewerBar.items.firstObject.itemIdentifier isEqual:@"Browse"]);
    [app toggleBrowser:nil];
    puts("PASS native controls and sharing-session fallback in both toolbars, no duplicates after switching");fflush(stdout);
    return 0;
}
static int navigationChecks(MVApp *app,NSString *out){
    [app showBrowserAt:MVDemoFolder()];CHECK(galleryWait(app,12,8));MVBrowser *b=app.browser;
    [b.sort selectItemAtIndex:2];b.query.stringValue=@"0";[b updateResults:b.sort];
    NSArray<NSURL*> *sequence=b.imageFiles;
    CHECK(sequence.count==10);
    b.grid.selectionIndexPaths=[NSSet setWithObject:[NSIndexPath indexPathForItem:0 inSection:0]];
    [b openSelection:nil];CHECK(ready(app.current));CHECK(app.current.fromGallery);
    CHECK(app.current.imageOrder.count==sequence.count&&app.current.imageIndex==0);
    CHECK(!app.prevButton.enabled&&app.nextButton.enabled);MVPage *initial=app.current;
    arrow(app,NO);CHECK(app.current==initial);
    arrow(app,YES);CHECK(initial.closed&&!initial.process&&ready(app.current));
    CHECK([app.current.url.path isEqual:sequence[1].path]&&app.tabs.count==1&&app.current.imageIndex==1);
    [app.prevButton performClick:nil];CHECK(ready(app.current)&&[app.current.url.path isEqual:sequence[0].path]);
    [app.nextButton performClick:nil];CHECK(ready(app.current)&&app.current.imageIndex==1);
    [app cancel:nil];CHECK(app.browsing&&[b.query.stringValue isEqual:@"0"]&&b.sort.indexOfSelectedItem==2);
    CHECK([b.selectedFiles.firstObject.path isEqual:sequence[1].path]);
    [b.sort selectItemAtIndex:0];b.query.stringValue=@"";[b updateResults:b.sort];CHECK(galleryWait(app,12,8));
    [b openSelection:nil];CHECK(app.current.imageOrder.count==12);
    CHECK(ready(app.current));shot(app,out,@"15-image-order");
    [app cancel:nil];CHECK(checkControls(app,out)==0);
    [app hideBrowser];for(MVPage *d in [app.tabs copy])[app closePage:d];[app hideBrowser];
    NSURL *dir=[NSURL fileURLWithPath:[out stringByAppendingPathComponent:@"Browser fixtures"] isDirectory:YES];
    auto asset=^NSURL*(NSInteger i){return [dir URLByAppendingPathComponent:[NSString stringWithFormat:@"圖 %ld.SVG",(long)i]];};
    [app openURLs:@[asset(8),asset(11)]];CHECK(ready(app.current)&&!app.current.imageOrder);
    MVPage *other=app.tabs.lastObject;CHECK(ready(other));
    arrow(app,YES);arrow(app,YES);
    CHECK(waitUntil(^BOOL{return [app.current.url.lastPathComponent isEqual:@"圖 10.SVG"];},5));
    CHECK(ready(app.current)&&app.tabs.count==2&&app.current.imageOrder.count==360);
    arrow(app,YES);CHECK(app.current==other&&app.tabs.count==2);
    arrow(app,NO);CHECK([app.current.url.path isEqual:asset(10).path]&&app.tabs.count==2);
    [app toggleBrowser:nil];CHECK(galleryWait(app,360,6));
    CHECK([b.selectedFiles.firstObject.path isEqual:asset(10).path]);[app hideBrowser];
    [app openURLs:@[asset(359)]];arrow(app,YES);CHECK(waitUntil(^BOOL{return app.current.imageOrder!=nil;},4));
    CHECK(!app.nextButton.enabled&&app.prevButton.enabled&&app.current.imageIndex==359);
    for(MVPage *d in [app.tabs copy])[app closePage:d];
    [app openURLs:@[asset(1)]];arrow(app,YES);[app showBrowserAt:MVDemoFolder()];CHECK(galleryWait(app,12,8));
    CHECK([app.current.url.path isEqual:asset(1).path]);[app hideBrowser];[app closePage:app.current];
    puts("PASS arrow navigation, gallery order and filter, Finder natural sort, tab reuse, bounds, selection and cancelled lookups");fflush(stdout);
    return 0;
}
// Simulate the NSEvent fields delivered to the real AppKit canvas. No event
// is posted to the session. Use five pages to detect multiple flips per swipe.
static int gestureChecks(MVApp *app,NSString *out){
    NSURL *file=[NSURL fileURLWithPath:[out stringByAppendingPathComponent:@"Five pages.pdf"]];
    CGRect rect=CGRectMake(0,0,640,480);
    CGContextRef pdf=CGPDFContextCreateWithURL((__bridge CFURLRef)file,&rect,NULL);
    CHECK(pdf);
    for(int n=1;n<=5;n++){
        CGPDFContextBeginPage(pdf,NULL);CGContextSetRGBFillColor(pdf,.08,.15+n*.08,.4,1);
        CGContextFillRect(pdf,rect);CGContextSetRGBFillColor(pdf,.92,.77,.48,1);
        for(int i=0;i<n;i++)CGContextFillEllipseInRect(pdf,CGRectMake(28+119*i,188,104,104));
        CGPDFContextEndPage(pdf);
    }
    CGPDFContextClose(pdf);CGContextRelease(pdf);
    [app openURLs:@[file]];MVPage *d=app.current;
    CHECK(ready(d)&&d.pdf&&d.pages==5&&d.page==1&&[app.canvas allowsPageSwipe]);
    MVGesture *g=[MVGesture new];g.hasPreciseScrollingDeltas=YES;g.directionInvertedFromDevice=YES;g.timestamp=1;
    g.locationInWindow=[app.canvas convertPoint:NSMakePoint(NSMidX(app.canvas.bounds),NSMidY(app.canvas.bounds)) toView:nil];
    auto move=^(NSEventPhase phase,CGFloat dx,CGFloat dy){
        g.phase=phase;g.scrollingDeltaX=dx;g.scrollingDeltaY=dy;g.timestamp+=.015;[app.canvas scrollWheel:(NSEvent*)g];
    };
    auto swipe=^(CGFloat x,CGFloat y){
        g.timestamp+=.4;move(NSEventPhaseBegan,x*.2,y*.2);move(NSEventPhaseChanged,x*.8,y*.8);move(NSEventPhaseEnded,0,0);
    };
    swipe(-36,0);swipe(0,160);swipe(-94,108);swipe(-90,65);swipe(140,1);
    move(NSEventPhaseBegan,-100,1);move(NSEventPhaseCancelled,0,0);
    CHECK(!d.awaitingPage&&d.page==1);
    swipe(-100,2);CHECK(ready(d)&&d.page==2);
    g.momentumPhase=NSEventPhaseBegan;move(NSEventPhaseNone,-180,0);g.momentumPhase=NSEventPhaseChanged;
    for(int i=0;i<16;i++)move(NSEventPhaseNone,-65,0);
    g.momentumPhase=NSEventPhaseEnded;move(NSEventPhaseNone,0,0);g.momentumPhase=NSEventPhaseNone;
    CHECK(!d.awaitingPage&&d.page==2);
    swipe(110,-5);CHECK(ready(d)&&d.page==1);
    g.directionInvertedFromDevice=NO;swipe(130,4);CHECK(ready(d)&&d.page==2);
    g.deltaX=1;[app.canvas swipeWithEvent:(NSEvent*)g];CHECK(!d.awaitingPage&&d.page==2);
    g.timestamp+=.5;[app.canvas swipeWithEvent:(NSEvent*)g];CHECK(ready(d)&&d.page==3);
    g.timestamp+=.5;g.deltaX=-1;[app.canvas swipeWithEvent:(NSEvent*)g];CHECK(ready(d)&&d.page==2);
    g.timestamp+=.5;move(NSEventPhaseNone,36,1);move(NSEventPhaseNone,36,2);CHECK(ready(d)&&d.page==3);
    move(NSEventPhaseNone,92,1);CHECK(!d.awaitingPage&&d.page==3);
    g.timestamp+=.5;move(NSEventPhaseNone,-80,0);CHECK(ready(d)&&d.page==2);
    double fit=d.scale;[app.canvas zoomTo:fit*3 around:NSMakePoint(NSMidX(app.canvas.bounds),NSMidY(app.canvas.bounds))];
    NSPoint before=d.center;swipe(-115,4);CHECK(!d.awaitingPage&&d.page==2&&fabs(d.center.x-before.x)>1);
    [app.canvas swipeWithEvent:(NSEvent*)g];CHECK(!d.awaitingPage&&d.page==2);
    before=d.center;arrow(app,NO,NSEventModifierFlagShift);CHECK(fabs(d.center.x-before.x)>1&&d.page==2);
    [app fit:nil];arrow(app,YES);CHECK(ready(d)&&d.page==3&&app.tabs.count==1);
    arrow(app,NO);CHECK(ready(d)&&d.page==2);
    [d choosePage:5];CHECK(ready(d)&&d.page==5);
    swipe(92,2);CHECK(!d.awaitingPage&&d.page==5);
    swipe(-120,2);CHECK(ready(d)&&d.page==4);[app closePage:d];
    puts("PASS five-page PDF, natural and reversed directions, momentum, tiny/diagonal/cancel, discrete and unphased gestures, pan while zoomed, keyboard and bounds");fflush(stdout);
    return 0;
}
