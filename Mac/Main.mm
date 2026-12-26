#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <InputMethodKit/InputMethodKit.h>
#include "../Core/Engine.hpp"
#include <algorithm>
#include <cstring>
#include <memory>
#import <Carbon/Carbon.h>
#include <sys/stat.h>
#include "Store.hpp"

static std::unique_ptr<const pya::Lexicon> lexicon;
static IMKServer *server;
static pya::Personal personal;
static NSURL *dictionary;
static dispatch_queue_t storage;
static bool english=false, pendingSave=false, storageFailed=false;
static unsigned revision=0;

// IMK callbacks and model mutation stay on the main thread. Only immutable
// snapshots go to the serial writer. Explicit controls drain earlier writes.
static void savePersonal(bool synchronous) {
    pendingSave=false;
    unsigned ticket=++revision;
    NSData *data=local::encode(personal);
    if (synchronous) {
        dispatch_sync(storage,^{ storageFailed=!local::save(dictionary,data); });
        if (storageFailed) personal.enable(false);
        return;
    }
    dispatch_async(storage,^{
        bool ok=local::save(dictionary,data);
        dispatch_async(dispatch_get_main_queue(),^{
            if (ticket!=revision) return;
            storageFailed=!ok;
            if (!ok) personal.enable(false);
        });
    });
}
static void scheduleSave() {
    if (pendingSave) return;
    pendingSave=true;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if (pendingSave) savePersonal(false);
    });
}

static NSString *str(const std::string& s) {
    return [[NSString alloc] initWithBytes:s.data() length:s.size()
                                encoding:NSUTF8StringEncoding] ?: @"";
}

// One controller and one short-lived candidate panel per client. Do not use
// marked text: only an explicit selection should insert text into the host.
@interface PYAController : IMKInputController
@end
@implementation PYAController {
    pya::Session _session;
    pya::ShiftTap _shift;
    pya::Fragment _fragment;
    NSPanel *_modeBadge;
    NSUInteger _badgeSerial;
    NSPanel *_panel;
    NSTextField *_header;
    NSTextField *_row;
}

- (void)resetInput {
    _session.clear();
    [_panel orderOut:nil];
    _header.stringValue=@"";
    _row.stringValue=@"";
}

- (void)endSession {
    _shift.cancel();
    _fragment={};
    [self resetInput];
    [_modeBadge orderOut:nil];
}
- (void)deactivateServer:(id)sender {
    [self endSession];
    if (pendingSave) savePersonal(false);
    [super deactivateServer:sender];
}
- (void)activateServer:(id)sender {
    [self endSession];
    [super activateServer:sender];
}
- (void)commitComposition:(id)sender { [self endSession]; }
- (void)cancelComposition { [self endSession]; }
- (void)hidePalettes { [self endSession]; }
- (void)dealloc { [_panel orderOut:nil]; [_modeBadge orderOut:nil]; }
- (NSUInteger)recognizedEvents:(id)sender {
    return NSEventMaskKeyDown | NSEventMaskFlagsChanged;
}

