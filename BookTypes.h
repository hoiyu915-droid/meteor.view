#pragma once
#import <Foundation/Foundation.h>
static inline NSArray<NSString *> *MVBookExtensions(void) {
    return @[@"epub",@"txt",@"fb2",@"cbz",@"cbr",@"mobi",@"azw",@"azw3"];
}
static inline BOOL MVBookURL(NSURL *url) {
    return [MVBookExtensions() containsObject:url.pathExtension.lowercaseString];
}
static inline BOOL MVComicURL(NSURL *url) {
    return [@[@"cbz",@"cbr"] containsObject:url.pathExtension.lowercaseString];
}
