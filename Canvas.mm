#import "Browser.h"
static void centered(NSString *s,NSRect area,CGFloat size,NSFontWeight weight,NSColor *color){
    NSMutableParagraphStyle *style=[NSMutableParagraphStyle new];style.alignment=NSTextAlignmentCenter;
    style.lineBreakMode=NSLineBreakByWordWrapping;
    [s drawInRect:area withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:size weight:weight],
        NSForegroundColorAttributeName:color,NSParagraphStyleAttributeName:style}];
}
static void drawPixels(NSImage *img,NSRect destination) {
    if(!img||NSIsEmptyRect(destination))return;
    auto cg=[img CGImageForProposedRect:NULL context:nil hints:nil];if(!cg)return;
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
    CGContextTranslateCTM(ctx,NSMinX(destination),NSMaxY(destination));CGContextScaleCTM(ctx,1,-1);
    CGContextDrawImage(ctx,MVDocRect(destination.size),cg);CGContextRestoreGState(ctx);
}
@implementation MVCanvas {
    CGFloat _pageDX,_pageDrift;
    NSTimeInterval _lastScrollTime,_lastFlipTime;
    BOOL _ignoreGesture,_trackingGesture,_lastFlipFromWheel;
    __weak MVPage *_gestureDocument;
}
- (instancetype)initWithFrame:(NSRect)frame{
    if((self=[super initWithFrame:frame])){
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        self.wantsLayer=YES;self.layer.drawsAsynchronously=NO;
        [self setAccessibilityElement:YES];[self setAccessibilityRole:NSAccessibilityImageRole];
        _openButton=[NSButton buttonWithTitle:@"開啟檔案…" target:nil action:@selector(open:)];
        _openButton.bezelStyle=NSBezelStyleRounded;_openButton.controlSize=NSControlSizeLarge;
        _openButton.bezelColor=MVTint();_openButton.keyEquivalent=@"o";
        _openButton.keyEquivalentModifierMask=NSEventModifierFlagCommand;[self addSubview:_openButton];
        _sampleButton=[NSButton buttonWithTitle:@"試看分層範例" target:nil action:@selector(sample:)];
        _sampleButton.bordered=NO;_sampleButton.contentTintColor=MVTint();_sampleButton.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
        [self addSubview:_sampleButton];
        _retryButton=[NSButton buttonWithTitle:@"重新載入" target:nil action:@selector(retry:)];_retryButton.hidden=YES;[self addSubview:_retryButton];
        _backdrop=MVClamp([NSUserDefaults.standardUserDefaults integerForKey:@"Paper"],0,3);
    }
    return self;
}
- (BOOL)isFlipped{return YES;}
- (BOOL)isOpaque{return YES;}
- (BOOL)acceptsFirstResponder{return YES;}
- (void)resetCursorRects{
    if(_document.ready)[self addCursorRect:self.bounds cursor:_panning?NSCursor.closedHandCursor:NSCursor.openHandCursor];
}
- (void)layout{
    [super layout];
    CGFloat x=round(NSMidX(self.bounds)),y=round(NSMidY(self.bounds));
    _openButton.frame=NSMakeRect(x-73,y+44,146,44);
    _sampleButton.frame=NSMakeRect(x-84,y+97,168,27);
    _retryButton.frame=NSMakeRect(x-63,y+80,126,34);
}
- (void)sync{
    _openButton.hidden=_sampleButton.hidden=_document!=nil;
    _openButton.target=_sampleButton.target=_retryButton.target=_owner;_retryButton.hidden=!_document.failure;
    [self setAccessibilityLabel:_document?(_document.url.lastPathComponent?:@"圖片"):@"開啟圖片、PDF 或電子書"];
    [self.window invalidateCursorRectsForView:self];
    self.needsDisplay=YES;
}
- (double)fitValue{
    if(!_document.ready)return 1;
    return MVClamp(MIN(MAX(1,NSWidth(self.bounds)-56.)/_document.size.width,
                       MAX(1,NSHeight(self.bounds)-56.)/_document.size.height),1.e-9,MVMaxZoom);
}
- (void)applyFit {
    if(!_document.ready)return;
    _document.fit=YES;_document.scale=[self fitValue];
    _document.center=NSMakePoint(_document.size.width*.5,_document.size.height*.5);
    self.needsDisplay=YES;[_owner refresh];[self schedule];
}
- (void)constrain{
    if(!_document.ready)return;
    NSPoint c=_document.center;NSSize size=_document.size;double z=_document.scale;
    CGFloat x=NSWidth(self.bounds)/(2*z),y=NSHeight(self.bounds)/(2*z),margin=24/z;
    c.x=size.width<=2*x?size.width/2:MVClamp(c.x,x-margin,size.width-x+margin);
    c.y=size.height<=2*y?size.height/2:MVClamp(c.y,y-margin,size.height-y+margin);
    _document.center=c;
}
- (NSRect)paper{
    NSSize s=_document.size;NSPoint center=_document.center;double scale=_document.scale;
    return NSMakeRect(NSMidX(self.bounds)-center.x*scale,NSMidY(self.bounds)-center.y*scale,s.width*scale,s.height*scale);
}
- (void)zoomTo:(double)newScale around:(NSPoint)p{
    if(!_document.ready||!isfinite(newScale))return;
    double old=_document.scale,newValue=MVClamp(newScale,MIN(.0001,[self fitValue]/24),MVMaxZoom);
    if(fabs(newValue-old)<1.e-13){_document.fit=NO;return;}
    NSPoint c=_document.center;
    c.x+=(p.x-NSMidX(self.bounds))*(1/old-1/newValue);c.y+=(p.y-NSMidY(self.bounds))*(1/old-1/newValue);
    _document.scale=newValue;_document.fit=NO;_document.center=c;
    [self constrain];self.needsDisplay=YES;[_owner refresh];[self schedule];
}
- (void)panBy:(NSPoint)delta{
    if(!_document.ready)return;
    NSPoint c=_document.center;
    c.x-=delta.x/_document.scale;c.y-=delta.y/_document.scale;
    _document.center=c;[self constrain];self.needsDisplay=YES;[self schedule];
}
- (void)schedule{
    [_timer invalidate];_timer=nil;
    if(!_document.ready)return;
    _timer=[NSTimer timerWithTimeInterval:.105 target:self selector:@selector(fire:) userInfo:nil repeats:NO];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}
