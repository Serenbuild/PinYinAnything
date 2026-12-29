import AppKit
import QuartzCore

// Opaque colors keep text independent of the wallpaper and system accent.
enum CandidateColors {
    private static func rgb(_ hex: Int) -> NSColor {
        NSColor(srgbRed: CGFloat((hex >> 16) & 255) / 255,
                green: CGFloat((hex >> 8) & 255) / 255,
                blue: CGFloat(hex & 255) / 255, alpha: 1)
    }
    private static func pair(_ light: Int, _ dark: Int) -> NSColor {
        NSColor(name: nil) { appearance in
            rgb(appearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua ? dark : light)
        }
    }
    static let paper = pair(0xFFFBFC, 0x211C20)
    static let ink = pair(0x39252E, 0xFFFBFC)
    static let hint = pair(0x524850, 0xD0C6CC)
    static let rule = pair(0xE8D4DD, 0x52444C)
    static let hover = pair(0xFCE9F0, 0x48313D)
    static let selected = rgb(0xA70D40)
    static let onSelected = rgb(0xFFFFFF)
    static let marker = pair(0xA70D40, 0xFF95B1)
}

private final class CandidateSurface: NSView {
    override func draw(_ dirtyRect: NSRect) {
        CandidateColors.paper.setFill()
        let outline = NSBezierPath(roundedRect: bounds.insetBy(dx: 0.5, dy: 0.5), xRadius: 15, yRadius: 15)
        outline.fill()
        CandidateColors.rule.setStroke()
        outline.lineWidth = 1
        outline.stroke()
        if bounds.height > 50 {
            CandidateColors.rule.setFill()
            NSBezierPath(rect: NSRect(x: 15, y: 47, width: max(0, bounds.width - 30), height: 0.75)).fill()
        }
    }
    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        needsDisplay = true
    }
}

extension NSPanel {
    convenience init(width: CGFloat, height: CGFloat) {
        let frame = NSRect(x: 0, y: 0, width: width, height: height)
        self.init(contentRect: frame, styleMask: [.borderless, .nonactivatingPanel],
                   backing: .buffered, defer: false)
        isReleasedWhenClosed = false
        isOpaque = false
        backgroundColor = .clear
        hasShadow = true
        ignoresMouseEvents = true
        hidesOnDeactivate = false
        level = .popUpMenu
        collectionBehavior = [.moveToActiveSpace, .fullScreenAuxiliary, .transient]
        contentView = CandidateSurface(frame: frame)
    }

    func label(font: NSFont) -> NSTextField {
        let label = NSTextField(labelWithString: "")
        label.textColor = CandidateColors.ink
        label.font = font
        label.maximumNumberOfLines = 1
        label.lineBreakMode = .byTruncatingMiddle
        contentView?.addSubview(label)
        return label
    }
}

enum CandidateAction: Equatable {
    case page(Int)
    case pick(Int)
    case edit(Int, Int)
    case undo
}

// Offset presentation layers only. Layout and hit testing are always current.
@MainActor private enum Motion {
    static func play(_ view: NSView, _ key: String, from: CGFloat, to: CGFloat,
                     duration: Double = 0.115) {
        guard let layer = view.layer else { return }
        layer.removeAnimation(forKey: key)
        guard !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion else { return }
        let animation = CABasicAnimation(keyPath: key)
        animation.fromValue = from
        animation.toValue = to
        animation.duration = duration
        animation.timingFunction = CAMediaTimingFunction(name: .easeOut)
        layer.add(animation, forKey: key)
    }
}

