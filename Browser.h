#pragma once
#import "Viewer.h"
@class MVFolder, MVAsset;
NSURL *MVDemoFolder(void);
void MVReadImages(NSURL *dir,void (^finish)(NSArray<NSURL*>*,NSError*));
BOOL MVFolderURL(NSURL *url);
NSArray<NSURL*> *MVDropURLs(id<NSDraggingInfo> sender);

@interface MVBrowser : NSView <NSOutlineViewDelegate,NSOutlineViewDataSource,NSCollectionViewDataSource,
    NSCollectionViewDelegate,NSSearchFieldDelegate,NSDraggingDestination>
@property(nonatomic,weak) MVApp *owner;
@property(nonatomic) NSOutlineView *tree;
@property(nonatomic) NSCollectionView *grid;
@property(nonatomic) NSScrollView *wall;
@property(nonatomic) NSSearchField *query;
@property(nonatomic) NSPopUpButton *sort,*filter;
@property(nonatomic) NSSlider *sizeControl;
@property(nonatomic) NSButton *back,*forward,*up,*reload;
@property(nonatomic) NSURL *directory;
@property(nonatomic) NSArray<MVAsset*> *assets,*displayed;
@property(nonatomic) BOOL scanning,active,foldersOnly;
@property(nonatomic,readonly) NSArray<NSURL*> *selectedFiles,*imageFiles;
@property(nonatomic,readonly) NSUInteger readyCount;
- (instancetype)initWithOwner:(MVApp*)owner;
- (CGFloat)folderWidth;
- (void)indicateFile:(NSURL*)file;
- (void)browse:(NSURL*)url;
- (void)revealFile:(NSURL*)file;
- (void)resume;
- (void)suspend;
- (void)refresh:(id)sender;
- (void)previous:(id)sender;
- (void)next:(id)sender;
- (void)enclosing:(id)sender;
- (void)updateResults:(id)sender;
- (void)zoom:(id)sender;
- (void)openSelection:(id)sender;
- (void)showInFinder:(id)sender;
- (void)queueVisible;
@end
