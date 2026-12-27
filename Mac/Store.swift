import Foundation

/// The only adapter allowed to persist personal data. Preserve the v1 file
/// format, path and POSIX permissions so a 0.2 installation can be upgraded.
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
              let size = attrs[.size] as? NSNumber, size.intValue <= 131072,
              let bytes = try? Data(contentsOf: file), !bytes.isEmpty else { return false }
        return engine.restore(bytes)
    }

    static func save(_ bytes: Data, to file: URL) -> Bool {
        guard !bytes.isEmpty, bytes.count <= 131072 else { return false }
        do {
            try bytes.write(to: file, options: .atomic)
            try FileManager.default.setAttributes([.posixPermissions: 0o600], ofItemAtPath: file.path)
            return true
        } catch { return false }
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
    private var file: URL?
    private let writer = DispatchQueue(label: "com.serenbuild.PinYinAnything.local", qos: .utility)
    private var revision: UInt64 = 0
    private var pending = false
    private(set) var failed = false

    init(_ engine: Engine) {
        self.engine = engine
        file = try? WordFile.location()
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
