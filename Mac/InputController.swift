import AppKit
import InputMethodKit

@objc(PYAController)
final class InputController: IMKInputController {
    private let composition = Composition()
    private var candidates: CandidateWindow?
    private var badge: ModeBadge?

    private func reset() {
        composition.reset()
        candidates?.hide()
        badge?.hide()
    }

    override func activateServer(_ sender: Any!) {
        reset()
        super.activateServer(sender)
    }

    override func deactivateServer(_ sender: Any!) {
        reset()
        Runtime.shared?.store.flush()
        super.deactivateServer(sender)
    }

    override func commitComposition(_ sender: Any!) { reset() }
    override func cancelComposition() { reset() }
    override func hidePalettes() { reset() }

    override func recognizedEvents(_ sender: Any!) -> Int {
        let mask: NSEvent.EventTypeMask = [.keyDown, .flagsChanged]
        return Int(mask.rawValue)
    }

    override func menu() -> NSMenu! {
        guard let runtime = Runtime.shared else { return nil }
        let menu = NSMenu(title: "PinYinAnything")
        let language = runtime.english ? "切换到中文 ⇧" : "切换到英文 ⇧"
        menu.addItem(withTitle: language, action: #selector(changeLanguage(_:)), keyEquivalent: "")
        menu.addItem(.separator())
        let fuzzy = menu.addItem(withTitle: "模糊音", action: #selector(changeFuzzy(_:)), keyEquivalent: "")
        fuzzy.state = runtime.engine.fuzzy ? .on : .off
        let failed = runtime.store.failed
        let item = menu.addItem(withTitle: failed ? "个人词库不可用" : "使用个人词库",
                                action: failed ? nil : #selector(changeLearning(_:)), keyEquivalent: "")
        item.state = runtime.engine.enabled ? .on : .off
        if runtime.store.available {
            let pause = menu.addItem(withTitle: "暂停学习", action: #selector(pauseLearning(_:)), keyEquivalent: "")
            pause.state = runtime.engine.paused ? .on : .off
            menu.addItem(withTitle: "管理个人词库…", action: #selector(manageWords(_:)), keyEquivalent: "")
        }
        let clear = failed ? "重置本地词库…" : "清空个人词库… (\(runtime.engine.count))"
        menu.addItem(withTitle: clear, action: #selector(erasePersonal(_:)), keyEquivalent: "")
        return menu
    }

    @objc private func changeFuzzy(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        if runtime.store.setFuzzy(!runtime.engine.fuzzy) { reset() }
        else { NSSound.beep() }
    }

    @objc private func manageWords(_ sender: Any?) {
        guard let runtime = Runtime.shared, runtime.store.available else { return }
        reset()
        if runtime.dictionaryPanel == nil {
            runtime.dictionaryPanel = DictionaryPanel(engine: runtime.engine, store: runtime.store)
        }
        runtime.dictionaryPanel?.present()
    }

    @objc private func pauseLearning(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        reset()
        if runtime.store.edit(PYA_PAUSE) == nil { NSSound.beep() }
    }

    @objc private func changeLearning(_ sender: Any?) {
        guard let runtime = Runtime.shared, !runtime.store.failed else { return }
        reset()
        runtime.dictionaryPanel?.close()
        runtime.dictionaryPanel = nil
        runtime.engine.enabled.toggle()
        runtime.store.persistNow()
    }

    @objc private func erasePersonal(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        reset()
        let alert = NSAlert()
        alert.messageText = "清空这台 Mac 上的个人词库？"
        alert.informativeText = "已学词语、自定义短语和置顶偏好将被删除，内置词库和导出的备份会保留。此操作无法撤销。"
        alert.addButton(withTitle: "取消")
        alert.addButton(withTitle: "清空").hasDestructiveAction = true
        alert.window.level = .popUpMenu
        guard alert.runModal() == .alertSecondButtonReturn else { return }
        runtime.dictionaryPanel?.close()
        runtime.dictionaryPanel = nil
        runtime.engine.clear()
        runtime.store.persistNow()
        if runtime.store.failed {
            let failure = NSAlert()
            failure.messageText = "未能清空磁盘词库，已暂停学习"
            failure.window.level = .popUpMenu
            failure.runModal()
        }
    }

    @objc private func changeLanguage(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        reset()
        runtime.english.toggle()
        if badge == nil { badge = ModeBadge() }
        badge?.show(english: runtime.english)
    }

    private func key(_ event: NSEvent) -> UInt8? {
        switch event.keyCode {
        case 51: return 8
        case 53: return 27
        case 36, 76: return 13
        case 123: return composition.active ? UInt8(PYA_KEY_LEFT) : nil
        case 124: return composition.active ? UInt8(PYA_KEY_RIGHT) : nil
        case 115: return composition.active ? UInt8(PYA_KEY_HOME) : nil
        case 119: return composition.active ? UInt8(PYA_KEY_END) : nil
        case 117: return composition.active ? UInt8(PYA_KEY_DELETE) : nil
        case 116: return composition.active ? UInt8(PYA_KEY_PAGE_UP) : nil
        case 121: return composition.active ? UInt8(PYA_KEY_PAGE_DOWN) : nil
        default:
            guard let bytes = event.characters?.utf8, bytes.count == 1,
                  let value = bytes.first, value >= 32, value < 127 else { return nil }
            return value
        }
    }

    override func handle(_ event: NSEvent!, client sender: Any!) -> Bool {
        guard let event, let sender, let runtime = Runtime.shared, !PYASecureInput() else {
            reset()
            return false
        }
        let flags = event.modifierFlags
        let shortcut = !flags.intersection([.command, .control, .option, .capsLock]).isEmpty
        if event.type == .flagsChanged {
            if composition.shift(event.keyCode, down: flags.contains(.shift),
                                 other: shortcut || flags.contains(.function), time: event.timestamp) {
                // Only an explicit Shift tap can commit a pending literal on a mode change.
                if !runtime.english, let raw = composition.page?.reading {
                    guard PYAInsert(sender, raw) else { return false }
                }
                changeLanguage(nil)
            }
            return false
        }

        composition.cancelShift()
        guard event.type == .keyDown else { return false }
        guard !runtime.english, !shortcut, let byte = key(event) else {
            composition.reset()
            candidates?.hide()
            return false
        }
        let handled = composition.press(byte, engine: runtime.engine)
        if let text = composition.output {
            let learn = composition.learnable
            let index: Int64 = learn ? PYAGetIndex(sender) : -1
            guard PYAInsert(sender, text) else {
                reset()
                return false
            }
            if PYASecureInput() {
                reset()
                return handled
            }
            if learn && composition.confirm(runtime.engine, caret: index, time: event.timestamp) {
                runtime.store.schedule()
            }
        }
        // Position any suffix at the new caret after a partial commit.
        if let page = composition.page {
            if candidates == nil { candidates = CandidateWindow() }
            candidates?.show(page, caret: PYAGetCaret(sender))
        } else {
            candidates?.hide()
        }
        return handled
    }
}
