#import "Viewer.h"
static NSString *const MVHandlers=@"PreviousHandlers.v1";
NSArray<NSDictionary*> *MVTypes(void){
    static NSArray *types;static dispatch_once_t once;
    dispatch_once(&once,^{
        NSArray *list=@[@[@"SVG",@"svg"],@[@"PDF",@"pdf"],@[@"Photoshop PSD",@"psd"],@[@"PNG",@"png"],
            @[@"JPEG",@"jpg",@"jpeg"],@[@"HEIC",@"heic"],@[@"HEIF",@"heif"],@[@"WebP",@"webp"],
            @[@"TIFF",@"tiff",@"tif"],@[@"GIF",@"gif"],@[@"BMP",@"bmp"],@[@"AVIF",@"avif"]];
        NSMutableArray *all=[NSMutableArray array];
        for(NSArray *group in list){
            UTType *kind=[UTType typeWithFilenameExtension:group[1]];
            if(!kind||kind.dynamic)continue;
            [all addObject:@{@"label":group[0],@"type":kind,@"ext":[group subarrayWithRange:NSMakeRange(1,group.count-1)]}];
        }
        types=[all copy];
    });
    return types;
}
// Keep the bulk "set as default" action limited to images and PDF. Opening
// a book must not claim plain-text files or replace a preferred reader.
NSArray<UTType*> *MVContentTypes(){
    NSMutableArray *types=[[MVTypes() valueForKey:@"type"] mutableCopy];
    for(NSString *ext in MVBookExtensions()){
        UTType *kind=[UTType typeWithFilenameExtension:ext];
        if(kind&&![types containsObject:kind])[types addObject:kind];
    }
    return types;
}
BOOL MVSupported(NSURL *url){
    if(!url.fileURL)return NO;
    if(MVBookURL(url))return YES;
    NSString *ext=url.pathExtension.lowercaseString;
    for(NSDictionary *r in MVTypes())if([r[@"ext"] containsObject:ext])return YES;
    return NO;
}
static NSURL *handler(UTType *type){return [NSWorkspace.sharedWorkspace URLForApplicationToOpenContentType:type];}
static BOOL isOurs(NSURL *url){
    if(!url)return NO;
    return [url.URLByResolvingSymlinksInPath.path isEqual:NSBundle.mainBundle.bundleURL.URLByResolvingSymlinksInPath.path];
}
static NSDictionary *stored(){return [NSUserDefaults.standardUserDefaults dictionaryForKey:MVHandlers]?:@{};}
NSURL *MVOriginalApplication(NSURL *url){
    if(!url)return nil;
    UTType *type=[UTType typeWithFilenameExtension:url.pathExtension.lowercaseString];
    if(!type)return nil;
    NSString *old=stored()[type.identifier];
    NSURL *app=old?[NSURL fileURLWithPath:old]:handler(type);
    if(!app||isOurs(app)||![NSFileManager.defaultManager fileExistsAtPath:app.path])return nil;
    return app;
}
static NSDictionary *snapshot(){
    NSMutableDictionary *d=[NSMutableDictionary dictionary];
    for(NSDictionary *r in MVTypes()){
        UTType *type=r[@"type"];NSURL *app=handler(type);
        d[type.identifier]=@{@"app":app.path?:@"",@"name":r[@"label"],@"previous":stored()[type.identifier]?:@"",@"active":@(isOurs(app))};
    }
    return d;
}
static void record(NSArray<NSDictionary*> *rows){
    NSMutableDictionary *old=[stored() mutableCopy];
    for(NSDictionary *r in rows){
        UTType *type=r[@"type"];NSURL *app=handler(type);
        if(app&&!isOurs(app))old[type.identifier]=app.path;
    }
    [NSUserDefaults.standardUserDefaults setObject:old forKey:MVHandlers];
}
static void assignType(NSDictionary *row,BOOL restore,void (^finished)(NSString*)){
    UTType *type=row[@"type"];NSURL *before=handler(type);
    if(isOurs(before)!=restore){finished(nil);return;}
    NSString *previous=stored()[type.identifier];
    NSURL *target=restore?(previous?[NSURL fileURLWithPath:previous]:nil):NSBundle.mainBundle.bundleURL;
    if(!target||![NSFileManager.defaultManager fileExistsAtPath:target.path]){
        finished(@"找不到原來使用的程式。");return;
    }
    if(!restore)record(@[row]);
    [NSWorkspace.sharedWorkspace setDefaultApplicationAtURL:target toOpenContentType:type completionHandler:^(NSError *err){
        dispatch_async(dispatch_get_main_queue(),^{
            NSURL *actual=handler(type);
            BOOL correct=restore?[actual.URLByResolvingSymlinksInPath.path isEqual:target.URLByResolvingSymlinksInPath.path]:isOurs(actual);
            finished(correct?nil:(err.localizedDescription?:@"macOS 尚未套用變更。"));
        });
    }];
}
static void changeList(NSArray *rows,NSUInteger i,BOOL restore,NSMutableArray *errors,void(^progress)(NSString *),void(^done)(NSArray*)){
    if(i>=rows.count){done(errors);return;}
    NSDictionary *row=rows[i];
    if(progress)progress(row[@"label"]);
    assignType(row,restore,^(NSString *e){
        if(e)[errors addObject:[NSString stringWithFormat:@"%@　%@",row[@"label"],e]];
        changeList(rows,i+1,restore,errors,progress,done);
    });
}
int MVAssociations(NSString *command,NSString *file){
    if(![command isEqual:@"status"]&&![command isEqual:@"apply"]&&![command isEqual:@"restore"])return 2;
    BOOL restore=[command isEqual:@"restore"];__block BOOL finished=NO;__block int result=0;
    if(![command isEqual:@"status"]){
        NSString *installed=[NSHomeDirectory() stringByAppendingPathComponent:@"Applications/Meteor View.app"];
        if(![NSBundle.mainBundle.bundlePath.stringByStandardizingPath isEqual:installed.stringByStandardizingPath])return 3;
        if(!restore)record(MVTypes());
        changeList(MVTypes(),0,restore,[NSMutableArray array],^(NSString *s){
            fprintf(stderr,"Checking %s\n",s.UTF8String);
        },^(NSArray *errors){
            for(NSString *msg in errors)fprintf(stderr,"%s\n",msg.UTF8String);
            result=errors.count?1:0;finished=YES;
        });
        while(!finished)[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.07]];
    }
    NSData *json=[NSJSONSerialization dataWithJSONObject:snapshot() options:NSJSONWritingSortedKeys|NSJSONWritingPrettyPrinted error:nil];
    if(file.length)[json writeToFile:file options:NSDataWritingAtomic error:nil];
    fwrite(json.bytes,1,json.length,stdout);puts("");return result;
}
void MVAlert(NSWindow *window,NSString *headline,NSString *details){
    NSAlert *a=[NSAlert new];a.messageText=headline;a.informativeText=details?:@"";
    [a addButtonWithTitle:@"知道了"];
    if(window&&window.isVisible&&!window.attachedSheet)[a beginSheetModalForWindow:window completionHandler:nil];
    else [a runModal];
}
@interface MVHandlersPanel : NSObject
@property(nonatomic) NSPanel *panel;
@property(nonatomic) NSMutableArray<NSButton*> *buttons;
@property(nonatomic) NSMutableArray<NSTextField*> *labels;
@property(nonatomic) NSTextField *message;
@property(nonatomic) NSButton *apply,*undo,*close;
@property(nonatomic) BOOL changing;
@end
@implementation MVHandlersPanel
- (void)update{
    int n=0,undoable=0;
    for(NSUInteger i=0;i<_buttons.count;i++){
        UTType *type=MVTypes()[i][@"type"];NSURL *app=handler(type);
        BOOL ours=isOurs(app);BOOL reversible=stored()[type.identifier]!=nil;
        if(ours){n++;if(reversible)undoable++;}
        NSTextField *label=_labels[i];
        label.stringValue=app?app.lastPathComponent.stringByDeletingPathExtension:@"未設定";
        label.textColor=ours?MVTint():NSColor.secondaryLabelColor;label.toolTip=app.path;
        NSButton *b=_buttons[i];b.title=ours?(reversible?@"還原":@"已設定"):@"設為預設";
        b.enabled=!_changing&&(!ours||reversible);b.toolTip=ours?stored()[type.identifier]:@"用 Meteor View 開啟這種格式";
    }
    _message.stringValue=[NSString stringWithFormat:@"已套用至 %d / %lu 種格式",n,(unsigned long)_buttons.count];
    _apply.enabled=!_changing&&n!=(NSInteger)_buttons.count;_undo.enabled=!_changing&&undoable>0;
    _close.enabled=!_changing;
}
- (void)action:(NSButton*)source{
    if(_changing)return;
    NSArray *rows=(source==_apply||source==_undo)?MVTypes():@[MVTypes()[source.tag]];
    BOOL restore=source==_undo||(source!=_apply&&isOurs(handler(rows[0][@"type"])));
    if(restore){
        NSMutableArray *filtered=[NSMutableArray array];for(NSDictionary *r in rows)if(stored()[[r[@"type"] identifier]])[filtered addObject:r];
        rows=filtered;
    }else record(rows);
    _changing=YES;[self update];
    changeList(rows,0,restore,[NSMutableArray array],^(NSString *s){
        self.message.stringValue=[@"正在設定 " stringByAppendingString:s];
    },^(NSArray *errors){
        self.changing=NO;[self update];
        if(errors.count)MVAlert(self.panel,@"部分格式未能套用",[errors componentsJoinedByString:@"\n"]);
    });
}
- (void)done:(id)sender{if(!_changing)[_panel.sheetParent endSheet:_panel];}
- (void)show:(NSWindow*)window{
    CGFloat h=173+MVTypes().count*29;
    _panel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,518,h) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    _panel.title=@"預設開啟程式";_buttons=[NSMutableArray array];_labels=[NSMutableArray array];
    NSView *view=_panel.contentView;
    NSTextField *heading=MVLabel(@"用 Meteor View 開啟",17,NSFontWeightSemibold);heading.frame=NSMakeRect(22,h-47,460,26);[view addSubview:heading];
    NSTextField *sub=MVLabel(@"選擇在 Finder 雙擊檔案時使用的程式。可逐項還原。",13,NSFontWeightRegular);
    sub.frame=NSMakeRect(22,h-74,478,24);sub.textColor=NSColor.secondaryLabelColor;[view addSubview:sub];
    for(NSUInteger i=0;i<MVTypes().count;i++){
        CGFloat y=h-106-29*i;NSDictionary *row=MVTypes()[i];
        NSTextField *kind=MVLabel(row[@"label"],13,NSFontWeightMedium);kind.frame=NSMakeRect(24,y,135,21);[view addSubview:kind];
        NSTextField *current=MVLabel(@"",13,NSFontWeightRegular);current.frame=NSMakeRect(163,y,216,21);[view addSubview:current];[_labels addObject:current];
        NSButton *button=[NSButton buttonWithTitle:@"設為預設" target:self action:@selector(action:)];button.tag=i;
        button.frame=NSMakeRect(384,y-3,112,28);[view addSubview:button];[_buttons addObject:button];
    }
    _message=MVLabel(@"",12,NSFontWeightRegular);_message.frame=NSMakeRect(24,56,470,20);_message.textColor=NSColor.secondaryLabelColor;[view addSubview:_message];
    _apply=[NSButton buttonWithTitle:@"全部設為預設" target:self action:@selector(action:)];
    _undo=[NSButton buttonWithTitle:@"全部還原" target:self action:@selector(action:)];
    _close=[NSButton buttonWithTitle:@"完成" target:self action:@selector(done:)];_close.keyEquivalent=@"\r";
    _apply.frame=NSMakeRect(17,14,132,34);_undo.frame=NSMakeRect(149,14,112,34);_close.frame=NSMakeRect(400,14,100,34);
    [view addSubview:_apply];[view addSubview:_undo];[view addSubview:_close];[self update];
    [window beginSheet:_panel completionHandler:^(NSModalResponse response){self.panel=nil;}];
}
@end
void MVShowTypes(NSWindow *parent){MVHandlersPanel *panel=[MVHandlersPanel new];[panel show:parent];}