- (NSMenu *)menu {
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"PinYinAnything"];
    [menu addItemWithTitle:english?@"切换到中文 ⇧":@"切换到英文 ⇧"
                    action:@selector(changeLanguage:) keyEquivalent:@""];
    [menu addItem:NSMenuItem.separatorItem];
    NSMenuItem *learn=[menu addItemWithTitle:storageFailed?@"个人词库不可用":@"使用并学习个人词库"
                    action:(storageFailed?(SEL)0:@selector(changeLearning:)) keyEquivalent:@""];
    learn.state=personal.enabled()?NSControlStateValueOn:NSControlStateValueOff;
    NSString *title=storageFailed?@"重置本地词库…":[NSString stringWithFormat:
                     @"清空个人词库… (%lu)",(unsigned long)personal.size()];
    [menu addItemWithTitle:title action:@selector(erasePersonal:) keyEquivalent:@""];
    return menu;
}
- (void)changeLearning:(id)sender {
    [self endSession];
    if (storageFailed) return;
    personal.enable(!personal.enabled());
    savePersonal(true);
}
- (void)erasePersonal:(id)sender {
    [self endSession];
    NSAlert *alert=[NSAlert new];
    alert.messageText=@"清空这台 Mac 上的个人词库？";
    alert.informativeText=@"已学词语和选词偏好将被删除，内置词库会保留。此操作无法撤销。";
    [alert addButtonWithTitle:@"取消"];
    [alert addButtonWithTitle:@"清空"];
    alert.window.level=NSPopUpMenuWindowLevel;
    if ([alert runModal]!=NSAlertSecondButtonReturn) return;
    personal.clear();
    if (!dictionary) dictionary=local::dictionaryURL(false);
    savePersonal(true);
    if (storageFailed) {
        NSAlert *failure=[NSAlert new];
        failure.messageText=@"未能清空磁盘词库，已暂停学习";
        failure.window.level=NSPopUpMenuWindowLevel;
        [failure runModal];
    }
}
- (void)changeLanguage:(id)sender {
    [self endSession];
    english=!english;
    NSRect frame=NSScreen.mainScreen.visibleFrame;
    if (!_modeBadge) {
        _modeBadge=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,58,38)
            styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
            backing:NSBackingStoreBuffered defer:NO];
        _modeBadge.backgroundColor=NSColor.clearColor;
        _modeBadge.opaque=NO;
        _modeBadge.ignoresMouseEvents=YES;
        _modeBadge.hidesOnDeactivate=NO;
        _modeBadge.level=NSPopUpMenuWindowLevel;
        _modeBadge.collectionBehavior=NSWindowCollectionBehaviorMoveToActiveSpace |
            NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorTransient;
        NSVisualEffectView *box=[[NSVisualEffectView alloc] initWithFrame:_modeBadge.contentView.bounds];
        box.material=NSVisualEffectMaterialPopover;
        box.state=NSVisualEffectStateActive;
        box.wantsLayer=YES;
        box.layer.cornerRadius=12;
        box.layer.masksToBounds=YES;
        _modeBadge.contentView=box;
        NSTextField *label=[NSTextField labelWithString:@""];
        label.alignment=NSTextAlignmentCenter;
        label.font=[NSFont systemFontOfSize:16 weight:NSFontWeightSemibold];
        label.frame=NSMakeRect(0,8,58,23);
        [box addSubview:label];
    }
    NSTextField *label=(NSTextField *)_modeBadge.contentView.subviews.firstObject;
    label.stringValue=english?@"EN":@"中";
    [_modeBadge setFrameOrigin:NSMakePoint(NSMidX(frame)-29,NSMinY(frame)+64)];
    [_modeBadge orderFrontRegardless];
    NSUInteger serial=++_badgeSerial;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,550*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        if (self->_badgeSerial==serial) [self->_modeBadge orderOut:nil];
    });
}

- (void)makePanel {
    _panel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,330,72)
                  styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
                  backing:NSBackingStoreBuffered defer:NO];
    _panel.releasedWhenClosed=NO;
    _panel.opaque=NO;
    _panel.backgroundColor=NSColor.clearColor;
    _panel.hasShadow=YES;
    _panel.level=NSPopUpMenuWindowLevel;
    _panel.ignoresMouseEvents=YES;
    _panel.hidesOnDeactivate=NO;
    _panel.collectionBehavior=NSWindowCollectionBehaviorMoveToActiveSpace |
                              NSWindowCollectionBehaviorFullScreenAuxiliary |
                              NSWindowCollectionBehaviorTransient;
    NSVisualEffectView *box=[[NSVisualEffectView alloc] initWithFrame:_panel.contentView.bounds];
    box.material=NSVisualEffectMaterialPopover;
    box.state=NSVisualEffectStateActive;
    box.wantsLayer=YES;
    box.layer.cornerRadius=12;
    box.layer.masksToBounds=YES;
    _panel.contentView=box;
    _header=[NSTextField labelWithString:@""];
    _header.font=[NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightMedium];
    _header.textColor=NSColor.secondaryLabelColor;
    _row=[NSTextField labelWithString:@""];
    for (NSTextField *field in @[_header,_row]) {
        field.lineBreakMode=NSLineBreakByTruncatingMiddle;
        field.maximumNumberOfLines=1;
        [box addSubview:field];
    }
}

