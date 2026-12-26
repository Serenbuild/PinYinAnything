#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <InputMethodKit/InputMethodKit.h>
#include "../Core/Engine.hpp"
#include <algorithm>
#include <cstring>
#include <memory>

static std::unique_ptr<const pya::Lexicon> lexicon;
static IMKServer *server;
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

- (void)deactivateServer:(id)sender {
    [self resetInput];
    [super deactivateServer:sender];
}
- (void)activateServer:(id)sender {
    [self resetInput];
    [super activateServer:sender];
}
- (void)commitComposition:(id)sender { [self resetInput]; }
- (void)cancelComposition { [self resetInput]; }
- (void)hidePalettes { [self resetInput]; }
- (void)dealloc { [_panel orderOut:nil]; }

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
    if (!lexicon || event.type!=NSEventTypeKeyDown) return NO;
    if (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl |
                               NSEventModifierFlagOption | NSEventModifierFlagCapsLock)) {
        [self resetInput];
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
                [self resetInput];
                return NO;
            }
        }
    }
    auto result=_session.key(static_cast<char>(ch),*lexicon);
    if (_session.raw().empty()) [self resetInput];
    else [self presentFor:sender];
    if (!result.commit.empty()) {
        [(id<IMKTextInput>)sender insertText:str(result.commit) replacementRange:NSMakeRange(NSNotFound,0)];
    }
    return result.handled;
}
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSBundle *bundle=NSBundle.mainBundle;
        if (!bundle.resourcePath) return 2;
        try {
            lexicon=std::make_unique<pya::Lexicon>(bundle.resourcePath.fileSystemRepresentation);
        } catch (...) { return 3; }
        if (argc==2 && std::strcmp(argv[1],"--self-test")==0) {
            auto sample=lexicon->lookup("nihao");
            return !sample.empty() && sample.front()=="你好" &&
                NSClassFromString(bundle.infoDictionary[@"InputMethodServerControllerClass"]) ? 0:4;
        }
        [NSApplication sharedApplication];
        server=[[IMKServer alloc] initWithName:bundle.infoDictionary[@"InputMethodConnectionName"]
                             bundleIdentifier:bundle.bundleIdentifier];
        if (!server) return 5;
        [NSApp run];
    }
    return 0;
}
