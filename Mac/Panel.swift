import AppKit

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
    static let paper = pair(0xFFFFFF, 0x201E22)
    static let ink = pair(0x201D21, 0xFFFCFD)
    static let hint = pair(0x524850, 0xD0C6CC)
    static let selected = rgb(0xA70D40)
    static let onSelected = rgb(0xFFFFFF)
    static let marker = pair(0xA70D40, 0xFF95B1)
}

private final class CandidateSurface: NSView {
    override func draw(_ dirtyRect: NSRect) {
        CandidateColors.paper.setFill()
        NSBezierPath(roundedRect: bounds, xRadius: 12, yRadius: 12).fill()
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
    case pick(Int)
    case edit(Int, Int)
    case undo
}

// Direct manipulation stays inside this view. No drag pasteboard or global mouse monitor.
final class CandidateStrip: NSView {
    private var labels: [NSTextField] = []
    private(set) var slots: [NSRect] = []
    private var editable = false
    private var customized = false
    private var undoable = false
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

    func clear() {
        revision &+= 1
        pressed = nil
        dragging = false
        destination = nil
        action = nil
        count = 0
        slots.removeAll()
        needsDisplay = true
        for label in labels {
            label.stringValue = ""
            label.toolTip = nil
            label.isHidden = true
        }
    }

    func configure(_ page: CandidatePage, maxWidth: CGFloat, editable: Bool, customized: Bool,
                   undoable: Bool, action: @escaping (CandidateAction) -> Void) -> CGFloat {
        clear()
        self.editable = editable
        self.customized = customized
        self.undoable = undoable
        self.action = action
        count = page.items.count
        var widths = [CGFloat]()
        for i in 0..<max(count, 1) {
            if labels.count <= i {
                let label = NSTextField(labelWithString: "")
                label.maximumNumberOfLines = 1
                label.lineBreakMode = .byTruncatingMiddle
                label.alignment = .center
                labels.append(label)
                addSubview(label)
            }
            let label = labels[i]
            label.isHidden = false
            if count == 0 {
                label.stringValue = customized ? "右键恢复候选，或继续拼写" : "继续拼写，或按回车输入原文"
                label.font = .systemFont(ofSize: 14)
                label.textColor = CandidateColors.hint
            } else {
                let marker = page.suggestions[i] ? "·" : " "
                label.stringValue = "\(i + 1)\(marker) \(page.items[i])"
                label.font = .systemFont(ofSize: 17, weight: i == 0 ? .semibold : .regular)
                label.textColor = i == 0 ? CandidateColors.onSelected : CandidateColors.ink
            }
            widths.append(ceil(label.fittingSize.width) + 18)
        }
        // Distribute available space without letting one long phrase starve its neighbours.
        var remaining = maxWidth
        var available = widths.count
        for i in widths.indices.sorted(by: { widths[$0] < widths[$1] }) {
            let cap = floor(remaining / CGFloat(available))
            if widths[i] > cap && count > 0 { labels[i].toolTip = page.items[i] }
            widths[i] = min(widths[i], cap)
            remaining -= widths[i]
            available -= 1
        }
        var x: CGFloat = 0
        for (i, width) in widths.enumerated() {
            let slot = NSRect(x: x, y: 0, width: width, height: 34)
            slots.append(slot)
            labels[i].frame = slot.insetBy(dx: 4, dy: 5)
            x += width
        }
        needsDisplay = true
        return x
    }

    private func index(at point: NSPoint) -> Int? {
        guard count > 0, bounds.contains(point) else { return nil }
        return slots.firstIndex { $0.contains(point) }
    }

    override func draw(_ dirtyRect: NSRect) {
        super.draw(dirtyRect)
        if count > 0, let first = slots.first {
            CandidateColors.selected.setFill()
            NSBezierPath(roundedRect: first.insetBy(dx: 1, dy: 1), xRadius: 7, yRadius: 7).fill()
        }
        guard let start = pressed?.index else { return }
        let tint = CandidateColors.marker
        (start == 0 ? CandidateColors.onSelected : tint).setStroke()
        let outline = NSBezierPath(roundedRect: slots[start].insetBy(dx: 2, dy: 2), xRadius: 6, yRadius: 6)
        outline.lineWidth = 1.5
        outline.stroke()
        guard dragging, editable, let end = destination, start != end else { return }
        let slot = slots[end]
        let x = end < start ? slot.minX : slot.maxX - 2
        tint.setFill()
        NSBezierPath(roundedRect: NSRect(x: x, y: 4, width: 2, height: 26), xRadius: 1, yRadius: 1).fill()
    }