- (void)presentFor:(id<IMKTextInput>)client {
    if (!_panel) [self makePanel];
    const auto& choices=_session.choices();
    const auto start=_session.offset();
    NSString *hint=@"";
    if (_session.raw().size()==pya::limit) hint=@"   已达上限";
    else if (choices.size()>pya::pageSize)
        hint=[NSString stringWithFormat:@"   %lu / %lu   −  =",
            (unsigned long)(1+start/pya::pageSize),
            (unsigned long)((choices.size()+pya::pageSize-1)/pya::pageSize)];
    _header.stringValue=[str(_session.raw()) stringByAppendingString:hint];
    NSMutableAttributedString *line=[[NSMutableAttributedString alloc] initWithString:@""];
    for (auto i=start;i<std::min(start+pya::pageSize,choices.size());++i) {
        NSString *label=[NSString stringWithFormat:@"%@%lu  %@",i==start?@"":@"    ",
                       (unsigned long)(i-start+1),str(choices[i])];
        NSDictionary *attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:17
                                  weight:(i==start?NSFontWeightSemibold:NSFontWeightRegular)],
             NSForegroundColorAttributeName:(i==start?NSColor.controlAccentColor:NSColor.labelColor)};
        [line appendAttributedString:[[NSAttributedString alloc] initWithString:label attributes:attrs]];
    }
    if (!line.length) {
        [line appendAttributedString:[[NSAttributedString alloc] initWithString:@"继续拼写，或按回车输入原文"
            attributes:@{NSForegroundColorAttributeName:NSColor.secondaryLabelColor,
                         NSFontAttributeName:[NSFont systemFontOfSize:14]}]];
    }
    _row.attributedStringValue=line;
    NSRect caret=NSZeroRect;
    @try {
        [client attributesForCharacterIndex:0 lineHeightRectangle:&caret];
    } @catch (NSException *exception) { caret=NSZeroRect; }
    NSScreen *display=NSScreen.mainScreen;
    for (NSScreen *s in NSScreen.screens) {
        if (NSPointInRect(caret.origin,s.frame)) { display=s; break; }
    }
    NSRect bounds=NSInsetRect(display.visibleFrame,8,8);
    CGFloat width=MIN(NSWidth(bounds),MAX(290,MAX(line.size.width,_header.fittingSize.width)+38));
    CGFloat height=72;
    _header.frame=NSMakeRect(15,42,width-30,20);
    _row.frame=NSMakeRect(15,9,width-30,26);
    CGFloat x=NSMinX(caret),y=NSMinY(caret)-height-6;
    if (NSEqualRects(caret,NSZeroRect)) {
        x=NSMidX(bounds)-width/2;
        y=NSMinY(bounds)+64;
    } else if (y<NSMinY(bounds)) y=NSMaxY(caret)+6;
    x=MAX(NSMinX(bounds),MIN(x,NSMaxX(bounds)-width));
    y=MAX(NSMinY(bounds),MIN(y,NSMaxY(bounds)-height));
    [_panel setFrame:NSMakeRect(x,y,width,height) display:YES];
    [_panel orderFrontRegardless];
}

