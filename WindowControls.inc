// During a window-sharing session AppKit puts the sharing indicator over
// the standard traffic lights. Leave that system UI alone and offer the
// same window commands in the first available toolbar slot.
@interface MVWindowButton : NSButton
@property(nonatomic) BOOL showGlyph;
@end
@implementation MVWindowButton
- (BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
- (void)drawRect:(NSRect)dirty{
    const unsigned colors[]={0xff5f57,0xfebc2e,0x28c840};
    CGFloat x=NSMidX(self.bounds),y=NSMidY(self.bounds);
    NSBezierPath *circle=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-6.5,y-6.5,13,13)];
    NSColor *base=MVRGB(colors[self.tag]);
    if(self.highlighted)base=[base blendedColorWithFraction:.24 ofColor:NSColor.blackColor];
    if(!self.enabled)base=NSColor.disabledControlTextColor;
    [base setFill];[circle fill];circle.lineWidth=.5;
    [[NSColor.blackColor colorWithAlphaComponent:.18] setStroke];[circle stroke];
    if(!self.enabled||!(_showGlyph||self.highlighted||NSWorkspace.sharedWorkspace.accessibilityDisplayShouldDifferentiateWithoutColor))return;
    NSBezierPath *mark=[NSBezierPath bezierPath];mark.lineWidth=1.25;
    [[NSColor.blackColor colorWithAlphaComponent:.64] set];
    if(self.tag==0){
        [mark moveToPoint:NSMakePoint(x-2.8,y+2.8)];[mark lineToPoint:NSMakePoint(x+2.8,y-2.8)];
        [mark moveToPoint:NSMakePoint(x-2.8,y-2.8)];[mark lineToPoint:NSMakePoint(x+2.8,y+2.8)];
    }else{
        [mark moveToPoint:NSMakePoint(x-3.7,y)];[mark lineToPoint:NSMakePoint(x+3.7,y)];
        if(self.tag==2){[mark moveToPoint:NSMakePoint(x,y+3.7)];[mark lineToPoint:NSMakePoint(x,y-3.7)];}
    }
    [mark stroke];
}
@end

@interface MVWindowActions : NSView
@property(nonatomic) NSTrackingArea *hover;
@end
@implementation MVWindowActions
- (instancetype)initWithFrame:(NSRect)r{
    if((self=[super initWithFrame:r])){
        NSArray *names=@[@"關閉視窗",@"最小化視窗",@"最大化或還原視窗"];
        for(NSInteger i=0;i<3;i++){
            MVWindowButton *b=[[MVWindowButton alloc] initWithFrame:NSMakeRect(22*i,4,22,24)];
            b.tag=i;b.title=@"";b.bordered=NO;b.target=self;b.action=@selector(invoke:);
            b.toolTip=i==2?@"最大化或還原視窗，按住 ⌥ 切換全螢幕":names[i];[b setAccessibilityLabel:names[i]];
            [self addSubview:b];
        }
    }
    return self;
}
- (void)invoke:(MVWindowButton*)button{
    NSWindow *w=self.window;
    switch(button.tag){
        case 0:[w performClose:button];break;
        case 1:[w performMiniaturize:button];break;
        case 2:
            if((w.styleMask&NSWindowStyleMaskFullScreen)||(NSApp.currentEvent.modifierFlags&NSEventModifierFlagOption))
                [w toggleFullScreen:button];
            else [w performZoom:button];
            break;
    }
}
- (void)updateTrackingAreas{
    [super updateTrackingAreas];
    if(_hover)[self removeTrackingArea:_hover];
    _hover=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveAlways|NSTrackingInVisibleRect owner:self userInfo:nil];
    [self addTrackingArea:_hover];
}
- (void)showGlyphs:(BOOL)value{
    for(MVWindowButton *b in self.subviews){b.showGlyph=value;b.needsDisplay=YES;}
}
- (void)mouseEntered:(NSEvent*)event{[self showGlyphs:YES];}
- (void)mouseExited:(NSEvent*)event{[self showGlyphs:NO];}
@end
