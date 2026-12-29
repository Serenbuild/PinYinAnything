import AppKit

// Created only when requested. No words or search history in the system menu.
final class DictionaryPanel: NSPanel, NSTableViewDataSource, NSTableViewDelegate,
                             NSSearchFieldDelegate, NSWindowDelegate {
    private let engine: Engine
    private let store: PersonalStore
    private let search = NSSearchField()
    private let code = NSTextField()
    private let phrase = NSTextField()
    private let table = NSTableView()
    private let message = NSTextField(labelWithString: "")
    private var rows = [WordRow]()
    private var visibleRows = [WordRow]()
    // Hide and order rules follow the words in the same table.
    private var rules = [OrderRule]()
    private var visibleRules = [OrderRule]()
    private var lastChange: DictionaryChange?
    private var pinButton = NSButton()
    private var forgetButton = NSButton()
    private var undoButton = NSButton()

    override var canBecomeKey: Bool { true }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError() }

    init(engine: Engine, store: PersonalStore) {
        self.engine = engine
        self.store = store
        super.init(contentRect: NSRect(x: 0, y: 0, width: 604, height: 450),
                   styleMask: [.titled, .closable, .nonactivatingPanel],
                   backing: .buffered, defer: false)
        title = "个人词库"
        delegate = self
        isReleasedWhenClosed = false
        hidesOnDeactivate = false
        level = .floating
        isExcludedFromWindowsMenu = true
        let heading = NSTextField(labelWithString: "我的词条")
        heading.font = .systemFont(ofSize: 19, weight: .semibold)
        place(heading, 20, 400, 200, 26)
        search.placeholderString = "搜索拼写或内容"
        search.recentsAutosaveName = nil
        search.maximumRecents = 0
        search.delegate = self
        place(search, 326, 400, 258, 26)

        code.placeholderString = "简码，如 pr"
        phrase.placeholderString = "短语，如 Pull Request"
        for field in [code, phrase] {
            field.bezelStyle = .roundedBezel
            field.font = .systemFont(ofSize: 13)
            field.usesSingleLineMode = true
            field.target = self
            field.action = #selector(addPhrase)
        }
        place(code, 20, 354, 145, 28)
        place(phrase, 174, 354, 312, 28)
        let add = button("添加并置顶", #selector(addPhrase), 491, 354, 98)
        add.bezelColor = .controlAccentColor
        let scroller = NSScrollView()
        scroller.hasVerticalScroller = true
        scroller.borderType = .bezelBorder
        table.rowHeight = 25
        table.usesAlternatingRowBackgroundColors = true
        table.allowsColumnReordering = false
        table.allowsMultipleSelection = false
        table.columnAutoresizingStyle = .lastColumnOnlyAutoresizingStyle
        for (id, title, width) in [("code", "拼写", 148), ("phrase", "内容", 268), ("type", "来源", 110)] {
            let column = NSTableColumn(identifier: NSUserInterfaceItemIdentifier(id))
            column.title = title
            column.width = CGFloat(width)
            table.addTableColumn(column)
        }
        table.delegate = self
        table.dataSource = self
        scroller.documentView = table
        place(scroller, 20, 116, 564, 224)
        pinButton = button("置顶", #selector(togglePin), 15, 77, 90)
        forgetButton = button("删除", #selector(forget), 106, 77, 70)
        undoButton = button("撤销上次操作", #selector(undoChange), 447, 77, 143)
        message.font = .systemFont(ofSize: 12)
        message.textColor = .secondaryLabelColor
        message.lineBreakMode = .byTruncatingTail
        place(message, 20, 51, 564, 20)
        _ = button("打开备份文件夹", #selector(openFolder), 15, 12, 146)
        _ = button("加入常用词", #selector(addCommonWords), 162, 12, 118)
        _ = button("导入…", #selector(importBackup), 398, 12, 92)
        _ = button("导出…", #selector(exportBackup), 493, 12, 96)
        center()
    }

    private func place(_ view: NSView, _ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat) {
        view.frame = NSRect(x: x, y: y, width: w, height: h)
        contentView?.addSubview(view)
    }

    private func button(_ title: String, _ action: Selector, _ x: CGFloat, _ y: CGFloat, _ width: CGFloat) -> NSButton {
        let button = NSButton(title: title, target: self, action: action)
        button.bezelStyle = .rounded
        place(button, x, y, width, 28)
        return button
    }

    func present() {
        guard store.available else { return }
        reload()
        orderFrontRegardless()
        makeKey()
        makeFirstResponder(search)
    }

    func windowWillClose(_ notification: Notification) {
        lastChange = nil
        rows.removeAll()
        visibleRows.removeAll()
        rules.removeAll()
        visibleRules.removeAll()
        table.reloadData()
        for field in [code, phrase, search] { field.stringValue = "" }
        message.stringValue = ""
        undoManager?.removeAllActions()
    }

    private func reload(_ status: String = "") {
        guard store.available, let bytes = engine.snapshot() else { close(); return }
        rows = WordRow.list(bytes).sorted { a, b in
            if a.pinned != b.pinned { return a.pinned }
            if a.key != b.key { return a.key < b.key }
            return a.text < b.text
        }
        rules = OrderRule.list(bytes).sorted { ($0.key, $0.slot, $0.text) < ($1.key, $1.slot, $1.text) }
        if lastChange?.after != bytes { lastChange = nil }
        filterRows()
        message.stringValue = status.isEmpty
            ? "共 \(rows.count) 条词，\(rules.count) 条排序和隐藏规则 · 仅存本机。删除规则即恢复默认。" : status
    }

    func controlTextDidChange(_ obj: Notification) { filterRows() }
    private func filterRows() {
        let term = search.stringValue
        visibleRows = term.isEmpty ? rows : rows.filter {
            $0.key.localizedCaseInsensitiveContains(term) || $0.text.localizedCaseInsensitiveContains(term)
        }
        visibleRules = term.isEmpty ? rules : rules.filter {
            $0.key.localizedCaseInsensitiveContains(term) || $0.text.localizedCaseInsensitiveContains(term)
        }
        table.deselectAll(nil)
        table.reloadData()
        updateButtons()
    }
    private var selection: WordRow? {
        visibleRows.indices.contains(table.selectedRow) ? visibleRows[table.selectedRow] : nil
    }
    private var selectedRule: OrderRule? {
        let index = table.selectedRow - visibleRows.count
        return visibleRules.indices.contains(index) ? visibleRules[index] : nil
    }
    func numberOfRows(in tableView: NSTableView) -> Int { visibleRows.count + visibleRules.count }
    func tableView(_ tableView: NSTableView, viewFor tableColumn: NSTableColumn?, row: Int) -> NSView? {
        guard let id = tableColumn?.identifier.rawValue, row >= 0, row < visibleRows.count + visibleRules.count else { return nil }
        let label = NSTextField(labelWithString: "")
        label.lineBreakMode = .byTruncatingTail
        guard visibleRows.indices.contains(row) else {
            let rule = visibleRules[row - visibleRows.count]
            label.textColor = .secondaryLabelColor
            label.stringValue = id == "code" ? rule.key : id == "phrase" ? rule.text
                : rule.slot < 0 ? "已隐藏" : "排在第 \(rule.slot + 1) 位"
            return label
        }
        let item = visibleRows[row]
        switch id {
        case "code": label.stringValue = item.key
        case "phrase": label.stringValue = item.text
        default:
            label.stringValue = (item.pinned ? "置顶 · " : "") + (item.manual ? "手动" : "学习")
            label.textColor = item.pinned ? .controlAccentColor : .secondaryLabelColor
        }
        return label
    }
    func tableViewSelectionDidChange(_ notification: Notification) { updateButtons() }
    private func updateButtons() {
        pinButton.isEnabled = selection != nil
        pinButton.title = selection?.pinned == true ? "取消置顶" : "置顶"
        forgetButton.isEnabled = selection != nil || selectedRule != nil
        forgetButton.title = selectedRule == nil ? "删除" : "恢复"
        undoButton.isEnabled = lastChange != nil
    }

    @objc private func addPhrase() {
        let key = code.stringValue.trimmingCharacters(in: .whitespaces).lowercased()
        let text = phrase.stringValue.trimmingCharacters(in: .whitespaces)
        guard (1...64).contains(key.utf8.count), key.utf8.allSatisfy({ (97...122).contains($0) }),
              !text.isEmpty, text.utf8.count <= 256 else {
            message.stringValue = "简码限 1–64 个英文字母，短语限 256 字节。"
            return
        }
        guard let change = store.edit(PYA_ADD, key: key, text: text) else {
            message.stringValue = "未保存。请检查重复词条、特殊字符、手动短语容量或磁盘状态。"
            return
        }
        lastChange = change
        code.stringValue = ""
        phrase.stringValue = ""
        search.stringValue = ""
        reload("已添加并置顶。用空格或数字键选取短语。")
    }

    @objc private func addCommonWords() {
        guard let result = store.addCommonWords() else {
            message.stringValue = "没有加入新词。常用词已在词库中，或词库暂时无法保存。"
            return
        }
        lastChange = result.change
        reload("已加入 \(result.count) 个常用词，原有词条不变。关闭窗口前可撤销。")
    }

    private func editSelection(_ action: Int32) {
        guard let row = selection else { return }
        guard let change = store.edit(action, key: row.key, text: row.text) else {
            reload("未能保存，词库可能已变化。")
            return
        }
        lastChange = change
        reload("更改已保存。关闭窗口前可撤销上次操作。")
    }
    @objc private func togglePin() { editSelection(selection?.pinned == true ? PYA_UNPIN : PYA_PIN) }
    @objc private func forget() {
        guard let rule = selectedRule else { editSelection(PYA_FORGET); return }
        guard let change = store.edit(PYA_RELEASE, key: rule.key, text: rule.text) else {
            reload("未能保存，词库可能已变化。")
            return
        }
        lastChange = change
        reload("已移除这条规则。关闭窗口前可撤销。")
    }
    @objc private func undoChange() {
        guard let change = lastChange else { return }
        let ok = store.replace(DictionaryChange(before: change.after, after: change.before))
        if ok { lastChange = nil }
        reload(ok ? "已撤销。" : "无法撤销。为保留新变化，没有覆盖当前词库。")
    }

    private func confirm(_ title: String, _ detail: String, _ accept: String, view: NSView? = nil) -> Bool {
        let alert = NSAlert()
        alert.messageText = title
        alert.informativeText = detail
        alert.accessoryView = view
        alert.addButton(withTitle: "取消")
        alert.addButton(withTitle: accept)
        alert.window.level = .modalPanel
        return alert.runModal() == .alertSecondButtonReturn
    }
    @objc private func openFolder() {
        guard let folder = store.exchangeFolder, NSWorkspace.shared.open(folder) else {
            message.stringValue = "无法打开本机备份文件夹。"
            return
        }
    }
    @objc private func exportBackup() {
        guard confirm("导出本机词库？", "备份包含明文词条和选词偏好。清空个人词库不会删除备份，请妥善保管。", "导出") else { return }
        guard let url = store.exportBackup() else { message.stringValue = "导出失败。"; return }
        message.stringValue = "已保存到本机备份文件夹。"
        NSWorkspace.shared.activateFileViewerSelecting([url])
    }
    @objc private func importBackup() {
        let files = store.backups, lists = engine.cellLists
        guard !files.isEmpty || !lists.isEmpty else {
            message.stringValue = "先打开备份文件夹，将 .pya 备份或搜狗 .scel 细胞词库放入，再点导入。"
            return
        }
        let picker = NSPopUpButton(frame: NSRect(x: 0, y: 0, width: 350, height: 26), pullsDown: false)
        // Menu items instead of titles, because equal titles would be merged.
        for file in files { picker.menu?.addItem(withTitle: file.lastPathComponent, action: nil, keyEquivalent: "") }
        for list in lists {
            picker.menu?.addItem(withTitle: "移除已导入：\(list.title)（\(list.count) 词）", action: nil, keyEquivalent: "")
        }
        guard confirm("选择备份或细胞词库", "来自备份文件夹。只导入你信任的文件。细胞词库与个人词库分开存放，可随时移除。", "继续", view: picker) else { return }
        let index = picker.indexOfSelectedItem
        if index >= files.count, lists.indices.contains(index - files.count) {
            let title = lists[index - files.count].title
            message.stringValue = store.removeCells(title) ? "已移除「\(title)」。" : "未能移除「\(title)」。"
            return
        }
        guard files.indices.contains(index) else { return }
        if files[index].pathExtension == "scel" {
            guard store.importCells(files[index]) else {
                message.stringValue = "无法导入：文件无效、没有新词，或总数超过 10 万词。"
                return
            }
            message.stringValue = engine.cellLists.last.map { "已导入「\($0.title)」，新增 \($0.count) 词。" } ?? ""
            return
        }
        guard let change = store.preview(files[index]) else {
            message.stringValue = "备份无效或已损坏，当前词库保持不变。"
            return
        }
        let old = WordRow.list(change.before).count
        let new = WordRow.list(change.after).count
        guard confirm("替换个人词库？", "当前 \(old) 条将替换为备份中的 \(new) 条。候选排序和隐藏设置也会替换。保留本机学习开关。", "替换") else { return }
        guard store.replace(change) else {
            reload("词库已变化或无法写入，未替换。")
            return
        }
        lastChange = change
        search.stringValue = ""
        reload("已导入 \(new) 条。关闭窗口前可撤销。")
    }
}
