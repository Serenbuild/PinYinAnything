import Foundation
import Darwin
import CryptoKit

struct WordRow {
    let key: String
    let text: String
    let manual: Bool
    let pinned: Bool

    // Only decode canonical snapshots already validated by the engine.
    static func list(_ snapshot: Data) -> [WordRow] {
        let lines = String(decoding: snapshot, as: UTF8.self).split(separator: "\n")
        return lines.dropFirst().dropLast().compactMap { line in
            guard !line.hasPrefix("@") else { return nil }
            let f = line.split(separator: "\t")
            guard f.count == 3 || f.count == 4 else { return nil }
            return WordRow(key: String(f[0]), text: String(f[1]), manual: f[2] == "0",
                           pinned: f.count == 4 && f[3] == "1")
        }
    }
}

struct DictionaryChange {
    let before: Data
    let after: Data
}

/// The only file adapter. Read PYA1, PYA2 and PYA3 at the original private path.
enum WordFile {
    static func location(testing: Bool = false) throws -> URL {
        let fs = FileManager.default
        let parent: URL
        if testing {
            parent = fs.temporaryDirectory
        } else {
            parent = try fs.url(for: .applicationSupportDirectory, in: .userDomainMask,
                                appropriateFor: nil, create: true)
        }
        let name = testing ? UUID().uuidString : "PinYinAnything"
        var folder = parent.appendingPathComponent(name, isDirectory: true)
        try fs.createDirectory(at: folder, withIntermediateDirectories: true,
                               attributes: [.posixPermissions: 0o700])
        let attrs = try fs.attributesOfItem(atPath: folder.path)
        guard attrs[.type] as? FileAttributeType == .typeDirectory else {
            throw CocoaError(.fileWriteNoPermission)
        }
        try fs.setAttributes([.posixPermissions: 0o700], ofItemAtPath: folder.path)
        var values = URLResourceValues()
        values.isExcludedFromBackup = true
        try? folder.setResourceValues(values)
        return folder.appendingPathComponent("Personal.v1")
    }

    static func load(_ file: URL, into engine: Engine) -> Bool {
        let attrs: [FileAttributeKey: Any]
        do {
            attrs = try FileManager.default.attributesOfItem(atPath: file.path)
        } catch let error as NSError {
            return error.domain == NSCocoaErrorDomain &&
                (error.code == NSFileReadNoSuchFileError || error.code == NSFileNoSuchFileError)
        }
        guard attrs[.type] as? FileAttributeType == .typeRegular,
              (attrs[.posixPermissions] as? NSNumber)?.intValue == 0o600,
              let size = attrs[.size] as? NSNumber, size.intValue <= Int(PYA_MAX_BYTES),
              let bytes = try? Data(contentsOf: file), !bytes.isEmpty else { return false }
        return engine.restore(bytes)
    }

    static func save(_ bytes: Data, to file: URL) -> Bool {
        guard !bytes.isEmpty, bytes.count <= Int(PYA_MAX_BYTES) + 64 else { return false }
        // Set permissions before the final rename. A failed write or chmod
        // must leave the old destination and the in-memory model untouched.
        let temp = file.deletingLastPathComponent().appendingPathComponent("." + UUID().uuidString)
        do {
            defer { try? FileManager.default.removeItem(at: temp) }
            try bytes.write(to: temp, options: .atomic)
            try FileManager.default.setAttributes([.posixPermissions: 0o600], ofItemAtPath: temp.path)
            return Darwin.rename(temp.path, file.path) == 0
        } catch { return false }
    }

    static func folder(beside file: URL) -> URL? {
        let dir = file.deletingLastPathComponent().appendingPathComponent("Exchange", isDirectory: true)
        let fs = FileManager.default
        do {
            try fs.createDirectory(at: dir, withIntermediateDirectories: true,
                                   attributes: [.posixPermissions: 0o700])
            let attrs = try fs.attributesOfItem(atPath: dir.path)
            guard attrs[.type] as? FileAttributeType == .typeDirectory else { return nil }
            try fs.setAttributes([.posixPermissions: 0o700], ofItemAtPath: dir.path)
            return dir
        } catch { return nil }
    }

