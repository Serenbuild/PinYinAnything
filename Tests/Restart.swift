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
            type("shijian")
            precondition(session.page?.items.first == "事件" && engine.count == 1)
            engine.clear()
            save()
        case "cleared":
            type("shijian")
            precondition(session.page?.items.first == "时间" && engine.count == 0)
            session.reset()
            type("weixiao2")
            precondition(session.output == "😊" && !session.learnable)
            session.reset()
            type("llm ")
            precondition(session.output == "LLM")
            precondition(!session.shift(56, down: true, other: false, time: 1))
            precondition(session.shift(56, down: false, other: false, time: 1.1))
        default: exit(4)
        }
    }
}