    override func mouseDown(with event: NSEvent) {
        if event.modifierFlags.contains(.control) { rightMouseDown(with: event); return }
        let point = convert(event.locationInWindow, from: nil)
        guard let index = index(at: point) else { return }
        pressed = (index, point)
        dragging = false
        destination = nil
        needsDisplay = true
    }
    override func mouseDragged(with event: NSEvent) {
        guard let start = pressed else { return }
        let point = convert(event.locationInWindow, from: nil)
        if hypot(point.x - start.point.x, point.y - start.point.y) >= 4 { dragging = true }
        destination = index(at: point)
        needsDisplay = true
    }
    override func mouseUp(with event: NSEvent) {
        guard let start = pressed else { return }
        let moved = dragging
        pressed = nil
        dragging = false
        destination = nil
        needsDisplay = true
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

final class CandidateWindow {
    private let panel = NSPanel(width: 330, height: 72)
    private lazy var reading = panel.label(font: .monospacedSystemFont(ofSize: 13, weight: .medium))
    private let strip = CandidateStrip(frame: .zero)

    init() {
        panel.ignoresMouseEvents = false
        panel.becomesKeyOnlyIfNeeded = true
        panel.contentView?.addSubview(strip)
    }

    func hide() {
        panel.orderOut(nil)
        reading.stringValue = ""
        strip.clear()
    }

    func show(_ page: CandidatePage, caret: NSRect, editable: Bool, customized: Bool, undoable: Bool,
              action: @escaping (CandidateAction) -> Void) {
        guard let screen = NSScreen.screens.first(where: { $0.frame.contains(caret.origin) })
                ?? NSScreen.main else { hide(); return }
        let bounds = screen.visibleFrame.insetBy(dx: 8, dy: 8)
        var hint = ""
        if page.atLimit { hint = "   已达上限" }
        else if page.pages > 1 { hint = "   \(page.number) / \(page.pages)   −  =" }
        if page.selectingPrefix && !page.items.isEmpty { hint += "   选前段" }
        if undoable { hint += "   右键撤销" }
        reading.stringValue = page.displayReading + hint
        reading.textColor = CandidateColors.hint
        let lineWidth = strip.configure(page, maxWidth: bounds.width - 16, editable: editable,
                                        customized: customized, undoable: undoable, action: action)
        let width = min(bounds.width, max(290, lineWidth + 16, reading.fittingSize.width + 30))
        let height: CGFloat = 72
        reading.frame = NSRect(x: 15, y: 42, width: width - 30, height: 20)
        strip.frame = NSRect(x: 8, y: 5, width: width - 16, height: 34)
        var x = caret.minX
        var y = caret.minY - height - 6
        if caret == .zero || !x.isFinite || !y.isFinite {
            x = bounds.midX - width / 2
            y = bounds.minY + 64
        } else if y < bounds.minY { y = caret.maxY + 6 }
        let originX = max(bounds.minX, min(x, bounds.maxX - width))
        let originY = max(bounds.minY, min(y, bounds.maxY - height))
        panel.setFrame(NSRect(x: originX, y: originY, width: width, height: height), display: true)
        panel.orderFrontRegardless()
    }
}

final class ModeBadge {
    private let panel = NSPanel(width: 58, height: 38)
    private lazy var label = panel.label(font: .systemFont(ofSize: 16, weight: .semibold))
    private var serial = 0

    func hide() { panel.orderOut(nil) }
    func show(english: Bool) {
        guard let frame = NSScreen.main?.visibleFrame else { return }
        label.alignment = .center
        label.frame = NSRect(x: 0, y: 8, width: 58, height: 23)
        label.stringValue = english ? "EN" : "中"
        panel.setFrameOrigin(NSPoint(x: frame.midX - 29, y: frame.minY + 64))
        panel.orderFrontRegardless()
        serial &+= 1
        let current = serial
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.55) { [weak self] in
            guard let self, self.serial == current else { return }
            self.hide()
        }
    }
}
