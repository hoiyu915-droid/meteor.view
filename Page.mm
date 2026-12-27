#import "Viewer.h"

static NSImage *MVFrame(NSDictionary *msg,NSData *data){
    NSInteger w=[msg[@"w"] integerValue],h=[msg[@"h"] integerValue];
    if(w<1||h<1||w>16384||h>16384||w*h*4!=(NSInteger)data.length)return nil;
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto source=CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    CGImageRef cg=CGImageCreate(w,h,8,32,w*4,cs,(CGBitmapInfo)kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big,
                                source,NULL,true,kCGRenderingIntentDefault);
    NSImage *image=cg?[[NSImage alloc] initWithCGImage:cg size:NSMakeSize(w,h)]:nil;
    if(cg)CGImageRelease(cg);CGDataProviderRelease(source);CGColorSpaceRelease(cs);
    image.cacheMode=NSImageCacheNever;return image;
}
static NSSize MVSizeForRect(NSRect r,double scale,double maximum,double area){
    scale=MIN(scale,MIN(maximum/MAX(r.size.width,r.size.height),sqrt(area/(r.size.width*r.size.height))));
    return NSMakeSize(MAX(1,round(r.size.width*scale)),MAX(1,round(r.size.height*scale)));
}
@interface MVPage ()
@property(nonatomic) dispatch_queue_t writes;
@property(nonatomic) NSMutableArray<NSDictionary*> *recentViews;
@end
@implementation MVPage
- (BOOL)pdf{return [_url.pathExtension.lowercaseString isEqual:@"pdf"]||[_info[@"format"] isEqual:@"PDF"];}
- (BOOL)book{return MVBookURL(_url);}
- (BOOL)paged{return self.pdf||self.book;}
- (NSArray<NSDictionary*>*)chapters{return _info[@"book"][@"chapters"]?:@[];}
- (BOOL)hasSidebar{return _layers.count>0||self.chapters.count>0;}
- (NSInteger)chapterIndex{
    NSInteger index=0;
    for(NSDictionary *row in self.chapters){
        if([row[@"page"] integerValue]>_page)break;
        index++;
    }
    return MAX(0,index-1);
}
- (instancetype)initWithURL:(NSURL*)url owner:(MVApp*)owner {
    if((self=[super init])){
        _bookPoint=owner.testing?28:[NSUserDefaults.standardUserDefaults integerForKey:@"ReadingPoint"];
        if(_bookPoint<16||_bookPoint>48)_bookPoint=28;
        _url=url;_owner=owner;_fit=YES;_scale=1;_solo=-1;_page=_pages=1;
        _recentViews=[NSMutableArray array];_hidden=[NSMutableIndexSet indexSet];_collapsed=[NSMutableIndexSet indexSet];
        _layers=@[];_status=@"等待開啟";_purpose=@"";
        _writes=dispatch_queue_create("local.meteor.MeteorView.worker-channel",DISPATCH_QUEUE_SERIAL);
    }
    return self;
}
- (void)start {
    if(_process||_closed)return;
    _started=YES;_loading=YES;_busy=YES;_firstLoad=YES;_ready=NO;
    _failure=nil;_progress=0;_status=@"正在讀取檔案…";
    NSTask *task=[NSTask new];task.executableURL=NSBundle.mainBundle.executableURL;
    task.arguments=self.book?@[@"--worker",_url.path,@(_bookPoint).stringValue]:@[@"--worker",_url.path];
    NSPipe *inPipe=NSPipe.pipe,*outPipe=NSPipe.pipe;
    task.standardInput=inPipe;task.standardOutput=outPipe;
    task.standardError=NSFileHandle.fileHandleWithNullDevice;
    _process=task;_input=inPipe.fileHandleForWriting;
    NSError *err=nil;
    if(![task launchAndReturnError:&err]){
        _process=nil;[self failed:err.localizedDescription?:@"無法啟動繪圖引擎。"];return;
    }
    __weak MVPage *weak=self;
    NSFileHandle *out=outPipe.fileHandleForReading;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
            FILE *stream=fdopen(dup(out.fileDescriptor),"rb");
            char *line=NULL;size_t capacity=0;
            while(stream){
                @autoreleasepool{
                    ssize_t n=getline(&line,&capacity,stream);
                    if(n<=0||n>8*1024*1024)break;
                    NSData *json=[NSData dataWithBytes:line length:(NSUInteger)n];
                    NSDictionary *message=[NSJSONSerialization JSONObjectWithData:json options:0 error:nil];
                    if(![message isKindOfClass:NSDictionary.class])break;
                    NSUInteger size=[message[@"bytes"] unsignedIntegerValue];
                    if(size>192000000)break;
                    NSMutableData *data=size?[NSMutableData dataWithLength:size]:nil;
                    if(size&&fread(data.mutableBytes,1,size,stream)!=size)break;
                    dispatch_async(dispatch_get_main_queue(),^{
                        MVPage *page=weak;
                        if(!page||page.closed||page.process!=task)return;
                        [page receive:message data:data];
                    });
                }
            }
            if(stream)fclose(stream);free(line);
            dispatch_async(dispatch_get_main_queue(),^{
                MVPage *page=weak;
                if(page&&!page.closed&&page.process==task&&!page.failure)
                    [page failed:@"繪圖程序已停止。可以重新載入這份檔案，其他分頁不受影響。"];
            });
        }
    });
}
- (void)stop {
    [_recentViews removeAllObjects];NSTask *task=_process;_process=nil;
    if(task.running){@try{[task terminate];}@catch(NSException *e){}}
    NSFileHandle *input=_input;_input=nil;
    if(input)dispatch_async(_writes,^{[input closeAndReturnError:nil];});
    _busy=NO;_loading=NO;_ready=NO;_started=NO;_firstLoad=NO;_awaitingPage=NO;_needOverview=NO;
    _ticket++;_outputHandler=nil;
}
- (void)reload {
    [self stop];_overview=nil;_detail=nil;_detailScale=0;_overviewScale=0;
    _failure=nil;_fit=YES;_layers=@[];_info=nil;_size=NSZeroSize;_page=_pages=1;
    _status=@"重新載入…";[_collapsed removeAllIndexes];[_hidden removeAllIndexes];_solo=-1;
    [_owner advanceLoads];[_owner pageChanged:self structure:YES];
}
- (void)failed:(NSString*)why{
    void (^output)(NSImage*,NSString*)=_outputHandler;
    [self stop];_failure=why;_status=@"無法開啟";
    if(output)output(nil,why);[_owner pageChanged:self structure:YES];[_owner advanceLoads];
}
- (void)send:(NSDictionary*)payload{
    NSFileHandle *input=_input;if(!input)return;
    NSMutableData *data=[[NSJSONSerialization dataWithJSONObject:payload options:0 error:nil] mutableCopy];
    [data appendBytes:"\n" length:1];
    dispatch_async(_writes,^{@try{[input writeData:data error:nil];}@catch(NSException*e){}});
}
- (void)setOriginalLayers{
    [_hidden removeAllIndexes];_solo=-1;_savedHidden=nil;
    for(NSDictionary *row in _layers)if(![row[@"visible"] boolValue])[_hidden addIndex:[row[@"index"] unsignedIntegerValue]];
}
- (NSDictionary*)row:(NSInteger)i{
    if(i<0)return nil;
    if(i<(NSInteger)_layers.count&&[_layers[i][@"index"] integerValue]==i)return _layers[i];
    if(i>0&&i<=(NSInteger)_layers.count&&[_layers[i-1][@"index"] integerValue]==i)return _layers[i-1];
    return nil;
}
- (BOOL)visible:(NSInteger)i{
    while(i>=0){
        if([_hidden containsIndex:i])return NO;
        NSDictionary *row=[self row:i];if(!row)break;
        i=[row[@"parent"] integerValue];
    }
    return YES;
}
- (void)toggle:(NSInteger)index solo:(BOOL)solo{
    if(_outputHandler||![self row:index])return;
    if(solo&&_solo==index&&_savedHidden){
        _hidden=[_savedHidden mutableCopy];_savedHidden=nil;_solo=-1;
    }else if(solo){
        if(!_savedHidden)_savedHidden=[_hidden mutableCopy];_solo=index;
        [_hidden removeAllIndexes];
        for(NSDictionary *r in _layers){
            NSInteger i=[r[@"index"] integerValue],p=i;
            while(p>=0&&p!=index)p=[([self row:p])[@"parent"] integerValue];
            if(p!=index||[_savedHidden containsIndex:i])[_hidden addIndex:i];
        }
        NSInteger p=index;
        while(p>=0){[_hidden removeIndex:p];p=[([self row:p])[@"parent"] integerValue];}
    }else{
        _solo=-1;_savedHidden=nil;
        if([self visible:index])[_hidden addIndex:index];
        else {
            NSInteger p=index;
            while(p>=0){[_hidden removeIndex:p];p=[([self row:p])[@"parent"] integerValue];}
        }
    }
    [self refreshLayers];
}
- (void)refreshLayers{
    if(!_ready||_outputHandler)return;
    _overview=nil;_detail=nil;_overviewScale=_detailScale=0;_needOverview=YES;
    for(NSDictionary *cached in [_recentViews copy]){
        if(![cached[@"mask"] isEqual:_hidden]||[cached[@"page"] integerValue]!=_page)continue;
        if(_busy)[self send:@{@"id":@(++_ticket),@"op":@"cancel"}];
        _overview=cached[@"image"];_overviewScale=_overview.size.width/_size.width;
        _needOverview=NO;_draft=NO;_busy=NO;_firstLoad=NO;_status=@"";
        [_recentViews removeObjectIdenticalTo:cached];[_recentViews insertObject:cached atIndex:0];
        [_owner pageChanged:self structure:YES];if(!_fit&&_owner.current==self)[_owner.canvas schedule];
        return;
    }
    _status=@"更新圖層…";[_owner pageChanged:self structure:YES];
    if(_owner.current==self&&_scale*_size.width>3000&&!_fit)[_owner.canvas refine];
    else [self requestOverview];
}
- (void)choosePage:(NSInteger)page{
    if(!_ready||_outputHandler||_awaitingPage||page<1||page>_pages||page==_page)return;
    _busy=YES;_awaitingPage=YES;_status=@"正在翻頁…";
    [self send:@{@"op":@"page",@"id":@(++_ticket),@"page":@(page)}];
}
- (void)chooseBookPoint:(NSInteger)point{
    if(!_ready||_awaitingPage||_outputHandler||![_info[@"book"][@"reflow"] boolValue])return;
    point=MAX(16,MIN(48,point));if(point==_bookPoint)return;
    _busy=YES;_awaitingPage=YES;_status=@"正在重新排版…";
    [self send:@{@"op":@"reflow",@"id":@(++_ticket),@"font":@(point),@"page":@(_page)}];
    [_owner pageChanged:self structure:NO];
}
- (NSArray*)hiddenIDs{
    NSMutableArray *ids=[NSMutableArray array];[_hidden enumerateIndexesUsingBlock:^(NSUInteger idx,BOOL *stop){[ids addObject:@(idx)];}];return ids;
}
- (void)render:(NSString*)purpose rect:(NSRect)r dimensions:(NSSize)s draft:(BOOL)draft{
    if(!_ready||_awaitingPage||NSIsEmptyRect(r)||s.width<1||s.height<1)return;
    _busy=YES;_progress=0;_purpose=purpose;_requestRect=r;_requestScale=s.width/r.size.width;
    _status=[purpose isEqual:@"output"]?@"正在準備輸出…":([purpose isEqual:@"overview"]?@"正在繪製全圖…":@"正在繪製細節…");
    [self send:@{@"id":@(++_ticket),@"x":@(NSMinX(r)),@"y":@(NSMinY(r)),@"width":@(NSWidth(r)),@"height":@(NSHeight(r)),
        @"w":@(round(s.width)),@"h":@(round(s.height)),@"page":@(_page),@"hidden":[self hiddenIDs],@"draft":@(draft),@"background":@(_owner.current!=self)}];
    [_owner pageChanged:self structure:NO];
}
- (void)requestOverview{
    if(!_ready||_outputHandler||_awaitingPage)return;
    NSRect rect=MVDocRect(_size);
    double maxSize=_owner.current==self?MIN(3200.,MAX(1800.,MAX(NSWidth(_owner.canvas.bounds),NSHeight(_owner.canvas.bounds))*_owner.window.backingScaleFactor)):1600;
    double density=maxSize/MAX(_size.width,_size.height);
    if(![_info[@"book"][@"reflow"] boolValue]&&![@[@"PDF",@"SVG"] containsObject:_info[@"format"]])density=MIN(1.,density);
    NSSize s=MVSizeForRect(rect,density,maxSize,6800000.);
    _needOverview=NO;[self render:@"overview" rect:rect dimensions:s draft:_overview==nil];
}
- (void)requestDetail:(NSRect)rect density:(double)scale {
    if(!_ready||_outputHandler||_awaitingPage||NSIsEmptyRect(rect))return;
    if(![_info[@"book"][@"reflow"] boolValue]&&![@[@"PDF",@"SVG"] containsObject:_info[@"format"]])scale=MIN(1.,scale);
    if(_overview&&!_draft&&_overviewScale>=scale*.965){_detail=nil;_detailScale=0;return;}
    if(_detail&&NSContainsRect(_detailRect,rect)&&_detailScale>=scale*.96)return;
    NSRect larger=NSIntersectionRect(MVDocRect(_size),NSInsetRect(rect,-NSWidth(rect)*.15,-NSHeight(rect)*.15));
    NSSize dimensions=MVSizeForRect(larger,scale,4480.,10500000.);
    if(_busy&&NSContainsRect(NSInsetRect(_requestRect,-1e-7,-1e-7),rect)&&_requestScale>=scale*.965)return;
    if(NSEqualRects(larger,MVDocRect(_size))&&_busy&&[_purpose isEqual:@"overview"])return;
    if(_busy&&[_purpose isEqual:@"overview"])_needOverview=YES;
    [self render:@"detail" rect:larger dimensions:dimensions draft:NO];
}
- (void)outputAtSize:(NSSize)s handler:(void (^)(NSImage *,NSString *))handler {
    if(!_ready||_awaitingPage||_outputHandler){handler(nil,@"請等目前操作完成後再試。");return;}
    _outputHandler=[handler copy];if(!_overview||_draft)_needOverview=YES;
    [self render:@"output" rect:MVDocRect(_size) dimensions:s draft:NO];
}
- (void)cancelOutput{
    if(!_outputHandler)return;
    _ticket++;[self send:@{@"id":@(_ticket),@"op":@"cancel"}];
    _outputHandler=nil;_busy=NO;_status=@"已取消輸出";
    if(_needOverview)[self requestOverview];else [_owner pageChanged:self structure:NO];
}
- (void)receive:(NSDictionary*)msg data:(NSData*)data{
    NSString *event=msg[@"event"];
    if(msg[@"id"]&&[msg[@"id"] integerValue]!=_ticket)return;
    if([event isEqual:@"error"]){[self failed:msg[@"error"]];return;}
    if([event isEqual:@"loading"]||[event isEqual:@"drawing"]){
        _progress=[msg[@"fraction"] doubleValue];[_owner pageChanged:self structure:NO];return;
    }
    if([event isEqual:@"ready"]||[event isEqual:@"page"]){
        if([event isEqual:@"ready"]){
            _info=msg;_layers=msg[@"layers"];_pages=MAX(1,[msg[@"pages"] integerValue]);_page=1;[self setOriginalLayers];
        }else {
            _page=[msg[@"page"] integerValue];
            if(msg[@"book"]){
                NSMutableDictionary *metadata=[_info mutableCopy];
                metadata[@"book"]=msg[@"book"];metadata[@"pages"]=msg[@"pages"];_info=metadata;
                _pages=MAX(1,[msg[@"pages"] integerValue]);_bookPoint=[msg[@"book"][@"fontSize"] integerValue];
                if(!_owner.testing)[NSUserDefaults.standardUserDefaults setInteger:_bookPoint forKey:@"ReadingPoint"];
                [_recentViews removeAllObjects];
            }
        }
        _awaitingPage=NO;_loading=NO;_ready=YES;_fit=YES;_overview=nil;_detail=nil;
        _overviewScale=_detailScale=0;_draft=NO;
        _size=NSMakeSize([msg[@"w"] doubleValue],[msg[@"h"] doubleValue]);_center=NSMakePoint(_size.width/2,_size.height/2);
        _scale=1;[_owner pageChanged:self structure:YES];[self requestOverview];return;
    }
    if([event isEqual:@"renderError"]){
        _status=msg[@"error"];_busy=NO;_awaitingPage=NO;_firstLoad=NO;
        if(_outputHandler){void (^cb)(NSImage*,NSString*)=_outputHandler;_outputHandler=nil;cb(nil,_status);}
        else if(!_overview&&!_detail){[self failed:_status];return;}
        [_owner pageChanged:self structure:NO];[_owner advanceLoads];return;
    }
    if(![event isEqual:@"draft"]&&![event isEqual:@"frame"])return;
    NSImage *image=MVFrame(msg,data);if(!image){[self failed:@"無法顯示這個畫面。"];return;}
    BOOL draft=[event isEqual:@"draft"];_progress=[msg[@"fraction"] doubleValue];
    if([_purpose isEqual:@"overview"]){
        _overview=image;_overviewScale=image.size.width/_size.width;_draft=draft;
        if(draft)_status=@"快速預覽，正在補上細節…";
        else if(_layers.count>1){
            [_recentViews insertObject:@{@"mask":[_hidden copy],@"page":@(_page),@"image":image} atIndex:0];
            while(_recentViews.count>3)[_recentViews removeLastObject];
        }
    }else if([_purpose isEqual:@"detail"]){
        _detail=image;_detailRect=_requestRect;_detailScale=_requestScale;
        if(NSEqualRects(_detailRect,MVDocRect(_size))&&_detailScale>_overviewScale){
            _overview=_detail;_overviewScale=_detailScale;_detail=nil;_draft=NO;_needOverview=NO;
        }
    }
    if(!draft){
        _busy=NO;_firstLoad=NO;_status=@"";
        if([_purpose isEqual:@"output"]&&_outputHandler){
            void (^cb)(NSImage*,NSString*)=_outputHandler;_outputHandler=nil;cb(image,nil);
        }
    }
    [_owner pageChanged:self structure:NO];
    if(!draft){
        [_owner advanceLoads];
        if(_needOverview&&!_outputHandler)[self requestOverview];
        else if(_owner.current==self&&[_purpose isEqual:@"overview"]&&!_fit)[_owner.canvas schedule];
    }
}
@end
