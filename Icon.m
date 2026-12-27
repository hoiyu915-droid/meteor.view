#import <Cocoa/Cocoa.h>
int main(int argc,char **argv){
 @autoreleasepool{
    if(argc!=3)return 2;
    NSImage *source=[[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]];
    if(!source)return 1;
    for(NSInteger n=16;n<=512;n*=2){
        if(n==64)continue;
        for(NSInteger k=1;k<=2;k++){
            NSInteger px=n*k;
            NSBitmapImageRep *out=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:px pixelsHigh:px bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:px*4 bitsPerPixel:32];
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:out];
            [source.representations.firstObject drawInRect:NSMakeRect(0,0,px,px)];
            [NSGraphicsContext restoreGraphicsState];
            out.size=NSMakeSize(n,n);
            NSString *name=[NSString stringWithFormat:@"%s/icon_%ldx%ld%@.png",argv[2],(long)n,(long)n,k==2?@"@2x":@""];
            if(![[out representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:name atomically:YES])return 1;
        }
    }
    return 0;
 }
}
