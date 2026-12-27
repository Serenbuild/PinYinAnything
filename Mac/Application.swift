import AppKit
import InputMethodKit

final class Runtime {
    static var shared: Runtime?
    let engine: Engine
    let store: PersonalStore
    let languages: AppLanguages
    var english = false
    var dictionaryPanel: DictionaryPanel?
    init(_ engine: Engine) {
        self.engine = engine
        store = PersonalStore(engine)
        languages = AppLanguages(beside: store.file)
    }
}

@main
struct Application {
    @MainActor static func main() {
        umask(0o077)
        let bundle = Bundle.main
        guard let path = bundle.resourcePath, let engine = Engine(dictionary: path),
              let controller = bundle.infoDictionary?["InputMethodServerControllerClass"] as? String,
              NSClassFromString(controller) == InputController.self else { exit(2) }
        if Array(CommandLine.arguments.dropFirst()) == ["--self-test"] {
            let session = Composition()
            for byte in "nihao ".utf8 {
                guard session.press(byte, engine: engine) else { exit(3) }
            }
            guard session.output == "你好", WordFile.selfTest(engine) else { exit(4) }
            return
        }
        let app = NSApplication.shared
        let directory = bundle.bundleURL.deletingLastPathComponent().path
        if directory.hasSuffix("/Applications") || directory.hasPrefix("/Volumes/") ||
            directory.contains("/AppTranslocation/") {
            app.setActivationPolicy(.accessory)
            let notice = NSAlert()
            notice.messageText = "请先安装到「输入法」文件夹"
            notice.informativeText = "在访达按 ⇧⌘G，输入 ~/Library/Input Methods/，将 PinYinAnything.app 放入这个文件夹。\n\n保存工作并退出登录，再登录后到系统设置 → 键盘 → 输入法 → 编辑 → ＋ 中添加 PinYinAnything。"
            notice.addButton(withTitle: "知道了")
            notice.window.level = .floating
            notice.runModal()
            return
        }
        Runtime.shared = Runtime(engine)
        let observer = NotificationCenter.default.addObserver(
            forName: NSApplication.willTerminateNotification, object: nil, queue: .main
        ) { _ in Runtime.shared?.store.finish() }
        guard let name = bundle.infoDictionary?["InputMethodConnectionName"] as? String,
              let identifier = bundle.bundleIdentifier,
              let server = IMKServer(name: name, bundleIdentifier: identifier) else { exit(5) }
        withExtendedLifetime(server) { app.run() }
        NotificationCenter.default.removeObserver(observer)
        Runtime.shared?.store.finish()
    }
}