    static func backups(beside file: URL) -> [URL] {
        guard let dir = folder(beside: file),
              let items = try? FileManager.default.contentsOfDirectory(
                at: dir, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles]) else { return [] }
        return items.filter { $0.pathExtension == "pya" }.sorted { $0.lastPathComponent > $1.lastPathComponent }
    }

    static let magic = Data("PYA-BACKUP-1\n".utf8)

    static func export(_ bytes: Data, beside file: URL) -> URL? {
        guard let dir = folder(beside: file), !bytes.isEmpty, bytes.count <= Int(PYA_MAX_BYTES) else { return nil }
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier: "en_US_POSIX")
        formatter.dateFormat = "yyyyMMdd-HHmmss"
        let name = "Pinyin-" + formatter.string(from: Date()) + "-" + String(UUID().uuidString.prefix(8)) + ".pya"
        let url = dir.appendingPathComponent(String(name))
        guard !FileManager.default.fileExists(atPath: url.path) else { return nil }
        let archive = magic + Data(SHA256.hash(data: bytes)) + bytes
        return save(archive, to: url) ? url : nil
    }

    static func unpack(_ url: URL, beside file: URL) -> Data? {
        guard let dir = folder(beside: file), url.pathExtension == "pya",
              url.deletingLastPathComponent().standardizedFileURL.path == dir.standardizedFileURL.path else { return nil }
        // Keep both the folder and leaf inside the sandbox. Never follow a
        // symlink or block on a pipe. Bound the read even if the file grows.
        let root = Darwin.open(dir.path, O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW)
        guard root >= 0 else { return nil }
        defer { Darwin.close(root) }
        let fd = PYAOpenArchive(root, url.lastPathComponent)
        guard fd >= 0 else { return nil }
        let handle = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
        defer { try? handle.close() }
        var info = stat()
        let start = magic.count + 32
        let maxSize = Int(PYA_MAX_BYTES) + start
        guard fstat(fd, &info) == 0, (info.st_mode & mode_t(S_IFMT)) == mode_t(S_IFREG),
              info.st_nlink == 1, info.st_size > start, info.st_size <= maxSize,
              let data = try? handle.read(upToCount: maxSize + 1),
              data.count == info.st_size, data.starts(with: magic) else { return nil }
        let bytes = Data(data.dropFirst(start))
        guard Data(SHA256.hash(data: bytes)) == data[magic.count..<start] else { return nil }
        return bytes
    }

    // One independent byte. Do not migrate or rewrite Personal.v1 when
    // toggling pronunciation preferences, even if learning is disabled.
    static func fuzzyFile(beside file: URL) -> URL {
        file.deletingLastPathComponent().appendingPathComponent("Fuzzy.v1")
    }
    static func fuzzy(beside file: URL) -> Bool {
        let url = fuzzyFile(beside: file)
        guard let attrs = try? FileManager.default.attributesOfItem(atPath: url.path),
              attrs[.type] as? FileAttributeType == .typeRegular,
              (attrs[.posixPermissions] as? NSNumber)?.intValue == 0o600,
              (attrs[.size] as? NSNumber)?.intValue == 1 else { return false }
        return (try? Data(contentsOf: url)) == Data([1])
    }
    static func selfTest(_ engine: Engine) -> Bool {
        guard let file = try? location(testing: true) else { return false }
        defer { try? FileManager.default.removeItem(at: file.deletingLastPathComponent()) }
        guard load(file, into: engine), engine.count == 0 else { return false }
        let isolated = PersonalStore(engine, fixture: file)
        guard isolated.edit(PYA_ADD, key: "pr", text: "Pull Request") != nil,
              let url = isolated.exportBackup(), let preview = isolated.preview(url),
              preview.before == preview.after else { return false }
        let fixture = Data("PYA1 1\nshijian\t事件\t2\nEND 1\n".utf8)
        guard save(fixture, to: file), load(file, into: engine),
              engine.snapshot() == fixture, engine.count == 1 else { return false }
        engine.clear()
        engine.enabled = false
        guard let empty = engine.snapshot(), save(empty, to: file) else { return false }
        engine.enabled = true
        return load(file, into: engine) && !engine.enabled && engine.count == 0
    }
}

/// Mutable state stays on the IMK thread. Only immutable snapshots enter the queue.
final class PersonalStore {
    private let engine: Engine
    private(set) var file: URL?
    private let writer = DispatchQueue(label: "com.serenbuild.PinYinAnything.local", qos: .utility)
    private var revision: UInt64 = 0
    private var pending = false
    private(set) var failed = false

