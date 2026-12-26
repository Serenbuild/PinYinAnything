#pragma once
#import <Foundation/Foundation.h>
#include "../Core/Personal.hpp"

// Only this adapter accesses the sandbox's local personal dictionary.
// Never serialize the typing buffer, pending observations or caret information.
namespace local {
inline NSURL *dictionaryURL(bool testing) {
    NSFileManager *fs=NSFileManager.defaultManager;
    NSURL *parent=testing ? fs.temporaryDirectory :
        [fs URLForDirectory:NSApplicationSupportDirectory inDomain:NSUserDomainMask
           appropriateForURL:nil create:YES error:nullptr];
    NSString *name=testing ? NSUUID.UUID.UUIDString : @"PinYinAnything";
    NSURL *dir=[parent URLByAppendingPathComponent:name isDirectory:YES];
    if (![fs createDirectoryAtURL:dir withIntermediateDirectories:YES
        attributes:@{NSFilePosixPermissions:@0700} error:nullptr]) return nil;
    NSDictionary *attributes=[fs attributesOfItemAtPath:dir.path error:nullptr];
    if (![attributes[NSFileType] isEqual:NSFileTypeDirectory] ||
        ![fs setAttributes:@{NSFilePosixPermissions:@0700} ofItemAtPath:dir.path error:nullptr]) return nil;
    [dir setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nullptr];
    return [dir URLByAppendingPathComponent:@"Personal.v1"];
}

inline bool load(NSURL *file,pya::Personal& preferences) {
    if (!file) return false;
    NSError *error=nil;
    NSDictionary *info=[NSFileManager.defaultManager attributesOfItemAtPath:file.path error:&error];
    if (!info) return [error.domain isEqual:NSCocoaErrorDomain] &&
        (error.code==NSFileReadNoSuchFileError || error.code==NSFileNoSuchFileError);
    if (![info[NSFileType] isEqual:NSFileTypeRegular] ||
        [info[NSFileSize] unsignedLongLongValue]>131072 || [info[NSFilePosixPermissions] intValue]!=0600)
        return false;
    NSData *data=[NSData dataWithContentsOfURL:file options:0 error:nullptr];
    return data.length && data.length<=131072 &&
        preferences.restore(std::string((const char*)data.bytes,data.length));
}

inline bool save(NSURL *file,NSData *data) {
    if (!file || !data.length || data.length>131072) return false;
    if (![data writeToURL:file options:NSDataWritingAtomic error:nullptr]) return false;
    return [NSFileManager.defaultManager setAttributes:@{NSFilePosixPermissions:@0600}
                                        ofItemAtPath:file.path error:nullptr];
}
inline NSData *encode(const pya::Personal& preferences) {
    auto bytes=preferences.snapshot();
    return [NSData dataWithBytes:bytes.data() length:bytes.size()];
}
inline bool storageCheck() {
    NSURL *file=dictionaryURL(true);
    if (!file) return false;
    pya::Personal first,second,empty;
    pya::Fragment last;
    first.confirm("shijian","事件",last,0,0);
    first.confirm("shijian","事件",last,0,1);
    bool ok=load(file,second) && save(file,encode(first)) && load(file,second) &&
        first.snapshot()==second.snapshot() && second.size()==1;
    second.clear();
    second.enable(false);
    ok=ok && save(file,encode(second)) && load(file,empty) && !empty.enabled() && !empty.size();
    [NSFileManager.defaultManager removeItemAtURL:file.URLByDeletingLastPathComponent error:nullptr];
    return ok;
}
}
