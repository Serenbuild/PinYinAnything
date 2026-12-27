import SwiftUI
import Carbon

@main
struct Setup {
    @MainActor static func main() {
        // Used by make install and the hosted Mac check. Never replace an
        // existing bundle or enable an input method without the UI.
        if CommandLine.arguments.dropFirst().elementsEqual(["--install"]) {
            do {
                try Installation.install(replacing: nil)
                let status = Registration.register()
                for _ in 0..<30 {
                    if let source = Registration.source() {
                        print("Verified selectable Chinese input source · \(Registration.diagnostic())")
                        print("macOS found PinYinAnything. Registration status = \(status), enabled = \(Registration.enabled(source))")
                        return
                    }
                    RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.2))
                }
                print(Registration.diagnostic())
                print("Installed. Input source not yet visible (\(status)). Log out and back in.")
                exit(2)
            } catch {
                print(error.localizedDescription)
                exit(1)
            }
        }
        GuideApp.main()
    }
}

struct GuideApp: App {
    var body: some Scene {
        Window("PinYinAnything 安装器", id: "install") {
            Guide().onAppear { NSApp.activate(ignoringOtherApps: true) }
        }
        .windowStyle(.hiddenTitleBar)
        .windowResizability(.contentSize)
    }
}

struct Guide: View {
    enum Step { case ready, writing, waiting, enable, done, retry, manual, failed }
    @State private var step = Step.ready
    @State private var detail = ""
    @State private var previous = Installation.installedVersion(at: Installation.destination)
    @State private var diagnostic = ""
    private let oldCopy = Installation.misplaced
    private let rose = Color(red: 0.79, green: 0.115, blue: 0.30)

    private var heading: String {
        switch step {
        case .ready: return previous == nil ? "安装中文拼音输入法" : "更新或修复输入法"
        case .writing: return "正在安装到当前账户…"
        case .waiting: return "正在检查系统输入源…"
        case .enable: return "已安装，是否启用？"
        case .done: return "已启用 PinYinAnything"
        case .retry: return "已安装，尚未确认输入源"
        case .manual: return "请在键盘设置中添加 PinYinAnything"
        case .failed: return "未完成安装"
        }
    }
    private var message: String {
        switch step {
        case .ready:
            if let previous {
                return "检测到已安装的 \(previous) 版。将替换输入法程序，保留个人词库和设置。请先切换到系统输入法。"
            }
            return "将输入法安装到当前用户的「输入法」文件夹，并向 macOS 注册。无需管理员密码。"
        case .writing, .waiting: return "正在本机验证安装文件和输入源，请稍候。"
        case .enable: return "启用后，可从菜单栏切换到 PinYinAnything。当前输入法不会自动切换。"
        case .done: return "从菜单栏切换到 PinYinAnything，输入 nihao 并按空格。若仍在运行旧版，请退出登录后重新登录。"
        case .retry: return "请保存工作并退出登录，重新登录后再打开安装器，或在键盘设置中添加。\(detail)"
        case .manual:
            return "键盘 → 输入法 → 编辑 → ＋ → 简体中文，添加「PinYinAnything」。若列表未更新，请用 ⌘Q 退出系统设置再打开。仍未显示时，请保存工作并退出登录后重新登录。\(detail)"
        case .failed: return detail
        }
    }

    // Registration, discovery, and activation are separate. On macOS 27
    // the system picker is the consent surface. Never silently retry enable.
    @MainActor private func check(enable: Bool, register: Bool = false) async {
        step = .waiting
        detail = ""
        diagnostic = ""
        var status: OSStatus = noErr
        if enable, let source = Registration.source(), Registration.canEnable(source) {
            status = TISEnableInputSource(source)
        } else if register {
            status = Registration.register()
        }
        for _ in 0..<32 {
            if let source = Registration.source() {
                diagnostic = Registration.diagnostic()
                if Registration.enabled(source) { step = .done; return }
                if !enable {
                    step = Registration.canEnable(source) ? .enable : .manual
                    return
                }
            }
            try? await Task.sleep(nanoseconds: 200_000_000)
        }
        diagnostic = Registration.diagnostic()
        detail = status == noErr ? "" : "（系统返回 \(status)）"
        step = Registration.source() == nil ? .retry : .manual
    }

    @MainActor private func settings() {
        if let url = URL(string: "x-apple.systempreferences:com.apple.Keyboard-Settings.extension") {
            NSWorkspace.shared.open(url)
        }
    }

    @MainActor private func install() async {
        let old = previous
        step = .writing
        do {
            try await Task.detached { try Installation.install(replacing: old) }.value
            previous = Installation.version
            await check(enable: false, register: true)
        } catch {
            detail = error.localizedDescription
            step = .failed
        }
    }

    private func quit() { NSApp.terminate(nil) }
    @ViewBuilder private var controls: some View {
        switch step {
        case .ready:
            if previous == Installation.version {
                Button("重新注册") { Task { await check(enable: false, register: true) } }
            }
            Button(previous == nil ? "安装到当前账户" : "替换并注册") { Task { await install() } }
                .buttonStyle(.borderedProminent).keyboardShortcut(.defaultAction)
        case .writing, .waiting: ProgressView().controlSize(.small)
        case .enable:
            Button("稍后启用") { quit() }
            Button("启用输入法") { Task { await check(enable: true) } }
                .buttonStyle(.borderedProminent)
        case .done: Button("完成") { quit() }.buttonStyle(.borderedProminent)
        case .manual, .retry:
            Button("重新注册") { Task { await check(enable: false, register: true) } }
            Button("打开键盘设置") { settings() }.buttonStyle(.borderedProminent)
        case .failed: Button("返回") { step = .ready }
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 19) {
            HStack(spacing: 12) {
                Image(nsImage: NSApplication.shared.applicationIconImage)
                    .resizable().frame(width: 70, height: 70)
                VStack(alignment: .leading, spacing: 5) {
                    Text("PinYinAnything").font(.title.weight(.semibold))
                    Text("安装器  ·  \(Installation.version)  ·  仅限当前账户")
                        .font(.callout).foregroundStyle(.secondary)
                }
            }
            VStack(alignment: .leading, spacing: 9) {
                Text(heading).font(.title3.weight(.semibold))
                Text(message).lineSpacing(4).fixedSize(horizontal: false, vertical: true)
                if !diagnostic.isEmpty {
                    Text(diagnostic).font(.caption).foregroundStyle(.secondary).textSelection(.enabled)
                }
                Text("~/Library/Input Methods/PinYinAnything.app")
                    .font(.caption.monospaced()).foregroundStyle(.secondary)
            }
            if let oldCopy {
                VStack(alignment: .leading, spacing: 6) {
                    Text("「应用程序」里还有一份输入法本体。安装器会保留它，无需手动搬移。")
                        .foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                    Button("在访达中显示旧副本") {
                        NSWorkspace.shared.activateFileViewerSelecting([oldCopy])
                    }.buttonStyle(.link)
                }.font(.callout)
            }
            Divider()
            HStack {
                if step == .ready || step == .manual || step == .retry || step == .failed {
                    Button("退出") { quit() }.keyboardShortcut(.cancelAction)
                }
                Spacer()
                controls
            }.controlSize(.large)
        }
        .padding(.horizontal, 32).padding(.top, 22).padding(.bottom, 28)
        .frame(width: 510).tint(rose)
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            if step == .manual || step == .enable || step == .retry, let source = Registration.source(),
               Registration.enabled(source) {
                diagnostic = Registration.diagnostic()
                step = .done
            }
        }
    }
}