private final class CandidateCell: NSView {
    private let text = NSTextField(labelWithString: "")
    private var selected = false
    private var natural = NSSize.zero
    var hovering = false { didSet { if hovering != oldValue { needsDisplay = true } } }
    var pressed = false { didSet { if pressed != oldValue { needsDisplay = true } } }
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        text.maximumNumberOfLines = 1
        text.lineBreakMode = .byTruncatingMiddle
        text.alignment = .center
        addSubview(text)
    }
    required init?(coder: NSCoder) { return nil }

    func reset() {
        layer?.removeAllAnimations()
        layer?.zPosition = 0
        hovering = false
        pressed = false
        isHidden = true
        text.stringValue = ""
        toolTip = nil
    }
    func set(_ value: String, at index: Int?, suggestion: Bool, chosen: Bool, large: Bool) -> CGFloat {
        selected = chosen
        let line = NSMutableAttributedString(string: "")
        if let index {
            let number = String(index + 1) + (suggestion ? "·" : "") + "  "
            line.append(NSAttributedString(string: number, attributes: [
                .font: NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .semibold),
                .foregroundColor: selected ? CandidateColors.onSelected : CandidateColors.hint,
                .baselineOffset: 1.0
            ]))
        }
        line.append(NSAttributedString(string: value, attributes: [
            .font: NSFont.systemFont(ofSize: index == nil ? 13 : large ? 22 : 18, weight: selected ? .semibold : .regular),
            .foregroundColor: selected ? CandidateColors.onSelected :
                (index == nil ? CandidateColors.hint : CandidateColors.ink)
        ]))
        let paragraph = NSMutableParagraphStyle()
        paragraph.alignment = .center
        paragraph.lineBreakMode = .byTruncatingMiddle
        line.addAttribute(.paragraphStyle, value: paragraph, range: NSRange(location: 0, length: line.length))
        text.attributedStringValue = line
        needsDisplay = true
        isHidden = false
        natural = text.fittingSize
        return ceil(natural.width) + 24
    }

    func place(_ rect: NSRect) {
        frame = rect
        let height = ceil(natural.height)
        text.frame = NSRect(x: 6, y: floor((rect.height - height) / 2),
                            width: max(0, rect.width - 12), height: height)
    }

    override func draw(_ dirtyRect: NSRect) {
        let shape = NSBezierPath(roundedRect: bounds.insetBy(dx: 2, dy: 1), xRadius: 10, yRadius: 10)
        if selected || hovering || pressed {
            (selected ? CandidateColors.selected : CandidateColors.hover).setFill()
            shape.fill()
        }
        if selected {
            let rim = NSBezierPath(roundedRect: bounds.insetBy(dx: 2.75, dy: 1.75), xRadius: 9, yRadius: 9)
            NSColor.white.withAlphaComponent(pressed ? 0.8 : 0.17).setStroke()
            rim.lineWidth = 1
            rim.stroke()
        } else if pressed {
            CandidateColors.marker.setStroke()
            shape.lineWidth = 1.5
            shape.stroke()
        }
    }
}

