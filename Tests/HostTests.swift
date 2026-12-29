import AppKit
import InputMethodKit

/// A text field that treats keys like Chromium does. If no marked text exists
/// before or after a key, the page also receives that key, handled or not.
final class FakeHost: NSObject {
    var text = ""
    var mark = ""
    var seen = Set<String>()
    private var inserted = 0

    @objc(insertText:replacementRange:) func insert(_ value: Any, range: NSRange) {
        text += value as! String
        inserted += (value as! String).utf16.count
        mark = ""
    }
    @objc(setMarkedText:selectionRange:replacementRange:)
    func setMark(_ value: Any, selection: NSRange, range: NSRange) {
        mark = value as! String
        seen.insert(mark)
    }
    @objc func markedRange() -> NSRange {
        mark.isEmpty ? NSRange(location: NSNotFound, length: 0)
                     : NSRange(location: text.utf16.count, length: mark.utf16.count)
    }
    @objc func selectedRange() -> NSRange { NSRange(location: text.utf16.count, length: 0) }
    @objc(attributesForCharacterIndex:lineHeightRectangle:)
    func attributes(_ index: Int, rect: UnsafeMutablePointer<NSRect>) -> NSDictionary {
        rect.pointee = NSRect(x: 200, y: 400, width: 1, height: 18)
        return [:]
    }

    /// Returns the keys that reached the page.
    @discardableResult
    func press(_ controller: InputController, _ code: UInt16, _ characters: String,
               _ flags: NSEvent.ModifierFlags = [], held: Bool = false) -> Bool {
        let event = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: flags, timestamp: 1,
                                     windowNumber: 0, context: nil, characters: characters,
                                     charactersIgnoringModifiers: characters, isARepeat: held, keyCode: code)!
        let before = !mark.isEmpty
        inserted = 0
        let handled = controller.handle(event, client: self)
        let leaked = !handled || (!before && mark.isEmpty && inserted <= 1 && !isPrintable(characters))
        guard leaked else { return false }
        if code == 51 {
            if flags.contains(.command) { text = "" } else if !text.isEmpty { text.removeLast() }
        } else if !handled, isPrintable(characters), flags.intersection([.command, .control]).isEmpty {
            text += characters
        }
        return true
    }
    private func isPrintable(_ s: String) -> Bool {
        s.utf8.count == 1 && (32..<127).contains(s.utf8.first!)
    }
    func type(_ controller: InputController, _ keys: String) {
        for key in keys { press(controller, 0, String(key)) }
    }
}

@main
struct HostTests {
    @MainActor static func main() {
        _ = NSApplication.shared
        guard !PYASecureInput() else {
            print("Skipped: another application holds secure keyboard entry")
            exit(3)
        }
        let file = URL(fileURLWithPath: CommandLine.arguments[2])
        guard let engine = Engine(dictionary: CommandLine.arguments[1]) else { exit(2) }
        let store = PersonalStore(engine, fixture: file)
        Runtime.shared = Runtime(engine, store: store)
        let host = FakeHost()
        let input = InputController()
        var checks = 0
        func expect(_ text: String, marked: Bool = false, line: Int = #line) {
            checks += 1
            guard host.text == text, host.mark.isEmpty != marked else {
                print("Line \(line): got [\(host.text)] marked \(!host.mark.isEmpty), expected [\(text)]")
                exit(1)
            }
        }
        func start(_ text: String = "你好") {
            input.begin(host)
            host.text = text
            host.mark = ""
        }
        func erase(_ flags: NSEvent.ModifierFlags = [], held: Bool = false) {
            host.press(input, 51, "\u{7f}", flags, held: held)
        }
        let left = String(UnicodeScalar(NSLeftArrowFunctionKey)!)
        let up = String(UnicodeScalar(NSUpArrowFunctionKey)!)

        // Backspace edits the pinyin and stops at the committed text.
        start()
        host.type(input, "shijie")
        expect("你好", marked: true)
        erase()
        expect("你好", marked: true)
        for _ in 0..<20 { erase(held: true) }
        precondition(host.text == "你好")
        RunLoop.main.run(until: Date(timeIntervalSinceNow: max(0.15, NSEvent.keyRepeatInterval * 2 + 0.05) + 0.2))
        expect("你好")
        erase()
        expect("你")
        // A held key that began in the document keeps deleting there.
        start("一二三四")
        erase()
        for _ in 0..<2 { erase(held: true) }
        expect("一")
        // The next letter right after a held delete still starts a composition.
        start()
        host.type(input, "n")
        erase()
        erase(held: true)
        host.type(input, "nihao ")
        expect("你好你好")

        // Choosing the front part first does not touch the document.
        start()
        host.type(input, "nihaoshijie")
        for _ in 0..<6 { host.press(input, 123, left) }
        host.type(input, " ")
        expect("你好", marked: true)
        for _ in 0..<6 { erase() }
        expect("你好", marked: true)
        host.type(input, " ")
        expect("你好你好")

        // Word and line deletion discard only the composition.
        for flags in [NSEvent.ModifierFlags.option, .command] {
            start()
            host.type(input, "shijie")
            erase(flags)
            erase(flags, held: true)
            precondition(host.text == "你好")
        }
        // Escape and arrows belong to the composition, not to the page.
        start()
        host.type(input, "shi")
        precondition(!host.press(input, 125, up) && !host.press(input, 126, up))
        precondition(!host.press(input, 48, "\t") && !host.press(input, 123, left))
        expect("你好", marked: true)
        precondition(!host.press(input, 53, "\u{1b}"))
        expect("你好")
        precondition(host.press(input, 126, up) && host.press(input, 48, "\t"))

        // Shortcuts, Caps Lock and losing focus keep what was typed.
        start()
        host.type(input, "shijie")
        precondition(host.press(input, 8, "c", .command))
        expect("你好shijie")
        start()
        host.type(input, "ni")
        host.press(input, 0, "A", .capsLock)
        expect("你好niA")
        start()
        host.type(input, "ni")
        host.press(input, 49, " ", .capsLock)
        expect("你好你")
        start()
        host.type(input, "nihaoshijie")
        for _ in 0..<6 { host.press(input, 123, left) }
        host.type(input, " ")
        input.commitComposition(host)
        expect("你好你好shijie")
        input.end(host)
        expect("你好你好shijie")
        start()
        host.type(input, "shijie")
        input.end(host)
        expect("你好shijie")
        input.commitComposition(host)
        expect("你好shijie")

        // The host never sees pinyin before it is committed.
        precondition(host.seen.isSubset(of: ["", "\u{3000}", "\u{200B}"]))

        // Everyday words merge in place and can be undone.
        engine.clear()
        let before = engine.snapshot()!
        let result = store.addCommonWords()!
        precondition(result.count > 200 && engine.count == result.count && store.addCommonWords() == nil)
        precondition(store.replace(DictionaryChange(before: result.change.after, after: result.change.before)))
        precondition(engine.snapshot() == before)
        store.finish()
        print("\(checks) document checks with the real controller passed")
    }
}
