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
        // Only the installer decides where to put the bundle. A runtime
        // path (including a relocated one) cannot establish install status.
        let checkServer = CommandLine.arguments.dropFirst().elementsEqual(["--check-server"])
        if !checkServer { Runtime.shared = Runtime(engine) }
        let observer = NotificationCenter.default.addObserver(
            forName: NSApplication.willTerminateNotification, object: nil, queue: .main
        ) { _ in Runtime.shared?.store.finish() }
        guard let name = bundle.infoDictionary?["InputMethodConnectionName"] as? String,
              let identifier = bundle.bundleIdentifier,
              let server = IMKServer(name: name, bundleIdentifier: identifier) else { exit(5) }
        withExtendedLifetime(server) { if !checkServer { app.run() } }
        NotificationCenter.default.removeObserver(observer)
        Runtime.shared?.store.finish()
    }
}