// Direct manipulation stays inside this view. No drag pasteboard or global mouse monitor.
final class CandidateStrip: NSView {
    private var cells = [CandidateCell]()
    private var hovered: Int?
    private var tracking: NSTrackingArea?
    private var gesture = PYAPageGesture()
    private var pageNumber = 1
    private var pages = 0
    private var lastReading = ""
    private var lastPage = 0
    private(set) var slots: [NSRect] = []
    private var editable = false
    private var customized = false
    private var undoable = false
    var large = false
    private var count = 0
    private var action: ((CandidateAction) -> Void)?
    private var pressed: (index: Int, point: NSPoint)?
    private var dragging = false
    private var destination: Int?
    private var revision = 0

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override var mouseDownCanMoveWindow: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? {
        !isHidden && frame.contains(point) ? self : nil
    }
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: .zero, options: [.inVisibleRect, .activeAlways,
                                 .mouseEnteredAndExited, .mouseMoved], owner: self, userInfo: nil)
        addTrackingArea(area)
        tracking = area
    }
    private func hover(_ index: Int?) {
        guard hovered != index else { return }
        if let hovered { cells[hovered].hovering = false }
        hovered = index
        if let index {
            cells[index].hovering = true
            Motion.play(cells[index], "transform.translation.y", from: -1.5, to: 0)
        }
    }
    override func mouseMoved(with event: NSEvent) {
        guard pressed == nil else { return }
        hover(index(at: convert(event.locationInWindow, from: nil)))
    }
    override func mouseEntered(with event: NSEvent) { mouseMoved(with: event) }
    override func mouseExited(with event: NSEvent) { hover(nil) }

    func turn(_ direction: Int) {
        guard pressed == nil, abs(direction) == 1, pageNumber + direction >= 1,
              pageNumber + direction <= pages else { return }
        action?(.page(direction))
    }
    override func scrollWheel(with event: NSEvent) {
        guard pages > 1, pressed == nil else { return }
        let x = event.scrollingDeltaX, y = event.scrollingDeltaY
        let delta = abs(x) > abs(y) ? -x : -y
        let direction = PYAScrollPage(&gesture, delta, event.timestamp,
                                      event.hasPreciseScrollingDeltas ? 1 : 0,
                                      event.phase.contains(.began) ? 1 : 0,
                                      event.momentumPhase.isEmpty ? 0 : 1)
        if direction != 0 { turn(Int(direction)) }
    }
    private func recycle() {
        revision &+= 1
        pressed = nil
        dragging = false
        destination = nil
        hovered = nil
        action = nil
        count = 0
        slots.removeAll(keepingCapacity: true)
        layer?.removeAllAnimations()
        for cell in cells { cell.reset() }
        needsDisplay = true
    }
    func clear() {
        recycle()
        lastReading = ""
        lastPage = 0
        pages = 0
        gesture = PYAPageGesture()
    }

    func configure(_ page: CandidatePage, maxWidth: CGFloat, editable: Bool, customized: Bool,
                   undoable: Bool, action: @escaping (CandidateAction) -> Void) -> CGFloat {
        if !wantsLayer { wantsLayer = true }
        let changedPage = page.reading == lastReading && page.number != lastPage
        let direction: CGFloat = page.number > lastPage ? 1 : -1
        if page.reading != lastReading { gesture = PYAPageGesture() }
        recycle()
        lastReading = page.reading
        lastPage = page.number
        pageNumber = page.number
        pages = page.pages
        self.editable = editable
        self.customized = customized
        self.undoable = undoable
        self.action = action
        count = page.items.count
        var widths = [CGFloat]()
        for i in 0..<max(count, 1) {
            if cells.count <= i {
                let cell = CandidateCell(frame: .zero)
                cells.append(cell)
                addSubview(cell)
            }
            if count == 0 {
                let message = customized ? "右键恢复候选，或继续拼写" : "继续拼写，或按回车输入原文"
                widths.append(cells[i].set(message, at: nil, suggestion: false, chosen: false, large: large))
            } else {
                widths.append(cells[i].set(page.items[i], at: i, suggestion: page.suggestions[i],
                                           chosen: i == page.focus, large: large))
            }
        }
        // Cap outliers only after the shorter choices have their natural width.
        var remaining = maxWidth
        var available = widths.count
        for i in widths.indices.sorted(by: { widths[$0] < widths[$1] }) {
            let cap = floor(remaining / CGFloat(available))
            if widths[i] > cap && count > 0 { cells[i].toolTip = page.items[i] }
            widths[i] = min(widths[i], cap)
            remaining -= widths[i]
            available -= 1
        }
        var x: CGFloat = 0
        for (i, width) in widths.enumerated() {
            let slot = NSRect(x: x, y: 0, width: width, height: bounds.height)
            slots.append(slot)
            cells[i].place(slot)
            x += width
        }
        if changedPage {
            Motion.play(self, "transform.translation.x", from: direction * 5, to: 0, duration: 0.095)
        }
        return x
    }

    private func index(at point: NSPoint) -> Int? {
        guard count > 0, bounds.contains(point) else { return nil }
        return slots.firstIndex { $0.contains(point) }
    }

    // Original hit regions remain fixed while neighbours make room.
    private func previewMove(_ start: Int, to end: Int?, pointer: CGFloat) {
        let changed = end != destination
        destination = end
        let target = end ?? start
        let width = slots[start].width
        for i in slots.indices {
            let cell = cells[i]
            var x = slots[i].minX
            if i == start {
                cell.layer?.zPosition = 1
                x = min(max(0, pointer - width / 2), max(0, bounds.width - width))
            } else if start < i && i <= target { x -= width }
            else if target <= i && i < start { x += width }
            let offset = cell.frame.minX - x
            guard offset != 0 else { continue }
            cell.setFrameOrigin(NSPoint(x: x, y: 0))
            if changed && i != start {
                Motion.play(cell, "transform.translation.x", from: offset, to: 0)
            }
        }
    }
    override func mouseDown(with event: NSEvent) {
        if event.modifierFlags.contains(.control) { rightMouseDown(with: event); return }
        let point = convert(event.locationInWindow, from: nil)
        guard let i = index(at: point) else { return }
        hover(nil)
        pressed = (i, point)
        dragging = false
        destination = nil
        cells[i].pressed = true
        Motion.play(cells[i], "transform.scale", from: 0.96, to: 1, duration: 0.08)
    }
    override func mouseDragged(with event: NSEvent) {
        guard let start = pressed else { return }
        let point = convert(event.locationInWindow, from: nil)
        if hypot(point.x - start.point.x, point.y - start.point.y) >= 4 { dragging = true }
        if dragging && editable { previewMove(start.index, to: index(at: point), pointer: point.x) }
    }
    override func mouseUp(with event: NSEvent) {
        guard let start = pressed else { return }
        let moved = dragging
        pressed = nil
        dragging = false
        destination = nil
        cells[start.index].pressed = false
        for i in slots.indices {
            cells[i].layer?.zPosition = 0
            cells[i].layer?.removeAllAnimations()
            cells[i].setFrameOrigin(slots[i].origin)
        }
        guard let end = index(at: convert(event.locationInWindow, from: nil)) else { return }
        if moved {
            if editable && start.index != end { action?(.edit(start.index, end)) }
        } else if start.index == end { action?(.pick(end)) }
    }

    func contextMenu(at point: NSPoint) -> NSMenu {
        let menu = NSMenu()
        menu.autoenablesItems = false
        func add(_ title: String, _ tag: Int) {
            let item = menu.addItem(withTitle: title, action: #selector(choose(_:)), keyEquivalent: "")
            item.target = self
            item.tag = tag
            item.representedObject = NSNumber(value: revision)
        }
        if !editable {
            menu.addItem(withTitle: "启用个人词库后可编辑", action: nil, keyEquivalent: "").isEnabled = false
            return menu
        }
        if let i = index(at: point) { add("删除此候选", i) }
        if undoable { add("撤销上次操作", -1) }
        if customized { add("恢复此拼音的排序和隐藏项", -2) }
        return menu
    }
    override func rightMouseDown(with event: NSEvent) {
        let menu = contextMenu(at: convert(event.locationInWindow, from: nil))
        if !menu.items.isEmpty { NSMenu.popUpContextMenu(menu, with: event, for: self) }
    }
    @objc private func choose(_ item: NSMenuItem) {
        guard (item.representedObject as? NSNumber)?.intValue == revision, editable else { return }
        switch item.tag {
        case -1: action?(.undo)
        case -2: action?(.edit(0, Int(PYA_RESET_ORDER)))
        default: action?(.edit(item.tag, Int(PYA_HIDE)))
        }
    }
}

