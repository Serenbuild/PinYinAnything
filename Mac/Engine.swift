import Foundation

/// The engine outlives individual clients. No C string escapes a bridge call.
final class Engine {
    fileprivate let handle: OpaquePointer
    init?(dictionary: String) {
        guard let pointer = dictionary.withCString({ pya_create($0) }) else { return nil }
        handle = pointer
    }
    deinit { pya_destroy(handle) }
    var fuzzy = false { didSet { pya_set_fuzzy(handle, fuzzy) } }
    /// Candidates per page, from 5 to 9.
    var width = 5 { didSet { pya_set_page(handle, Int32(width)) } }
    /// ASCII instead of Chinese punctuation.
    var plain = false { didSet { pya_set_plain(handle, plain) } }
    /// ; and ' for the second and third candidate, and extra paging keys.
    func setKeys(quick: Bool, paging: Int) { pya_set_keys(handle, quick, Int32(paging)) }
    struct CellList { let title: String; let count: Int }
    var cellLists: [CellList] {
        (0..<pya_cell_lists(handle)).compactMap { index in
            pya_cell_title(handle, index).map { CellList(title: String(cString: $0), count: Int(pya_cell_words(handle, index))) }
        }
    }
    /// What to store after adding a file or removing a list.
    func stageCells(_ file: Data) -> Data? {
        file.withUnsafeBytes { ptr in
            pya_stage_cells(handle, ptr.bindMemory(to: UInt8.self).baseAddress, ptr.count, nil)
                .map { Data(bytes: $0, count: strlen($0)) }
        }
    }
    func stageCells(removing title: String) -> Data? {
        pya_stage_cells(handle, nil, 0, title).map { Data(bytes: $0, count: strlen($0)) }
    }
    func finishCells(_ commit: Bool) { pya_finish_cells(handle, commit) }
    func restoreCells(_ data: Data) -> Bool {
        data.withUnsafeBytes { pya_restore_cells(handle, $0.bindMemory(to: UInt8.self).baseAddress, $0.count) }
    }
    var paused: Bool { pya_paused(handle) }
    func stage(_ action: Int32, key: String, text: String) -> Bool {
        guard !key.utf8.contains(0), !text.utf8.contains(0) else { return false }
        return pya_stage_edit(handle, action, key, text)
    }
    func stageArchive(_ bytes: Data) -> Bool {
        bytes.withUnsafeBytes { ptr in
            pya_stage_import(handle, ptr.bindMemory(to: UInt8.self).baseAddress, ptr.count)
        }
    }
    func staged() -> Data? {
        guard let bytes = pya_staged_snapshot(handle) else { return nil }
        return Data(bytes: bytes, count: strlen(bytes))
    }
    func stageCommon() -> Int { Int(pya_stage_common(handle)) }
    func finishEdit(_ commit: Bool) { pya_finish_edit(handle, commit) }
    var count: Int { Int(pya_size(handle)) }
    var enabled: Bool {
        get { pya_enabled(handle) }
        set { pya_enable(handle, newValue) }
    }
    func clear() { pya_clear(handle) }
    func snapshot() -> Data? {
        guard let bytes = pya_snapshot(handle) else { return nil }
        return Data(bytes: bytes, count: strlen(bytes))
    }
    func restore(_ data: Data) -> Bool {
        data.withUnsafeBytes { buffer in
            pya_restore(handle, buffer.bindMemory(to: UInt8.self).baseAddress, buffer.count)
        }
    }
}

struct CandidatePage {
    let reading: String
    let cursor: Int
    let selectingPrefix: Bool
    var displayReading: String {
        guard cursor < reading.count else { return prefix + reading }
        return prefix + String(reading.prefix(cursor)) + "│" + String(reading.dropFirst(cursor))
    }
    let items: [String]
    let suggestions: [Bool]
    let number: Int
    let pages: Int
    let atLimit: Bool
    // Text already chosen for the front, still editable with Backspace.
    var prefix = ""
    // The highlighted candidate, and those that use only the front of the spelling.
    var focus = 0
    var partial = [Bool]()
}

final class Composition {
    private let handle = pya_session()
    deinit { pya_release(handle) }
    func reset() { pya_reset(handle) }
    /// Reset for another client or document.
    func restart() { pya_restart(handle) }
    func cancelShift() { pya_cancel_shift(handle) }
    func shift(_ key: UInt16, down: Bool, other: Bool, time: Double) -> Bool {
        pya_shift(handle, Int32(key), down, other, time)
    }
    var active: Bool {
        guard let raw = pya_raw(handle) else { return false }
        return raw.pointee != 0
    }
    func press(_ key: UInt8, engine: Engine) -> Bool {
        pya_press(handle, engine.handle, key)
    }
    func pick(_ index: Int, engine: Engine) -> Bool {
        pya_pick(handle, engine.handle, Int32(index))
    }
    func customized(_ engine: Engine) -> Bool {
        pya_customized(handle, engine.handle)
    }
    func stageMove(_ source: Int, to destination: Int, engine: Engine) -> Bool {
        pya_stage_candidate(handle, engine.handle, Int32(source), Int32(destination))
    }
    func refresh(_ engine: Engine) -> Bool {
        pya_refresh(handle, engine.handle)
    }
    var output: String? {
        guard let text = pya_commit(handle), text.pointee != 0 else { return nil }
        return String(cString: text)
    }
    private var prefix: String { pya_prefix(handle).map { String(cString: $0) } ?? "" }
    /// What a focus change or a mode switch should leave in the document.
    var pending: String? {
        guard active, let raw = pya_raw(handle) else { return nil }
        return prefix + String(cString: raw)
    }
    var learnable: Bool { pya_learnable(handle) }
    func confirm(_ engine: Engine, caret: Int64, time: Double) -> Bool {
        pya_confirm(handle, engine.handle, caret, time)
    }
    var page: CandidatePage? {
        guard let raw = pya_raw(handle), raw.pointee != 0 else { return nil }
        let offset = Int(pya_offset(handle))
        let width = Int(pya_page_size(handle))
        let count = Int(pya_count(handle))
        var items = [String]()
        var hints = [Bool]()
        var partial = [Bool]()
        for index in offset..<min(offset + width, count) {
            if let value = pya_candidate(handle, Int32(index)) {
                items.append(String(cString: value))
                hints.append(pya_suggested(handle, Int32(index)))
                partial.append(pya_partial(handle, Int32(index)))
            }
        }
        return CandidatePage(reading: String(cString: raw), cursor: Int(pya_cursor(handle)),
                             selectingPrefix: Int(pya_selection_length(handle)) < strlen(raw),
                             items: items, suggestions: hints,
                             number: 1 + offset / width, pages: (count + width - 1) / width,
                             atLimit: pya_at_limit(handle), prefix: prefix,
                             focus: Int(pya_focus(handle)), partial: partial)
    }
}
