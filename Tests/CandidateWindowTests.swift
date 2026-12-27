import AppKit

// Local AppKit events only. No activation, system event injection or keyboard monitoring.
@MainActor
func testStrip(_ page: CandidatePage) {
    _ = NSApplication.shared
    let panel = NSPanel(width: 350, height: 72)
    panel.ignoresMouseEvents = false
    let row = CandidateStrip(frame: NSRect(x: 8, y: 5, width: 330, height: 34))
    panel.contentView!.addSubview(row)
    var actions = [CandidateAction]()
    func configure(_ page: CandidatePage, editable: Bool = true) {
        let width = row.configure(page, maxWidth: 330, editable: editable, customized: true,
                                  undoable: true) { actions.append($0) }
        precondition(width <= 330 && width > 0)
    }
    configure(page)
    func center(_ i: Int) -> NSPoint {
        NSPoint(x: row.slots[i].midX, y: row.slots[i].midY)
    }
    func event(_ kind: NSEvent.EventType, _ index: Int) -> NSEvent {
        let p = index < 0 ? NSPoint(x: -50, y: -50) : center(index)
        return NSEvent.mouseEvent(with: kind, location: row.convert(p, to: nil), modifierFlags: [],
                                  timestamp: 1, windowNumber: panel.windowNumber, context: nil,
                                  eventNumber: 1, clickCount: 1, pressure: 1)!
    }
    let point = row.convert(center(1), to: panel.contentView)
    precondition(panel.contentView!.hitTest(point) === row)
    row.mouseDown(with: event(.leftMouseDown, 1))
    row.mouseUp(with: event(.leftMouseUp, 1))
    row.mouseDown(with: event(.leftMouseDown, 1))
    row.mouseDragged(with: event(.leftMouseDragged, 0))
    row.mouseUp(with: event(.leftMouseUp, 0))
    row.mouseDown(with: event(.leftMouseDown, 1))
    row.mouseDragged(with: event(.leftMouseDragged, 0))
    row.mouseUp(with: event(.leftMouseUp, -1))
    precondition(actions == [.pick(1), .edit(1, 0)])
    let menu = row.contextMenu(at: center(1))
    precondition(menu.numberOfItems == 3)
    for index in 0..<3 { menu.performActionForItem(at: index) }
    precondition(actions.suffix(3) == [.edit(1, Int(PYA_HIDE)), .undo, .edit(0, Int(PYA_RESET_ORDER))])
    row.mouseDown(with: event(.leftMouseDown, 0))
    configure(page)
    menu.performActionForItem(at: 0)
    row.mouseUp(with: event(.leftMouseUp, 0))
    configure(page, editable: false)
    row.mouseDown(with: event(.leftMouseDown, 0))
    row.mouseDragged(with: event(.leftMouseDragged, 1))
    row.mouseUp(with: event(.leftMouseUp, 1))
    precondition(actions.count == 5 && !row.contextMenu(at: center(1)).items[0].isEnabled)
    let long = CandidatePage(reading: "a", cursor: 1, selectingPrefix: false,
                             items: [String(repeating: "测", count: 70), "字", "词", "试", "验"],
                             suggestions: Array(repeating: false, count: 5), number: 1, pages: 1, atLimit: false)
    configure(long)
    precondition(row.slots.count == 5 && row.slots.allSatisfy { $0.width > 0 && $0.maxX <= 330 })
    let paged = CandidatePage(reading: "shi", cursor: 3, selectingPrefix: false,
                              items: page.items, suggestions: page.suggestions, number: 2, pages: 3, atLimit: false)
    configure(paged)
    let cellCount = row.subviews.count
    row.turn(-1)
    row.turn(1)
    precondition(actions.suffix(2) == [.page(-1), .page(1)])
    configure(long)
    row.turn(1)
    row.turn(-1)
    precondition(actions.count == 7 && cellCount == row.subviews.count)
    row.clear()
    precondition(row.slots.isEmpty && row.subviews.allSatisfy { $0.isHidden })
    print("AppKit candidate hit testing, click, drag, cancellation, context actions and stale menu checks passed")
}
