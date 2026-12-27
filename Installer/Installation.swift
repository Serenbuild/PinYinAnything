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
    // The installer asks for this source only. A registered source may be disabled.
    static func source() -> TISInputSource? {
        let filter = [kTISPropertyInputSourceID as String: Installation.identifier] as CFDictionary
        guard let array = TISCreateInputSourceList(filter, true)?.takeRetainedValue(),
              CFArrayGetCount(array) > 0 else { return nil }
        return (array as! [TISInputSource]).first
    }
    static func register() -> OSStatus {
        TISRegisterInputSource(Installation.destination as CFURL)
    }
    static func enabled(_ source: TISInputSource) -> Bool {
        guard let raw = TISGetInputSourceProperty(source, kTISPropertyInputSourceIsEnabled) else { return false }
        return CFBooleanGetValue(Unmanaged<CFBoolean>.fromOpaque(raw).takeUnretainedValue())
    }
}