private final class PageButton: NSButton {
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
}

final class CandidateWindow: NSObject {
    private let panel = NSPanel(width: 328, height: 82)
    private let strip = CandidateStrip(frame: NSRect(x: 7, y: 7, width: 314, height: 38))
    private lazy var reading = panel.label(font: .systemFont(ofSize: 14, weight: .medium))
    private lazy var status = panel.label(font: .monospacedDigitSystemFont(ofSize: 11, weight: .medium))
    private let previous = PageButton(frame: .zero)
    private let next = PageButton(frame: .zero)
    private var anchor: NSRect?
    private var shown = false
    private var preparing = false

    override init() {
        super.init()
        panel.ignoresMouseEvents = false
        panel.acceptsMouseMovedEvents = true
        panel.becomesKeyOnlyIfNeeded = true
        panel.animationBehavior = .none
        panel.contentView?.addSubview(strip)
        let mark = panel.label(font: .systemFont(ofSize: 17, weight: .bold))
        mark.stringValue = "ā"
        mark.frame = NSRect(x: 15, y: 51, width: 17, height: 24)
        mark.textColor = CandidateColors.marker
        status.alignment = .right
        status.textColor = CandidateColors.hint
        reading.lineBreakMode = .byTruncatingHead
        for button in [previous, next] {
            let back = button === previous
            let label = back ? "上一页（−）" : "下一页（=）"
            button.isBordered = false
            button.title = ""
            button.imagePosition = .imageOnly
            button.image = NSImage(systemSymbolName: back ? "chevron.left" : "chevron.right",
                                   accessibilityDescription: label)?.withSymbolConfiguration(
                                       .init(pointSize: 11, weight: .semibold))
            button.contentTintColor = CandidateColors.hint
            button.refusesFirstResponder = true
            button.toolTip = label
            button.target = self
            button.action = #selector(turn(_:))
            panel.contentView?.addSubview(button)
        }
    }
    @objc private func turn(_ sender: NSButton) { strip.turn(sender === previous ? -1 : 1) }

