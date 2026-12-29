import AppKit
import InputMethodKit

@objc(PYAController)
final class InputController: IMKInputController {
    private let composition = Composition()
    private var candidates: CandidateWindow?
    private var badge: ModeBadge?
    private var lastCandidateEdit: DictionaryChange?
    // Keep temporary Shift changes on this controller, never in a host history.
    private var localEnglish: Bool?
    private var menuKey: Data?
    private func currentKey() -> Data? {
        guard !PYASecureInput() else { return nil }
        return AppLanguages.key(PYAHostBundleID(self))
    }

    // Whether the host currently shows our placeholder.
    private var marked = false
    // A held delete key that emptied the composition must not go on into the document.
    private var holdingDelete = false
    private var shield: DispatchWorkItem?

    private func reset(_ sender: Any? = nil) {
        lastCandidateEdit = nil
        composition.reset()
        endShield()
        if marked {
            marked = false
            if let host = sender ?? client() { _ = PYAMark(host, .none) }
        }
        candidates?.hide()
        badge?.hide()
    }

    /// Leave unfinished input in the document instead of dropping it.
    @discardableResult private func settle(_ sender: Any?) -> Bool {
        guard let text = composition.pending, !PYASecureInput(), let host = sender ?? client() else {
            reset(sender)
            return true
        }
        // Clear first. The host may call commitComposition again while inserting.
        composition.reset()
        guard PYAInsert(host, text) else { reset(sender); return false }
        marked = false
        reset(sender)
        return true
    }

    /// Menu commands name their client in a dictionary. Keep what was typed,
    /// as a change of focus does.
    private func settle(command sender: Any?) {
        settle((sender as? NSDictionary)?[kIMKCommandClientName as Any] ?? client())
    }

    private func updateMark(_ sender: Any) {
        if composition.active { marked = PYAMark(sender, .composing) }
        else if marked {
            marked = false
            _ = PYAMark(sender, .none)
        }
    }

    private func endShield() {
        shield?.cancel()
        shield = nil
    }

    // The key-up event is not available, so the invisible mark ends shortly
    // after the last repeat instead.
    private func swallowRepeat(_ sender: Any) {
        endShield()
        marked = PYAMark(sender, .shield)
        let work = DispatchWorkItem { [weak self] in
            guard let self, self.marked, !self.composition.active else { return }
            self.reset(sender)
        }
        shield = work
        let wait = max(0.15, NSEvent.keyRepeatInterval * 2 + 0.05)
        DispatchQueue.main.asyncAfter(deadline: .now() + wait, execute: work)
    }

    // Everything a focus change does to the composition, apart from IMK itself.
    func begin(_ sender: Any?) {
        reset(sender)
        composition.restart()
        holdingDelete = false
    }
    func end(_ sender: Any?) {
        settle(sender)
        holdingDelete = false
    }

    override func activateServer(_ sender: Any!) {
        begin(sender)
        super.activateServer(sender)
        menuKey = nil
        localEnglish = nil
        if let languages = Runtime.shared?.languages, languages.hasRules {
            localEnglish = languages.mode(for: currentKey())
        }
    }

    override func deactivateServer(_ sender: Any!) {
        end(sender)
        menuKey = nil
        localEnglish = nil
        Runtime.shared?.store.flush()
        super.deactivateServer(sender)
    }

    override func commitComposition(_ sender: Any!) { settle(sender) }
    override func cancelComposition() { reset() }
    override func hidePalettes() {
        candidates?.hide()
        badge?.hide()
    }

    override func recognizedEvents(_ sender: Any!) -> Int {
        let mask: NSEvent.EventTypeMask = [.keyDown, .flagsChanged]
        return Int(mask.rawValue)
    }

