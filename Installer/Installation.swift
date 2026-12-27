import Foundation
import Carbon
import CryptoKit
import Darwin

struct SetupFailure: LocalizedError {
    let details: String
    init(_ details: String) { self.details = details }
    var errorDescription: String? { details }
}

// The installer is a separate, short-lived process. No access to input events
// or personal dictionaries, no administrator requests, no background agent.
enum Installation {
    static let identifier = "com.serenbuild.inputmethod.PinYinAnything"
    static let name = "PinYinAnything.app"
    static let home = URL(fileURLWithPath: NSHomeDirectory(), isDirectory: true)
    static let folder = home.appendingPathComponent("Library/Input Methods", isDirectory: true)
    static let destination = folder.appendingPathComponent(name, isDirectory: true)
    static let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as! String

    static func installedVersion(at path: URL) -> String? {
        guard let data = try? Data(contentsOf: path.appendingPathComponent("Contents/Info.plist")),
              let info = try? PropertyListSerialization.propertyList(from: data, format: nil) as? [String: Any],
              info["CFBundleIdentifier"] as? String == identifier,
              info["CFBundleExecutable"] as? String == "PinYinAnything" else { return nil }
        return info["CFBundleShortVersionString"] as? String
    }
    static var misplaced: URL? {
        [URL(fileURLWithPath: "/Applications"), home.appendingPathComponent("Applications")]
            .map { $0.appendingPathComponent(name) }.first { installedVersion(at: $0) != nil }
    }

    private static func run(_ executable: String, _ arguments: [String]) throws {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = arguments
        try process.run()
        process.waitUntilExit()
        guard process.terminationStatus == 0 else {
            throw SetupFailure("安装文件解包或签名校验失败。请重新获取完整的安装包。")
        }
    }
    private static func verify(_ app: URL) throws {
        try run("/usr/bin/codesign", ["--verify", "--strict", app.path])
    }

    static func install(replacing previous: String?) throws {
        let fs = FileManager.default
        guard getuid() != 0 else { throw SetupFailure("请使用普通 Mac 账户打开安装器。") }
        guard let archive = Bundle.main.url(forResource: "Payload", withExtension: "zip"),
              let digest = Bundle.main.object(forInfoDictionaryKey: "PayloadSHA256") as? String,
              try SHA256.hash(data: Data(contentsOf: archive)).map({ String(format: "%02x", $0) }).joined() == digest
        else { throw SetupFailure("安装包内容不完整。请重新获取磁盘映像。") }
        try fs.createDirectory(at: folder, withIntermediateDirectories: true)
        let folderInfo = try folder.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
        guard folderInfo.isDirectory == true, folderInfo.isSymbolicLink != true else {
            throw SetupFailure("输入法目录不是普通文件夹。为保护已有文件，安装已停止。")
        }
        let work = folder.deletingLastPathComponent().appendingPathComponent(".pya-" + UUID().uuidString)
        try fs.createDirectory(at: work, withIntermediateDirectories: false,
                               attributes: [.posixPermissions: 0o700])
        defer { try? fs.removeItem(at: work) }
        try run("/usr/bin/ditto", ["-x", "-k", archive.path, work.path])
        let staged = work.appendingPathComponent(name)
        guard installedVersion(at: staged) == version else { throw SetupFailure("安装包版本不匹配。") }
        try verify(staged)

        if let previous {
            let item = try destination.resourceValues(forKeys: [.isDirectoryKey, .isSymbolicLinkKey])
            guard item.isDirectory == true, item.isSymbolicLink != true,
                  installedVersion(at: destination) == previous,
                  previous.compare(version, options: .numeric) != .orderedDescending else {
                throw SetupFailure("现有安装已变化，或版本更新。没有替换现有文件。")
            }
            try verify(destination)
        }
        // Exclusive create for a fresh install. Exchange whole verified bundles
        // on upgrade, leaving the existing one untouched if the swap fails.
        let flags = previous == nil ? UInt32(RENAME_EXCL) : UInt32(RENAME_SWAP)
        guard renamex_np(staged.path, destination.path, flags) == 0 else {
            throw SetupFailure("无法写入输入法目录（\(errno)）。请检查是否存在同名文件，或关闭旧版再试。")
        }
    }
}

enum Registration {
    static let modeID = Installation.identifier + ".Hans"

    // A parent method can be registered but invisible in the input picker.
    // Never report readiness based on the bundle identifier alone.
    static func lookup(_ id: String) -> TISInputSource? {
        let filter = [kTISPropertyInputSourceID as String: id,
                      kTISPropertyBundleID as String: Installation.identifier] as CFDictionary
        guard let list = TISCreateInputSourceList(filter, true)?.takeRetainedValue() else { return nil }
        return (list as! [TISInputSource]).first
    }
    static func property(_ source: TISInputSource, _ key: CFString) -> AnyObject? {
        guard let raw = TISGetInputSourceProperty(source, key) else { return nil }
        return Unmanaged<AnyObject>.fromOpaque(raw).takeUnretainedValue()
    }
    static func flag(_ source: TISInputSource, _ key: CFString) -> Bool {
        (property(source, key) as? NSNumber)?.boolValue == true
    }
    static func isChinese(_ languages: [String]) -> Bool {
        languages.contains { ["zh", "zh-hans", "zh-cn", "zh-hans-cn"].contains($0.lowercased()) }
    }
    static func source() -> TISInputSource? {
        guard let mode = lookup(modeID),
              property(mode, kTISPropertyInputSourceType) as? String == (kTISTypeKeyboardInputMode as String),
              flag(mode, kTISPropertyInputSourceIsSelectCapable),
              isChinese(property(mode, kTISPropertyInputSourceLanguages) as? [String] ?? []) else { return nil }
        return mode
    }
    static func register() -> OSStatus {
        TISRegisterInputSource(Installation.destination as CFURL)
    }
    static func enabled(_ source: TISInputSource) -> Bool {
        flag(source, kTISPropertyInputSourceIsEnabled)
    }
    static func canEnable(_ source: TISInputSource) -> Bool {
        ProcessInfo.processInfo.operatingSystemVersion.majorVersion < 27 &&
            flag(source, kTISPropertyInputSourceIsEnableCapable)
    }

    // Deliberately limited to our two IDs. Never enumerate other installed keyboards.
    static func diagnostic() -> String {
        let parent = lookup(Installation.identifier) == nil ? "未找到" : "存在"
        guard let mode = lookup(modeID) else { return "主记录：\(parent) · 简体拼音模式：未找到" }
        let name = property(mode, kTISPropertyLocalizedName) as? String ?? "—"
        let languages = (property(mode, kTISPropertyInputSourceLanguages) as? [String] ?? []).joined(separator: ", ")
        let selectable = flag(mode, kTISPropertyInputSourceIsSelectCapable) ? "可选" : "不可选"
        let state = enabled(mode) ? "已启用" : "未启用"
        return "\(name) · \(languages) · \(selectable) · \(state)"
    }
}