    func hide() {
        guard shown else { return }
        panel.orderOut(nil)
        shown = false
        anchor = nil
        reading.stringValue = ""
        status.stringValue = ""
        strip.clear()
    }

    var large: Bool {
        get { strip.large }
        set { strip.large = newValue }
    }

    func show(_ page: CandidatePage, caret: NSRect, editable: Bool, customized: Bool, undoable: Bool,
              action: @escaping (CandidateAction) -> Void) {
        let valid = caret != .zero && caret.minX.isFinite && caret.minY.isFinite && caret.height.isFinite
        if valid {
            if let last = anchor, abs(last.minX - caret.minX) < 2, abs(last.minY - caret.minY) < 2,
               abs(last.height - caret.height) < 2 {
                // Ignore fractional cursor movement caused by text layout.
            } else { anchor = caret }
        }
        guard let screen = anchor.flatMap({ point in NSScreen.screens.first { $0.frame.contains(point.origin) } })
                ?? NSScreen.main else { hide(); return }
        let safe = screen.visibleFrame.insetBy(dx: 8, dy: 8)
        // More or larger candidates need room before they are shortened.
        let room = 648 * CGFloat(max(5, page.items.count)) / 5 * (large ? 1.2 : 1)
        let limit = min(room, safe.width)
        let width = strip.configure(page, maxWidth: max(0, limit - 14), editable: editable,
                                    customized: customized, undoable: undoable, action: action)
        var hints = [String]()
        if page.atLimit { hints.append("已达上限") }
        if !page.items.isEmpty && (page.selectingPrefix ||
            page.partial.indices.contains(page.focus) && page.partial[page.focus]) { hints.append("选前段") }
        if undoable { hints.append("右键撤销") }
        let paged = page.pages > 1
        if paged { hints.append("\(page.number) / \(page.pages)") }
        status.stringValue = hints.joined(separator: "   ")
        let controls: CGFloat = paged ? 58 : 15
        let statusWidth = ceil(status.fittingSize.width) + 3
        let line = NSMutableAttributedString(string: page.displayReading, attributes: [
            .font: NSFont.systemFont(ofSize: 14, weight: .medium),
            .foregroundColor: CandidateColors.ink
        ])
        let chosen = page.prefix.utf16.count
        if page.cursor < page.reading.utf8.count {
            line.addAttribute(.foregroundColor, value: CandidateColors.marker,
                              range: NSRange(location: chosen + page.cursor, length: 1))
        } else {
            line.append(NSAttributedString(string: "│", attributes: [
                .font: NSFont.systemFont(ofSize: 13, weight: .medium),
                .foregroundColor: CandidateColors.marker
            ]))
        }
        reading.attributedStringValue = line
        let header = ceil(reading.fittingSize.width) + statusWidth + controls + 48
        let desired = min(limit, max(312, width + 14, header))
        func rect(_ r: NSRect) -> PYACandidateRect {
            PYACandidateRect(x: r.minX, y: r.minY, width: r.width, height: r.height)
        }
        let fit = PYAPlaceCandidates(rect(safe), rect(anchor ?? .zero), desired,
                                     shown ? panel.frame.width : 0, screen.backingScaleFactor)
        let frame = NSRect(x: fit.x, y: fit.y, width: fit.width, height: fit.height)
        previous.isHidden = !paged
        next.isHidden = !paged
        previous.isEnabled = page.number > 1
        next.isEnabled = page.number < page.pages
        previous.frame = NSRect(x: frame.width - 53, y: 49, width: 23, height: 27)
        next.frame = previous.frame.offsetBy(dx: 23, dy: 0)
        status.frame = NSRect(x: frame.width - controls - statusWidth, y: 54, width: statusWidth, height: 17)
        reading.frame = NSRect(x: 36, y: 51, width: max(0, status.frame.minX - 44), height: 22)
        strip.frame.size.width = max(0, frame.width - 14)
        if frame != panel.frame { panel.setFrame(frame, display: false) }
        if !shown && !preparing { panel.orderFrontRegardless(); shown = true }
    }

