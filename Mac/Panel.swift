import AppKit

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
        let box = NSVisualEffectView(frame: frame)
        box.material = .popover
        box.state = .active
        box.wantsLayer = true
        box.layer?.cornerRadius = 12
        box.layer?.masksToBounds = true
        contentView = box
    }

    func label(font: NSFont) -> NSTextField {
        let label = NSTextField(labelWithString: "")
        label.font = font
        label.maximumNumberOfLines = 1
        label.lineBreakMode = .byTruncatingMiddle
        contentView?.addSubview(label)
        return label
    }
}

final class CandidateWindow {
    private let panel = NSPanel(width: 330, height: 72)
    private lazy var reading = panel.label(font: .monospacedSystemFont(ofSize: 13, weight: .medium))
    private lazy var row = panel.label(font: .systemFont(ofSize: 17))

    func hide() {
        panel.orderOut(nil)
        reading.stringValue = ""
        row.stringValue = ""
    }

    func show(_ page: CandidatePage, caret: NSRect) {
        guard let screen = NSScreen.screens.first(where: { $0.frame.contains(caret.origin) })
                ?? NSScreen.main else { return }
        let bounds = screen.visibleFrame.insetBy(dx: 8, dy: 8)
        var hint = ""
        if page.atLimit { hint = "   已达上限" }
        else if page.pages > 1 { hint = "   \(page.number) / \(page.pages)   −  =" }
        if page.selectingPrefix && !page.items.isEmpty { hint += "   选前段" }
        reading.stringValue = page.displayReading + hint
        reading.textColor = .secondaryLabelColor
        let line = NSMutableAttributedString(string: "")
        for (index, word) in page.items.enumerated() {
            let prefix = index == 0 ? "" : "    "
            let marker = page.suggestions[index] ? "·" : " "
            let text = "\(prefix)\(index + 1)\(marker) \(word)"
            let font = NSFont.systemFont(ofSize: 17, weight: index == 0 ? .semibold : .regular)
            let color = index == 0 ? NSColor.controlAccentColor : NSColor.labelColor
            line.append(NSAttributedString(string: text, attributes: [.font: font, .foregroundColor: color]))
        }
        if line.length == 0 {
            line.append(NSAttributedString(string: "继续拼写，或按回车输入原文", attributes: [
                .font: NSFont.systemFont(ofSize: 14), .foregroundColor: NSColor.secondaryLabelColor
            ]))
        }
        row.attributedStringValue = line
        let contentWidth = max(line.size().width, reading.fittingSize.width)
        let width = min(bounds.width, max(290, contentWidth + 38))
        let height: CGFloat = 72
        reading.frame = NSRect(x: 15, y: 42, width: width - 30, height: 20)
        row.frame = NSRect(x: 15, y: 9, width: width - 30, height: 26)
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
