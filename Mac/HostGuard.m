// Keep Objective-C exceptions from remote IMK proxies out of Swift frames.
#import "Bridge.h"
#import <InputMethodKit/InputMethodKit.h>
#import <Carbon/Carbon.h>

NSString *PYAHostBundleID(id controller) {
    @try {
        id client=[(IMKInputController *)controller client];
        if (![client respondsToSelector:@selector(bundleIdentifier)]) return nil;
        id identifier=[client bundleIdentifier];
        if ([identifier isKindOfClass:NSString.class] && [identifier length]<=255)
            return [identifier copy];
    } @catch (NSException *exception) { return nil; }
    return nil;
}
NSRect PYAGetCaret(id client) {
    NSRect rect=NSZeroRect;
    @try { [(id<IMKTextInput>)client attributesForCharacterIndex:0 lineHeightRectangle:&rect]; }
    @catch (NSException *exception) { return NSZeroRect; }
    return rect;
}
int64_t PYAGetIndex(id client) {
    @try {
        NSRange range=[(id<IMKTextInput>)client selectedRange];
        if (!range.length && range.location!=NSNotFound) return (int64_t)range.location;
    } @catch (NSException *exception) { return -1; }
    return -1;
}
bool PYAInsert(id client, NSString *text) {
    @try {
        [(id<IMKTextInput>)client insertText:text replacementRange:NSMakeRange(NSNotFound,0)];
        return true;
    } @catch (NSException *exception) { return false; }
}
bool PYASecureInput(void) { return IsSecureEventInputEnabled(); }