    /// Draws one sample page off screen. The first window of a process loads
    /// fonts and symbols, which would otherwise delay the first key typed.
    static func prepare() {
        let window = CandidateWindow()
        window.preparing = true
        let items = ["我", "们", "时间", "你好", "拼音"]
        window.show(CandidatePage(reading: "pinyin", cursor: 6, selectingPrefix: false, items: items,
                                  suggestions: items.map { _ in false }, number: 1, pages: 2, atLimit: false),
                    caret: .zero, editable: false, customized: false, undoable: false) { _ in }
        guard let view = window.panel.contentView,
              let image = view.bitmapImageRepForCachingDisplay(in: view.bounds) else { return }
        view.cacheDisplay(in: view.bounds, to: image)
    }
}

final class ModeBadge {
    private let panel = NSPanel(width: 58, height: 38)
    private lazy var label = panel.label(font: .systemFont(ofSize: 16, weight: .semibold))
    private var serial = 0

    func hide() { panel.orderOut(nil) }
    func show(english: Bool, caret: NSRect = .zero) {
        // Beside the text cursor when the host reports a usable position.
        let near = caret != .zero && caret.minX.isFinite && caret.minY.isFinite
            ? NSScreen.screens.first { $0.frame.contains(caret.origin) } : nil
        guard let frame = (near ?? NSScreen.main)?.visibleFrame else { return }
        label.alignment = .center
        label.frame = NSRect(x: 0, y: 8, width: 58, height: 23)
        label.stringValue = english ? "EN" : "中"
        var origin = NSPoint(x: frame.midX - 29, y: frame.minY + 64)
        if near != nil {
            origin = NSPoint(x: min(max(caret.minX, frame.minX + 8), frame.maxX - 66), y: caret.minY - 44)
            if origin.y < frame.minY + 8 { origin.y = min(caret.maxY + 6, frame.maxY - 46) }
        }
        panel.setFrameOrigin(origin)
        panel.orderFrontRegardless()
        serial &+= 1
        let current = serial
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.55) { [weak self] in
            guard let self, self.serial == current else { return }
            self.hide()
        }
    }
}
