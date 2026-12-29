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
        // A commit replaces the placeholder, so it starts where that starts.
        NSRange marked=[(id<IMKTextInput>)client markedRange];
        if (marked.length && marked.location!=NSNotFound) return (int64_t)marked.location;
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
// Tells the host that a composition owns the keyboard. Without marked text,
// Chromium also runs Backspace, Escape and arrows against its own document.
// Only these fixed placeholders are ever sent, never pinyin or candidates.
bool PYAMark(id client, PYAMarkKind kind) {
    NSString *text=kind==PYAMarkComposing ? @"\u3000" : kind==PYAMarkShield ? @"\u200B" : @"";
    @try {
        [(id<IMKTextInput>)client setMarkedText:text selectionRange:NSMakeRange(0,0)
                               replacementRange:NSMakeRange(NSNotFound,0)];
        return true;
    } @catch (NSException *exception) { return false; }
}
bool PYASecureInput(void) { return IsSecureEventInputEnabled(); }