    init(_ engine: Engine, fixture: URL? = nil) {
        self.engine = engine
        file = fixture ?? (try? WordFile.location())
        if let file { engine.fuzzy = WordFile.fuzzy(beside: file) }
        guard let file, WordFile.load(file, into: engine) else { fail(); return }
    }
    func setFuzzy(_ on: Bool) -> Bool {
        guard let file, WordFile.save(Data([on ? 1 : 0]), to: WordFile.fuzzyFile(beside: file)) else {
            return false
        }
        engine.fuzzy = on
        return true
    }
    var available: Bool { engine.enabled && !failed }
    var exchangeFolder: URL? {
        guard available, let file else { return nil }
        return WordFile.folder(beside: file)
    }
    var backups: [URL] {
        guard available, let file else { return [] }
        return WordFile.backups(beside: file)
    }
    func exportBackup() -> URL? {
        guard available, let file, let bytes = engine.snapshot() else { return nil }
        return WordFile.export(bytes, beside: file)
    }
    func preview(_ url: URL) -> DictionaryChange? {
        guard available, let file, let before = engine.snapshot(),
              let bytes = WordFile.unpack(url, beside: file), engine.stageArchive(bytes) else { return nil }
        defer { engine.finishEdit(false) }
        guard let after = engine.staged() else { return nil }
        return DictionaryChange(before: before, after: after)
    }
    func replace(_ change: DictionaryChange) -> Bool {
        guard available, engine.snapshot() == change.before, engine.stageArchive(change.after) else { return false }
        return commitStaged() != nil
    }
    func edit(_ action: Int32, key: String = "", text: String = "") -> DictionaryChange? {
        guard available, let before = engine.snapshot(),
              engine.stage(action, key: key, text: text), let after = commitStaged() else { return nil }
        return DictionaryChange(before: before, after: after)
    }
    /// Merge the bundled everyday words. Only the number added is reported.
    func addCommonWords() -> (change: DictionaryChange, count: Int)? {
        guard available, let before = engine.snapshot() else { return nil }
        let count = engine.stageCommon()
        guard count > 0, let after = commitStaged() else { return nil }
        return (DictionaryChange(before: before, after: after), count)
    }
    func editCandidates(_ composition: Composition, from: Int, to: Int) -> DictionaryChange? {
        guard available, let before = engine.snapshot(),
              composition.stageMove(from, to: to, engine: engine),
              let after = commitStaged() else { return nil }
        return DictionaryChange(before: before, after: after)
    }
    private func commitStaged() -> Data? {
        var saved = false
        defer { engine.finishEdit(saved) }
        guard let file, let bytes = engine.staged(),
              writer.sync(execute: { WordFile.save(bytes, to: file) }) else { return nil }
        revision &+= 1
        pending = false
        saved = true
        return bytes
    }
    private func fail() {
        failed = true
        pending = false
        engine.enabled = false
    }
    func schedule() {
        guard !pending, !failed else { return }
        pending = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 1) { [weak self] in self?.flush() }
    }
    func flush() {
        guard pending else { return }
        pending = false
        revision &+= 1
        let ticket = revision
        guard let file, let data = engine.snapshot() else { fail(); return }
        writer.async { [weak self] in
            let ok = WordFile.save(data, to: file)
            DispatchQueue.main.async { [weak self] in
                guard let self, self.revision == ticket else { return }
                if !ok { self.fail() }
            }
        }
    }
    // Drain older writes before applying explicit changes, especially clear.
    func persistNow() {
        pending = false
        revision &+= 1
        if file == nil { file = try? WordFile.location() }
        guard let file, let bytes = engine.snapshot(),
              writer.sync(execute: { WordFile.save(bytes, to: file) }) else { fail(); return }
        failed = false
    }
    func finish() {
        if pending { persistNow() } else { writer.sync {} }
    }
}

/// Only explicit defaults are persisted. No host list, timestamps or automatic writes.
final class AppLanguages {
    private let file: URL?
    private static let header = Data("PYA-L1\n".utf8)
    private static let capacity = 128
    private var rules: [Data: Bool] = [:]
    private(set) var failed = false
    var hasRules: Bool { !rules.isEmpty }

    init(beside dictionary: URL?) {
        file = dictionary?.deletingLastPathComponent().appendingPathComponent("AppLanguages.v1")
        guard let file else { failed = true; return }
        let fd = Darwin.open(file.path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK)
        guard fd >= 0 else { failed = errno != ENOENT; return }
        let handle = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
        defer { try? handle.close() }
        var info = stat()
        let bound = Self.header.count + Self.capacity * 33
        guard fstat(fd, &info) == 0, (info.st_mode & mode_t(S_IFMT)) == mode_t(S_IFREG),
              info.st_nlink == 1, info.st_mode & 0o777 == 0o600,
              info.st_size <= bound, let bytes = try? handle.read(upToCount: bound + 1),
              bytes.count == info.st_size, bytes.starts(with: Self.header),
              (bytes.count - Self.header.count) % 33 == 0 else { failed = true; return }
        var loaded: [Data: Bool] = [:]
        for i in stride(from: Self.header.count, to: bytes.count, by: 33) {
            let key = Data(bytes[i..<(i + 32)])
            let flag = bytes[i + 32]
            guard flag <= 1, loaded[key] == nil else { failed = true; return }
            loaded[key] = flag == 1
        }
        rules = loaded
    }

    static func key(_ id: String?) -> Data? {
        guard let id, (3...255).contains(id.utf8.count), id.contains("."),
              !id.hasPrefix("."), !id.hasSuffix("."), !id.contains(".."),
              id.utf8.allSatisfy({ (65...90).contains($0) || (97...122).contains($0) ||
                                  (48...57).contains($0) || $0 == 45 || $0 == 46 }) else { return nil }
        return Data(SHA256.hash(data: Data(id.lowercased().utf8)))
    }

    func mode(for key: Data?) -> Bool? {
        guard let key else { return nil }
        return rules[key]
    }

    func set(_ english: Bool?, for key: Data) -> Bool {
        guard !failed, key.count == 32 else { return false }
        if rules[key] == english { return true }
        var next = rules
        next[key] = english
        return replace(next)
    }

    func clear() -> Bool { replace([:]) }

    private func replace(_ next: [Data: Bool]) -> Bool {
        guard let file, next.count <= Self.capacity else { return false }
        var bytes = Self.header
        for key in next.keys.sorted(by: { $0.lexicographicallyPrecedes($1) }) {
            bytes.append(key)
            bytes.append(next[key] == true ? 1 : 0)
        }
        guard WordFile.save(bytes, to: file) else { return false }
        rules = next
        failed = false
        return true
    }
}
