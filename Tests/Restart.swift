import Foundation

@main
struct RestartTest {
    static func main() throws {
        umask(0o077)
        let directory = URL(fileURLWithPath: FileManager.default.currentDirectoryPath)
        let url = directory.appendingPathComponent("fixture.v1")
        guard let engine = Engine(dictionary: "Data") else { exit(1) }
        let session = Composition()
        func type(_ keys: String) {
            for key in keys.utf8 { precondition(session.press(key, engine: engine)) }
        }
        func save() {
            guard let bytes = engine.snapshot(), WordFile.save(bytes, to: url) else { exit(2) }
        }
        guard WordFile.load(url, into: engine) else { exit(3) }
        let languages = AppLanguages(beside: url)
        let settings = directory.appendingPathComponent("AppLanguages.v1")
        let terminal = AppLanguages.key("example.Terminal")!
        let chat = AppLanguages.key("example.Chat")!
        switch CommandLine.arguments.last {
        case "learn":
            precondition(!languages.hasRules && !languages.failed)
            precondition(languages.mode(for: chat) == nil && languages.mode(for: nil) == nil)
            precondition(AppLanguages.key("../bad") == nil && AppLanguages.key(nil) == nil)
            precondition(!FileManager.default.fileExists(atPath: settings.path))
            precondition(languages.set(true, for: terminal) && languages.set(false, for: chat))
            let stored = try Data(contentsOf: settings)
            precondition(stored.range(of: Data("example".utf8)) == nil)
            precondition(stored.count == 7 + 2 * 33)
            precondition(!WordFile.fuzzy(beside: url))
            precondition(WordFile.save(Data([1]), to: WordFile.fuzzyFile(beside: url)))
            precondition(engine.count == 0)
            for n in 0..<2 {
                type("shijian")
                precondition(session.page?.items.first == "时间")
                type("2")
                precondition(session.output == "事件")
                precondition(session.confirm(engine, caret: -1, time: Double(n)) == (n == 1))
            }
            save()
            let bytes = try Data(contentsOf: url)
            precondition(bytes == Data("PYA1 1\nshijian\t事件\t2\nEND 1\n".utf8))
        case "reload":
            precondition(languages.mode(for: AppLanguages.key("example.terminal")) == true)
            precondition(languages.mode(for: chat) == false)
            precondition(languages.mode(for: AppLanguages.key("other.App")) == nil)
            precondition(languages.set(nil, for: terminal))
            type("yongapidiaoyong ")
            precondition(session.output == "用 API 调用" && !session.learnable)
            type("yong'MySDK2'diaoyong ")
            precondition(session.output == "用 MySDK2 调用" && !session.learnable)
            engine.fuzzy = WordFile.fuzzy(beside: url)
            precondition(engine.fuzzy)
            type("lanjin")
            precondition(session.page?.items.contains("南京") == true)
            session.reset()
            engine.fuzzy = false
            precondition(WordFile.save(Data([0]), to: WordFile.fuzzyFile(beside: url)))
            type("shijian")
            precondition(session.page?.items.first == "事件" && engine.count == 1)
            engine.clear()
            save()
        case "cleared":
            precondition(languages.mode(for: terminal) == nil && languages.mode(for: chat) == false)
            precondition(languages.clear() && !languages.hasRules)
            precondition(!WordFile.fuzzy(beside: url))
            type("mingtianshangwujiudiankaihui ")
            precondition(session.output == "明天上午九点开会")
            type("nihoa")
            precondition(session.page?.suggestions.first == true)
            type(" ")
            precondition(session.output == "你好" && !session.learnable)
            type("xqpingshen ")
            precondition(session.output == "需求评审" && !session.learnable)
            type("shijian")
            precondition(session.page?.items.first == "时间" && engine.count == 0)
            session.reset()
            type("weixiao2")
            precondition(session.output == "😊" && !session.learnable)
            session.reset()
            type("llm ")
            precondition(session.output == "LLM")
            session.reset()
            type("nihaoshijie")
            for _ in 0..<6 { precondition(session.press(UInt8(PYA_KEY_LEFT), engine: engine)) }
            precondition(session.page?.displayReading == "nihao│shijie")
            precondition(session.page?.selectingPrefix == true)
            type(" ")
            precondition(session.output == "你好" && session.page?.reading == "shijie")
            type(" ")
            precondition(session.output == "世界" && !session.active)
            type("niho")
            precondition(session.press(UInt8(PYA_KEY_LEFT), engine: engine))
            type("a ")
            precondition(session.output == "你好")
            type("github.")
            precondition(session.output == "github." && !session.learnable)
            for key in "com".utf8 { precondition(!session.press(key, engine: engine)) }
            session.reset()
            precondition(!session.shift(56, down: true, other: false, time: 1))
            precondition(session.shift(56, down: false, other: false, time: 1.1))
        case "manage":
            precondition(!languages.hasRules && !languages.failed)
            precondition(WordFile.save(Data([0, 1]), to: settings))
            let broken = AppLanguages(beside: url)
            precondition(broken.failed && !broken.set(true, for: chat))
            let unchangedSettings = try Data(contentsOf: settings)
            precondition(unchangedSettings == Data([0, 1]) && broken.clear())
            let store = PersonalStore(engine, fixture: url)
            precondition(store.available)
            type("shijian2")
            _ = session.confirm(engine, caret: -1, time: 1)
            type("shijian2")
            precondition(session.confirm(engine, caret: -1, time: 2))
            store.schedule()
            store.flush()
            precondition(store.edit(PYA_PIN, key: "shijian", text: "事件") != nil)
            precondition(store.edit(PYA_ADD, key: "pr", text: "Pull Request") != nil)
            precondition(store.edit(PYA_ADD, key: "xt", text: "XTASTE") != nil)
            precondition(store.edit(PYA_ADD, key: "bad", text: "a\u{0}b") == nil)
            let rows = WordRow.list(engine.snapshot()!)
            precondition(rows.count == 3 && rows.allSatisfy { $0.pinned })
            precondition(rows.filter { $0.manual }.count == 2)
            guard let backup = store.exportBackup() else { exit(5) }
            precondition(store.backups.map { $0.path } == [backup.path])
            precondition(store.edit(PYA_FORGET, key: "shijian", text: "事件") != nil)
            precondition(store.edit(PYA_PAUSE) != nil && engine.paused)
            store.finish()
        case "verify":
            let store = PersonalStore(engine, fixture: url)
            precondition(engine.count == 2 && engine.paused)
            type("shijian ")
            precondition(session.output == "时间" && !session.learnable)
            type("pr ")
            precondition(session.output == "Pull Request" && !session.learnable)
            guard let backup = store.backups.first, let preview = store.preview(backup) else { exit(6) }
            precondition(engine.count == 2 && WordRow.list(preview.after).count == 3)
            let original = try Data(contentsOf: url)
            let bad = backup.deletingLastPathComponent().appendingPathComponent("Corrupt.pya")
            var bytes = try Data(contentsOf: backup)
            bytes[bytes.count - 3] ^= 1
            try bytes.write(to: bad)
            precondition(store.preview(bad) == nil)
            try FileManager.default.removeItem(at: bad)
            try FileManager.default.createSymbolicLink(at: bad, withDestinationURL: backup)
            precondition(store.preview(bad) == nil)
            let unchanged = try Data(contentsOf: url)
            precondition(engine.snapshot() == original && unchanged == original)
            guard let edit = store.edit(PYA_FORGET, key: "xt", text: "XTASTE") else { exit(7) }
            precondition(!store.replace(preview))
            precondition(store.replace(DictionaryChange(before: edit.after, after: edit.before)))
            precondition(store.replace(preview) && engine.count == 3 && engine.paused)
            type("shijian ")
            precondition(session.output == "事件" && !session.learnable)
            engine.enabled = false
            precondition(store.exportBackup() == nil && store.preview(backup) == nil)
            engine.enabled = true
            store.finish()
        case "rollback":
            precondition(!languages.failed && languages.set(true, for: terminal))
            try FileManager.default.removeItem(at: settings)
            try FileManager.default.createDirectory(at: settings, withIntermediateDirectories: false)
            precondition(!languages.set(false, for: terminal) && languages.mode(for: terminal) == true)
            let store = PersonalStore(engine, fixture: url)
            precondition(engine.count == 3 && engine.paused)
            let old = engine.snapshot()
            let safe = directory.appendingPathComponent("saved.fixture")
            try FileManager.default.moveItem(at: url, to: safe)
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: false)
            precondition(store.edit(PYA_FORGET, key: "xt", text: "XTASTE") == nil)
            precondition(engine.snapshot() == old)
            try FileManager.default.removeItem(at: url)
            try FileManager.default.moveItem(at: safe, to: url)
            precondition(store.edit(PYA_UNPIN, key: "shijian", text: "事件") != nil)
            precondition(store.edit(PYA_PAUSE) != nil && !engine.paused)
            store.finish()
        default: exit(4)
        }
    }
}
