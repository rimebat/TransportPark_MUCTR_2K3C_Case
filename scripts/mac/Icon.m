#import <Cocoa/Cocoa.h>

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        if(argc!=3)return 1;
        NSImage *mark=[[NSImage alloc] initWithContentsOfFile:@(argv[1])];
        if(!mark)return 2;
        NSMutableData *archive=[NSMutableData dataWithBytes:"icns\0\0\0\0" length:8];
        const char *types[]={"icp4","ic11","icp5","ic12","ic07","ic13","ic08","ic14","ic09","ic10"};
        int index=0;
        for(int base=16;base<=512;base*=2){
            if(base==64)continue;
            for(int density=1;density<=2;density++){
                int n=base*density;
                NSBitmapImageRep *bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                     pixelsWide:n pixelsHigh:n bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                     isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
                NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
                [NSColor.whiteColor setFill];
                [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(n*.07,n*.07,n*.86,n*.86) xRadius:n*.20 yRadius:n*.20] fill];
                [mark drawInRect:NSMakeRect(n*.16,n*.14,n*.68,n*.68)];
                NSGraphicsContext.currentContext=nil;
                NSData *png=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                uint32_t length=CFSwapInt32HostToBig((uint32_t)png.length+8);
                [archive appendBytes:types[index++] length:4];
                [archive appendBytes:&length length:4];
                [archive appendData:png];
            }
        }
        uint32_t total=CFSwapInt32HostToBig((uint32_t)archive.length);
        [archive replaceBytesInRange:NSMakeRange(4,4) withBytes:&total];
        if(![archive writeToFile:@(argv[2]) atomically:YES])return 3;
        return 0;
    }
}
