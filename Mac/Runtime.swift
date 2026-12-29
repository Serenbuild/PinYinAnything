import Foundation

final class Runtime {
    static var shared: Runtime?
    let engine: Engine
    let store: PersonalStore
    let languages: AppLanguages
    var english = false
    var dictionaryPanel: DictionaryPanel?
    /// The version of this process. An update replaces the files on disk, but
    /// the old process keeps running until it is restarted.
    static let version = describe(Bundle.main.infoDictionary)
    static var installed: String? {
        describe(CFBundleCopyInfoDictionaryInDirectory(Bundle.main.bundleURL as CFURL) as? [String: Any])
    }
    static func describe(_ info: [String: Any]?) -> String? {
        guard let info, let version = info["CFBundleShortVersionString"] as? String,
              let build = info["CFBundleVersion"] as? String else { return nil }
        return "\(version) (\(build))"
    }
    init(_ engine: Engine, store: PersonalStore? = nil) {
        self.engine = engine
        self.store = store ?? PersonalStore(engine)
        languages = AppLanguages(beside: self.store.file)
    }
}