- (void)fire:(NSTimer*)timer{_timer=nil;[self refine];}
- (void)refine{
    if(!_document.ready||_document.awaitingPage||_document.outputHandler)return;
    NSRect paper=[self paper],visible=NSIntersectionRect(self.bounds,paper);if(NSIsEmptyRect(visible))return;
    double z=_document.scale;
    NSRect clip=NSMakeRect((NSMinX(visible)-NSMinX(paper))/z,(NSMinY(visible)-NSMinY(paper))/z,NSWidth(visible)/z,NSHeight(visible)/z);
    if(!_document.overview&&!_document.detail&&!_document.busy&&_document.fit){[_document requestOverview];return;}
    [_document requestDetail:clip density:z*MAX(1,self.window.backingScaleFactor)];
}
- (void)magnifyWithEvent:(NSEvent*)event{
    if(event.phase==NSEventPhaseCancelled)return;
    _trackingGesture=NO;
    [self zoomTo:_document.scale*MAX(.1,1+event.magnification) around:[self convertPoint:event.locationInWindow fromView:nil]];
}
- (void)smartMagnifyWithEvent:(NSEvent*)event {
    if(_document.scale>[self fitValue]*1.02)[self applyFit];
    else [self zoomTo:MAX(1,[self fitValue]*2.5) around:[self convertPoint:event.locationInWindow fromView:nil]];
}
- (BOOL)allowsPageSwipe{
    return _document.ready&&_document.paged&&_document.pages>1&&_document.scale<=[self fitValue]*1.02;
}
- (void)resetPageGesture{
    _pageDX=_pageDrift=0;_trackingGesture=NO;_ignoreGesture=NO;_lastScrollTime=_lastFlipTime=0;
    _gestureDocument=_document;
}
- (void)flipPage:(NSInteger)step time:(NSTimeInterval)now wheel:(BOOL)fromWheel{
    // Some gesture devices deliver both a scroll sequence and a discrete swipe.
    if(_lastFlipTime>0&&fromWheel!=_lastFlipFromWheel&&fabs(now-_lastFlipTime)<.28)return;
    if(_document.awaitingPage||_document.outputHandler)return;
    _lastFlipTime=now;_lastFlipFromWheel=fromWheel;
    if(step>0)[_owner pageNext:nil];else [_owner pageBack:nil];
}
- (void)swipeWithEvent:(NSEvent*)event{
    if(![self allowsPageSwipe]||fabs(event.deltaX)<=fabs(event.deltaY)||
       (event.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagOption|NSEventModifierFlagControl)))return;
    if(_gestureDocument!=_document)[self resetPageGesture];
    _ignoreGesture=YES;
    // NSEventTypeSwipe reports +1 for a physical left swipe.
    [self flipPage:event.deltaX>0?1:-1 time:event.timestamp wheel:NO];
}
- (void)trackPageScroll:(NSEvent*)event{
    if(_gestureDocument!=_document)[self resetPageGesture];
    if(event.momentumPhase!=NSEventPhaseNone)return;
    NSEventPhase phase=event.phase;
    NSTimeInterval now=event.timestamp;
    if(phase&NSEventPhaseCancelled){_trackingGesture=NO;_ignoreGesture=YES;return;}
    BOOL implicit=phase==NSEventPhaseNone;
    if((phase&(NSEventPhaseBegan|NSEventPhaseMayBegin))||
       (implicit&&(!_trackingGesture||now-_lastScrollTime>.22))){
        _pageDX=_pageDrift=0;_ignoreGesture=NO;_trackingGesture=YES;
    }else if(!_trackingGesture){
        // A gesture begun while zoomed in or in a different document stays a pan.
        return;
    }
    _lastScrollTime=now;
    if(phase&NSEventPhaseEnded)_trackingGesture=NO;
    if(_ignoreGesture)return;
    // Convert user-configured scroll deltas back to the finger direction.
    _pageDX+=event.isDirectionInvertedFromDevice?-event.scrollingDeltaX:event.scrollingDeltaX;
    _pageDrift+=fabs(event.scrollingDeltaY);
    if(_pageDrift>=18&&_pageDrift>fabs(_pageDX)*.8){_ignoreGesture=YES;return;}
    if(!(phase&NSEventPhaseEnded)&&!implicit)return;
    if(fabs(_pageDX)<58||fabs(_pageDX)<_pageDrift*1.65)return;
    _ignoreGesture=YES;
    [self flipPage:_pageDX>0?1:-1 time:now wheel:YES];
}
- (void)scrollWheel:(NSEvent*)event{
    if(!_document.ready)return;
    if((event.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagOption))||!event.hasPreciseScrollingDeltas){
        _trackingGesture=NO;
        double n=event.scrollingDeltaY*(event.hasPreciseScrollingDeltas?.008:.12);
        [self zoomTo:_document.scale*exp(MVClamp(n,-1.5,1.5)) around:[self convertPoint:event.locationInWindow fromView:nil]];
    }else if([self allowsPageSwipe]&&!(event.modifierFlags&(NSEventModifierFlagControl|NSEventModifierFlagShift))){
        [self trackPageScroll:event];
    }else{
        _trackingGesture=NO;[self panBy:NSMakePoint(event.scrollingDeltaX,event.scrollingDeltaY)];
    }
}
- (void)mouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];if(!_document.ready)return;
    if(event.clickCount>=2){[self smartMagnifyWithEvent:event];return;}
    _panning=YES;_dragPoint=[self convertPoint:event.locationInWindow fromView:nil];_dragCenter=_document.center;
    [NSCursor.closedHandCursor set];
}
- (void)mouseDragged:(NSEvent*)event{
    if(!_panning)return;
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];_document.center=_dragCenter;
    [self panBy:NSMakePoint(p.x-_dragPoint.x,p.y-_dragPoint.y)];
}
- (void)mouseUp:(NSEvent*)event{_panning=NO;if(_document.ready)[NSCursor.openHandCursor set];}
- (void)keyDown:(NSEvent*)event{
    if(event.modifierFlags&(NSEventModifierFlagCommand|NSEventModifierFlagControl)){[super keyDown:event];return;}
    switch(event.keyCode){
        case 123:case 124:{
            BOOL next=event.keyCode==124;
            if(event.modifierFlags&NSEventModifierFlagShift)[self panBy:NSMakePoint(next?-68:68,0)];
            else if(_document.paged){
                if(next)[_owner pageNext:nil];else [_owner pageBack:nil];
            }else if(next)[_owner nextImage:nil];else [_owner previousImage:nil];
            return;
        }
        case 125:[self panBy:NSMakePoint(0,-68)];return;
        case 126:[self panBy:NSMakePoint(0,68)];return;
        case 116:[_owner pageBack:nil];return;
        case 121:case 49:[_owner pageNext:nil];return;
        case 53:[_owner cancel:nil];return;
    }
    NSString *s=event.charactersIgnoringModifiers;
    if([s isEqual:@"+"]||[s isEqual:@"="])[_owner larger:nil];
    else if([s isEqual:@"-"])[_owner smaller:nil];
    else if([s isEqual:@"0"])[self applyFit];
    else if([s isEqual:@"1"])[_owner actual:nil];
    else [super keyDown:event];
}
- (NSArray*)urls:(id<NSDraggingInfo>)sender{
    return MVDropURLs(sender);
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender{
    _dropping=[self urls:sender].count>0;self.needsDisplay=YES;
    return _dropping?NSDragOperationCopy:NSDragOperationNone;
}
- (void)draggingExited:(id<NSDraggingInfo>)sender{_dropping=NO;self.needsDisplay=YES;}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender{
    _dropping=NO;self.needsDisplay=YES;NSArray *urls=[self urls:sender];
    if(urls.count)[_owner openURLs:urls];return urls.count>0;
}
- (void)drawRect:(NSRect)dirty{
    NSRect b=self.bounds;BOOL dark=MVIsDark(self);
    [(dark?MVRGB(0x202124):MVRGB(0xe8e9eb)) setFill];NSRectFill(b);
    CGFloat y=round(NSMidY(b)),x=round(NSMidX(b));
    MVPage *d=_document;
    if(!d){
        [(dark?MVRGB(0x222426):MVRGB(0xf7f8f9)) setFill];NSRectFill(b);
        NSImage *icon=NSApp.applicationIconImage;
        [icon drawInRect:NSMakeRect(x-57,y-151,114,114) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        centered(@"將圖片、PDF、電子書或資料夾拖到這裡",NSMakeRect(10,y-29,NSWidth(b)-20,36),23,NSFontWeightSemibold,NSColor.labelColor);
        centered(@"支援分頁檢視大型 SVG、PSD 和常用圖片格式",NSMakeRect(8,y+9,NSWidth(b)-16,28),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    }else if(d.failure||(!d.overview&&!d.detail)){
        NSImage *icon=MVSymbol(d.failure?@"exclamationmark.triangle":@"doc.richtext",34);
        [icon drawInRect:NSMakeRect(x-23,y-94,46,46) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:.6 respectFlipped:YES hints:nil];
        centered(d.failure?@"無法開啟檔案":(d.status.length?d.status:@"正在繪製…"),
            NSMakeRect(8,y-30,NSWidth(b)-16,35),17,NSFontWeightSemibold,NSColor.labelColor);
        CGFloat box=MIN(NSWidth(b)-54,470.);
        centered(d.failure?:d.url.lastPathComponent,NSMakeRect(x-box/2,y+6,box,69),13,NSFontWeightRegular,NSColor.secondaryLabelColor);
    }else{
        NSRect paper=[self paper],visible=NSIntersectionRect(b,paper);
        if(!NSIsEmptyRect(visible)){
            [NSGraphicsContext saveGraphicsState];
            [[NSGraphicsContext currentContext] setImageInterpolation:NSImageInterpolationHigh];
            if(NSWidth(paper)<NSWidth(b)*3&&NSHeight(paper)<NSHeight(b)*3){
                NSShadow *shadow=[NSShadow new];shadow.shadowColor=[NSColor colorWithWhite:0 alpha:.2];
                shadow.shadowBlurRadius=10;shadow.shadowOffset=NSMakeSize(0,-2);[shadow set];
                [NSColor.whiteColor setFill];NSRectFill(paper);
            }
            [NSGraphicsContext restoreGraphicsState];
            [NSGraphicsContext saveGraphicsState];NSRectClip(visible);
            [(_backdrop==2?MVRGB(0x25262a):(_backdrop==3?MVRGB(0x808080):NSColor.whiteColor)) setFill];NSRectFill(visible);
            if(_backdrop==1){
                [MVRGB(0xdfe1e3) setFill];CGFloat cell=12;
                NSBezierPath *checker=[NSBezierPath bezierPath];
                for(int j=0;j<ceil(NSHeight(b)/cell);j++)for(int i=j%2;i<ceil(NSWidth(b)/cell);i+=2)
                    [checker appendBezierPathWithRect:NSMakeRect(i*cell,j*cell,cell,cell)];
                [checker fill];
            }
            NSRect detail=NSZeroRect;
            if(d.detail)detail=NSMakeRect(NSMinX(paper)+d.detailRect.origin.x*d.scale,NSMinY(paper)+d.detailRect.origin.y*d.scale,
                                        NSWidth(d.detailRect)*d.scale,NSHeight(d.detailRect)*d.scale);
            if(d.overview){
                [NSGraphicsContext saveGraphicsState];
                if(d.detail&&NSIntersectsRect(detail,visible)){
                    NSBezierPath *outside=[NSBezierPath bezierPathWithRect:b];outside.windingRule=NSWindingRuleEvenOdd;
                    [outside appendBezierPathWithRect:NSIntersectionRect(b,detail)];[outside addClip];
                }
                drawPixels(d.overview,paper);[NSGraphicsContext restoreGraphicsState];
            }
            if(d.detail)drawPixels(d.detail,detail);
            [NSGraphicsContext restoreGraphicsState];
        }
    }
    if(_dropping){
        [[MVTint() colorWithAlphaComponent:.11] setFill];NSRectFillUsingOperation(b,NSCompositingOperationSourceOver);
        NSBezierPath *ring=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(b,6,6) xRadius:12 yRadius:12];
        [MVTint() setStroke];ring.lineWidth=3;[ring stroke];
    }
}
@end