    override func menu() -> NSMenu! {
        guard let runtime = Runtime.shared else { return nil }
        let menu = NSMenu(title: "PinYinAnything")
        let language = (localEnglish ?? runtime.english) ? "切换到中文 ⇧" : "切换到英文 ⇧"
        menu.addItem(withTitle: language, action: #selector(changeLanguage(_:)), keyEquivalent: "")
        menu.addItem(.separator())
        let languages = runtime.languages
        menuKey = currentKey()
        if languages.failed {
            menu.addItem(withTitle: "应用语言设置不可用", action: nil, keyEquivalent: "")
        } else if let key = menuKey {
            let mode = languages.mode(for: key)
            let options: [(String, Selector, Bool?)] = [
                ("本应用跟随全局", #selector(followGlobal(_:)), nil),
                ("本应用默认中文", #selector(defaultChinese(_:)), false),
                ("本应用默认英文", #selector(defaultEnglish(_:)), true)
            ]
            for (title, action, value) in options {
                let item = menu.addItem(withTitle: title, action: action, keyEquivalent: "")
                item.state = mode == value ? .on : .off
            }
        }
        if languages.hasRules || languages.failed {
            menu.addItem(withTitle: "清除所有应用语言设置…", action: #selector(clearDefaults(_:)), keyEquivalent: "")
        }
        if menuKey != nil || languages.hasRules || languages.failed { menu.addItem(.separator()) }
        let fuzzy = menu.addItem(withTitle: "模糊音", action: #selector(changeFuzzy(_:)), keyEquivalent: "")
        fuzzy.state = runtime.engine.fuzzy ? .on : .off
        let display = runtime.store.display
        let marks = menu.addItem(withTitle: "中文标点", action: #selector(changeMarks(_:)), keyEquivalent: "")
        marks.state = display.plain ? .off : .on
        menu.addItem(withTitle: "每页候选：\(display.width) 个（点按切换）", action: #selector(changeWidth(_:)), keyEquivalent: "")
        let quick = menu.addItem(withTitle: "用 ; 和 ' 选第二、三个候选", action: #selector(changeQuick(_:)), keyEquivalent: "")
        quick.state = display.quick ? .on : .off
        let paging = ["− =", "− = 和 , .", "− = 和 [ ]"][display.paging]
        menu.addItem(withTitle: "翻页键：\(paging)（点按切换）", action: #selector(changePaging(_:)), keyEquivalent: "")
        let large = menu.addItem(withTitle: "大字号候选", action: #selector(changeSize(_:)), keyEquivalent: "")
        large.state = display.large ? .on : .off
        menu.addItem(.separator())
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
        if let version = Runtime.version {
            menu.addItem(.separator())
            menu.addItem(withTitle: "正在运行 \(version)", action: nil, keyEquivalent: "")
            if let installed = Runtime.installed, installed != version {
                menu.addItem(withTitle: "已安装 \(installed)，点此重启输入法生效", action: #selector(restart(_:)), keyEquivalent: "")
            }
        }
        return menu
    }

    private func setDefault(_ english: Bool?, _ sender: Any?) {
        guard let key = menuKey, key == currentKey(),
              Runtime.shared?.languages.set(english, for: key) == true else {
            NSSound.beep()
            return
        }
        settle(command: sender)
        localEnglish = english
    }

    @objc private func followGlobal(_ sender: Any?) { setDefault(nil, sender) }
    @objc private func defaultChinese(_ sender: Any?) { setDefault(false, sender) }
    @objc private func defaultEnglish(_ sender: Any?) { setDefault(true, sender) }

    @objc private func clearDefaults(_ sender: Any?) {
        let alert = NSAlert()
        alert.messageText = "让所有应用跟随全局中英文设置？"
        alert.informativeText = "将移除所有应用的默认语言，个人词库保持不变。"
        alert.addButton(withTitle: "取消")
        alert.addButton(withTitle: "清除").hasDestructiveAction = true
        alert.window.level = .popUpMenu
        guard alert.runModal() == .alertSecondButtonReturn else { return }
        guard Runtime.shared?.languages.clear() == true else { NSSound.beep(); return }
        settle(command: sender)
        localEnglish = nil
    }

    @objc private func changeFuzzy(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        settle(command: sender)
        if !runtime.store.setFuzzy(!runtime.engine.fuzzy) { NSSound.beep() }
    }

    private func update(_ sender: Any?, _ change: (inout DisplaySettings) -> Void) {
        guard let store = Runtime.shared?.store else { return }
        settle(command: sender)
        var next = store.display
        change(&next)
        if !store.setDisplay(next) { NSSound.beep() }
    }
    @objc private func changeMarks(_ sender: Any?) { update(sender) { $0.plain.toggle() } }
    @objc private func changeQuick(_ sender: Any?) { update(sender) { $0.quick.toggle() } }
    @objc private func changePaging(_ sender: Any?) { update(sender) { $0.paging = ($0.paging + 1) % 3 } }
    @objc private func changeSize(_ sender: Any?) { update(sender) { $0.large.toggle() } }
    @objc private func changeWidth(_ sender: Any?) {
        update(sender) {
            let all = DisplaySettings.widths
            $0.width = all[((all.firstIndex(of: $0.width) ?? 0) + 1) % all.count]
        }
    }

    // macOS starts the installed version again when the input method is needed.
    // Quitting saves pending words first.
    @objc private func restart(_ sender: Any?) {
        settle(command: sender)
        NSApplication.shared.terminate(nil)
    }

    @objc private func manageWords(_ sender: Any?) {
        guard let runtime = Runtime.shared, runtime.store.available else { return }
        settle(command: sender)
        if runtime.dictionaryPanel == nil {
            runtime.dictionaryPanel = DictionaryPanel(engine: runtime.engine, store: runtime.store)
        }
        runtime.dictionaryPanel?.present()
    }

    @objc private func pauseLearning(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        settle(command: sender)
        if runtime.store.edit(PYA_PAUSE) == nil { NSSound.beep() }
    }

    @objc private func changeLearning(_ sender: Any?) {
        guard let runtime = Runtime.shared, !runtime.store.failed else { return }
        settle(command: sender)
        runtime.dictionaryPanel?.close()
        runtime.dictionaryPanel = nil
        runtime.engine.enabled.toggle()
        runtime.store.persistNow()
    }

    @objc private func erasePersonal(_ sender: Any?) {
        guard let runtime = Runtime.shared else { return }
        settle(command: sender)
        let alert = NSAlert()
        alert.messageText = "清空这台 Mac 上的个人词库？"
        alert.informativeText = "已学词语、自定义短语、置顶、候选排序和隐藏设置将被删除，内置词库和导出的备份会保留。此操作无法撤销。"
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

    @objc private func changeLanguage(_ sender: Any?) { switchLanguage(client()) }

    private func switchLanguage(_ host: Any?) {
        guard let runtime = Runtime.shared else { return }
        settle(host)
        if let localEnglish { self.localEnglish = !localEnglish }
        else { runtime.english.toggle() }
        if badge == nil { badge = ModeBadge() }
        badge?.show(english: localEnglish ?? runtime.english, caret: host.map { PYAGetCaret($0) } ?? .zero)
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
        case 116, 126: return composition.active ? UInt8(PYA_KEY_PAGE_UP) : nil
        case 121, 125: return composition.active ? UInt8(PYA_KEY_PAGE_DOWN) : nil
        default:
            guard let bytes = event.characters?.utf8, bytes.count == 1,
                  let value = bytes.first, value >= 32, value < 127 else { return nil }
            return value
        }
    }

    override func handle(_ event: NSEvent!, client sender: Any!) -> Bool {
        guard let event, let sender, let runtime = Runtime.shared, !PYASecureInput() else {
            reset(sender)
            return false
        }
        let flags = event.modifierFlags
        let shortcut = !flags.intersection([.command, .control, .option]).isEmpty
        let caps = flags.contains(.capsLock)
        if event.type == .flagsChanged {
            if composition.shift(event.keyCode, down: flags.contains(.shift),
                                 other: shortcut || caps || flags.contains(.function), time: event.timestamp) {
                // Only an explicit Shift tap can commit a pending literal on a mode change.
                if !(localEnglish ?? runtime.english) {
                    guard settle(sender) else { return false }
                }
                switchLanguage(sender)
            }
            return false
        }

        composition.cancelShift()
        guard event.type == .keyDown else { return false }
        let deleting = event.keyCode == 51 || event.keyCode == 117
        if !event.isARepeat { holdingDelete = false }
        else if deleting && holdingDelete && !composition.active {
            swallowRepeat(sender)
            return true
        }
        endShield()
        guard !(localEnglish ?? runtime.english) else {
            settle(sender)
            return false
        }
        guard composition.active else {
            guard !shortcut, !caps, let byte = key(event) else {
                reset(sender)
                return false
            }
            return press(byte, event, runtime, sender)
        }
        if deleting { holdingDelete = true }
        if shortcut {
            // Deleting by word or line only discards the composition itself.
            if deleting { reset(sender); return true }
            settle(sender)
            return false
        }
        // Tab moves the highlight. Function keys keep the composition as it is.
        if event.keyCode == 48 {
            return press(UInt8(flags.contains(.shift) ? PYA_KEY_PREVIOUS : PYA_KEY_NEXT), event, runtime, sender)
        }
        guard let byte = key(event) else { return true }
        if caps, (65...90).contains(byte & 0xDF) {
            settle(sender)
            return false
        }
        return press(byte, event, runtime, sender)
    }

    private func press(_ byte: UInt8, _ event: NSEvent, _ runtime: Runtime, _ sender: Any) -> Bool {
        lastCandidateEdit = nil
        let handled = composition.press(byte, engine: runtime.engine)
        return deliver(runtime, to: sender, handled: handled, time: event.timestamp)
    }

    private func interact(_ action: CandidateAction) {
        guard let runtime = Runtime.shared, !PYASecureInput(), composition.active,
              !(localEnglish ?? runtime.english), let sender = client() else {
            reset()
            return
        }
        composition.cancelShift()
        switch action {
        case .page(let direction):
            let key = direction < 0 ? UInt8(PYA_KEY_PAGE_UP) : UInt8(PYA_KEY_PAGE_DOWN)
            guard composition.press(key, engine: runtime.engine) else { return }
            lastCandidateEdit = nil
            presentCandidates(runtime, sender)
            return
        case .pick(let index):
            guard composition.pick(index, engine: runtime.engine) else { reset(); return }
            lastCandidateEdit = nil
            _ = deliver(runtime, to: sender, handled: true, time: ProcessInfo.processInfo.systemUptime)
            return
        case .undo:
            guard let edit = lastCandidateEdit,
                  runtime.store.replace(DictionaryChange(before: edit.after, after: edit.before)) else {
                NSSound.beep()
                return
            }
            lastCandidateEdit = nil
        case let .edit(source, destination):
            guard let change = runtime.store.editCandidates(composition, from: source, to: destination) else {
                NSSound.beep()
                return
            }
            lastCandidateEdit = change
        }
        guard composition.refresh(runtime.engine), !PYASecureInput() else { reset(); return }
        presentCandidates(runtime, sender)
    }

    private func deliver(_ runtime: Runtime, to sender: Any, handled: Bool, time: Double) -> Bool {
        if let text = composition.output {
            let learn = composition.learnable
            let index: Int64 = learn ? PYAGetIndex(sender) : -1
            guard PYAInsert(sender, text) else {
                reset(sender)
                return false
            }
            marked = false
            if PYASecureInput() {
                reset(sender)
                return handled
            }
            if learn && composition.confirm(runtime.engine, caret: index, time: time) {
                runtime.store.schedule()
            }
        }
        updateMark(sender)
        presentCandidates(runtime, sender)
        return handled
    }

    private func presentCandidates(_ runtime: Runtime, _ sender: Any) {
        if let page = composition.page {
            if candidates == nil { candidates = CandidateWindow() }
            candidates?.large = runtime.store.display.large
            candidates?.show(page, caret: PYAGetCaret(sender),
                             editable: runtime.store.available,
                             customized: composition.customized(runtime.engine),
                             undoable: lastCandidateEdit != nil) { [weak self] action in
                self?.interact(action)
            }
        } else {
            candidates?.hide()
        }
    }
}