- (BOOL)handleEvent:(NSEvent *)event client:(id)sender {
    if (!lexicon || IsSecureEventInputEnabled()) { [self endSession]; return NO; }
    const auto flags=event.modifierFlags;
    const auto other=flags & (NSEventModifierFlagCommand | NSEventModifierFlagControl |
        NSEventModifierFlagOption | NSEventModifierFlagCapsLock | NSEventModifierFlagFunction);
    if (event.type==NSEventTypeFlagsChanged) {
        if (_shift.flags(event.keyCode,flags & NSEventModifierFlagShift,other,event.timestamp)) {
            // Switching while composing abandons the unconfirmed buffer.
            [self changeLanguage:nil];
        }
        return NO;
    }
    _shift.cancel();
    if (event.type!=NSEventTypeKeyDown) return NO;
    if (english || (other & ~NSEventModifierFlagFunction)) {
        if (!_session.raw().empty() || !_fragment.word.empty()) [self endSession];
        return NO;
    }
    unichar ch=0;
    switch (event.keyCode) {
        case 51: ch='\b'; break;
        case 53: ch=27; break;
        case 36: case 76: ch='\r'; break;
        case 116: case 121:
            if (_session.raw().empty()) return NO;
            ch=event.keyCode==116?'-':'=';
            break;
        default: {
            NSString *characters=event.characters;
            if (characters.length!=1 || (ch=[characters characterAtIndex:0])>127) {
                [self endSession];
                return NO;
            }
        }
    }
    const bool selecting=personal.enabled() && !_session.raw().empty() &&
        (ch==' ' || (ch>='1' && ch<='5'));
    std::string reading=selecting?_session.raw():std::string{};
    auto result=_session.key(static_cast<char>(ch),*lexicon,&personal);
    if (!result.handled || ch==27 || ch=='\r' || ch=='\b') _fragment={};
    if (_session.raw().empty()) [self resetInput];
    else [self presentFor:sender];
    if (!result.commit.empty()) {
        const bool eligible=selecting && pya::Personal::valid(reading,result.commit);
        std::size_t caret=SIZE_MAX;
        if (eligible) {
            @try {
                NSRange range=[(id<IMKTextInput>)sender selectedRange];
                if (range.location!=NSNotFound && !range.length) caret=range.location;
            } @catch (NSException *exception) { caret=SIZE_MAX; }
        }
        @try {
            [(id<IMKTextInput>)sender insertText:str(result.commit) replacementRange:NSMakeRange(NSNotFound,0)];
        } @catch (NSException *exception) { _fragment={}; return NO; }
        if (eligible && !IsSecureEventInputEnabled()) {
            if (personal.confirm(reading,result.commit,_fragment,caret,event.timestamp)) scheduleSave();
        } else _fragment={};
    }
    return result.handled;
}
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        umask(0077);
        NSBundle *bundle=NSBundle.mainBundle;
        if (!bundle.resourcePath) return 2;
        try {
            lexicon=std::make_unique<pya::Lexicon>(bundle.resourcePath.fileSystemRepresentation);
        } catch (...) { return 3; }
        if (argc==2 && std::strcmp(argv[1],"--self-test")==0) {
            auto sample=lexicon->lookup("nihao");
            return local::storageCheck() && !sample.empty() && sample.front()=="你好" &&
                NSClassFromString(bundle.infoDictionary[@"InputMethodServerControllerClass"]) ? 0:4;
        }
        [NSApplication sharedApplication];
        storage=dispatch_queue_create("com.serenbuild.PinYinAnything.local",DISPATCH_QUEUE_SERIAL);
        dictionary=local::dictionaryURL(false);
        storageFailed=!local::load(dictionary,personal);
        if (storageFailed) personal.enable(false);
        [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationWillTerminateNotification
            object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) {
                if (pendingSave) savePersonal(true);
                else dispatch_sync(storage,^{});
            }];
        server=[[IMKServer alloc] initWithName:bundle.infoDictionary[@"InputMethodConnectionName"]
                             bundleIdentifier:bundle.bundleIdentifier];
        if (!server) return 5;
        [NSApp run];
    }
    return 0;
}
