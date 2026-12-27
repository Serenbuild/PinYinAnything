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
        switch CommandLine.arguments.last {
        case "learn":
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
        default: exit(4)
        }
    }
}
