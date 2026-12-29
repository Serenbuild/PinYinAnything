import AppKit
import InputMethodKit

// Time from a key event to a drawn candidate window, with the real controller,
// engine and window. The text field is a stand-in, so the messages between
// macOS and another application are not included. Synthetic input only.
final class Field: NSObject {
    var mark = ""
    @objc(insertText:replacementRange:) func insert(_ value: Any, range: NSRange) { mark = "" }
    @objc(setMarkedText:selectionRange:replacementRange:)
    func setMark(_ value: Any, selection: NSRange, range: NSRange) { mark = value as! String }
    @objc func markedRange() -> NSRange { NSRange(location: mark.isEmpty ? NSNotFound : 0, length: mark.utf16.count) }
    @objc func selectedRange() -> NSRange { NSRange(location: 0, length: 0) }
    @objc(attributesForCharacterIndex:lineHeightRectangle:)
    func attributes(_ index: Int, rect: UnsafeMutablePointer<NSRect>) -> NSDictionary {
        rect.pointee = NSRect(x: 200, y: 400, width: 1, height: 18)
        return [:]
    }
}

@main
struct Latency {
    static func milliseconds(_ work: () -> Void) -> Double {
        let start = DispatchTime.now().uptimeNanoseconds
        work()
        return Double(DispatchTime.now().uptimeNanoseconds - start) / 1e6
    }
    static func report(_ name: String, _ samples: [Double]) {
        let s = samples.sorted()
        func at(_ p: Double) -> String { String(format: "%6.2f", s[min(s.count - 1, Int(Double(s.count) * p))]) }
        print("\(name)  P50 \(at(0.5))  P95 \(at(0.95))  P99 \(at(0.99))  max \(at(1)) ms  (\(s.count))")
    }
    @MainActor static func main() {
        _ = NSApplication.shared
        guard !PYASecureInput() else { print("Skipped: secure keyboard entry"); exit(3) }
        var loaded: Engine?
        let load = milliseconds { loaded = Engine(dictionary: CommandLine.arguments[1]) }
        guard let engine = loaded else { exit(2) }
        let store = PersonalStore(engine, fixture: URL(fileURLWithPath: CommandLine.arguments[2]))
        Runtime.shared = Runtime(engine, store: store)
        if CommandLine.arguments.count > 3 {
            print(String(format: "Prepared in %.1f ms", milliseconds { CandidateWindow.prepare() }))
        }
        let field = Field(), probe = Composition()
        var input = InputController()
        var core = [Double](), handled = [Double](), drawn = [Double](), total = [Double]()
        let phrases = ["women", "shijian", "nihaoshijie", "jintianxiawukaihui", "wo", "xiexie",
                       "womenmingtianyiqiquchifan", "zhegewentiwolaikanyixia", "haode", "mingtian"]
        func press(_ key: Character) -> (Double, Double) {
            let event = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 1,
                                         windowNumber: 0, context: nil, characters: String(key),
                                         charactersIgnoringModifiers: String(key), isARepeat: false, keyCode: 0)!
            let a = milliseconds { _ = input.handle(event, client: field) }
            // Lay out, draw and hand the frame to the window server.
            let b = milliseconds {
                for window in NSApp.windows where window.isVisible { window.displayIfNeeded() }
                CATransaction.flush()
            }
            return (a, b)
        }
        let first = press("w")
        print(String(format: "Dictionary %.1f ms, first key %.1f ms", load, first.0 + first.1))
        _ = press(" ")
        if CommandLine.arguments.count > 3 {
            // Every application gets a controller and a window of its own.
            input = InputController()
            let other = press("w")
            print(String(format: "First key in another application %.1f ms", other.0 + other.1))
            _ = press(" ")
        } else { exit(0) }
        for _ in 0..<12 { for phrase in phrases {
            for key in phrase {
                core.append(milliseconds { _ = probe.press(key.asciiValue!, engine: engine) })
                let (a, b) = press(key)
                handled.append(a); drawn.append(b); total.append(a + b)
                // Leave gaps, as typing does.
                RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.004))
            }
            probe.reset()
            _ = press(" ")
        } }
        report("Engine only     ", core)
        report("Handle the key  ", handled)
        report("Draw the window ", drawn)
        report("Key to frame    ", total)
        exit(0)
    }
}
