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

        // Front words and single characters commit together, without the arrows.
        start("")
        host.type(input, "nihaoshijie4")
        expect("", marked: true)
        host.type(input, " ")
        expect("你好世界")
        // Tab moves the highlight, Shift-Tab returns. Space takes the highlighted one.
        start("")
        host.type(input, "shijian")
        precondition(!host.press(input, 48, "\t") && !host.press(input, 48, "\t"))
        precondition(!host.press(input, 48, "\u{19}", .shift))
        host.type(input, " ")
        expect("事件")
        // Quotes pair up, and start over in another document.
        start("")
        host.type(input, "\"nihao\"<\"")
        expect("“你好”《“")
        start("")
        host.type(input, "\"")
        expect("“")
        // Display choices persist in their own file and reject anything else.
        var choice = DisplaySettings()
        choice.width = 9; choice.large = true; choice.plain = true
        precondition(store.display == DisplaySettings() && store.setDisplay(choice))
        precondition(WordFile.display(beside: file) == choice && engine.width == 9)
        start("")
        host.type(input, "\"shijie,")
        expect("\"世界,")
        for bad in [[6, 0, 0], [5, 2, 0], [5, 0], [5, 0, 0, 0]] as [[UInt8]] {
            precondition(DisplaySettings(Data(bad)) == nil)
        }
        precondition(store.setDisplay(DisplaySettings()))
        // Menu commands keep what was typed.
        start("")
        host.type(input, "nihao")
        input.perform(Selector(("changeSize:")), with: [kIMKCommandClientName as String: host] as NSDictionary)
        expect("nihao")
        precondition(store.display.large && store.setDisplay(DisplaySettings()))
        // Key choices reach the engine and survive a restart. Defaults keep the old format.
        var keys = DisplaySettings()
        precondition(keys.bytes.count == 3)
        keys.quick = true
        keys.paging = 1
        precondition(store.setDisplay(keys) && WordFile.display(beside: file) == keys)
        start("")
        host.type(input, "yiyuan;")
        expect("意愿")
        precondition(store.setDisplay(DisplaySettings()))
        start("")
        host.type(input, "shenji[")
        expect("审")
        // A cell dictionary goes in through the private folder and out again.
        if CommandLine.arguments.count > 3 {
            let source = URL(fileURLWithPath: CommandLine.arguments[3])
            let scel = store.exchangeFolder!.appendingPathComponent("test.scel")
            try! FileManager.default.copyItem(at: source, to: scel)
            precondition(store.backups.contains { $0.lastPathComponent == "test.scel" })
            precondition(store.importCells(scel) && engine.cellLists.first?.title == "测试词库")
            start("")
            host.type(input, "qiongqilou ")
            expect("琼奇楼")
            let again = Engine(dictionary: CommandLine.arguments[1])!
            precondition(again.restoreCells(WordFile.cells(beside: file)!) && again.cellLists.first?.count == 1)
            precondition(store.removeCells("测试词库") && engine.cellLists.isEmpty)
            try! Data("broken".utf8).write(to: scel)
            precondition(!store.importCells(scel) && engine.cellLists.isEmpty)
        }
        // An update on disk is told apart from the running process.
        precondition(Runtime.describe(["CFBundleShortVersionString": "0.9.8", "CFBundleVersion": "18"]) == "0.9.8 (18)")
        precondition(Runtime.describe([:]) == nil)
        // Rules are listed apart from words.
        let rules = OrderRule.list(Data("PYA3 1 0\nshi\t事\t2\t0\n@shi\t是\t-1\n@shi\t时\t0\nEND 1\n".utf8))
        precondition(rules.map(\.slot) == [-1, 0] && rules[0].text == "是" && rules[0].key == "shi")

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
