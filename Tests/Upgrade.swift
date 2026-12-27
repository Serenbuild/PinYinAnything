import Foundation

// This executable is built only for disposable CI machines, never packaged.
@main
struct UpgradeTest {
    static func main() throws {
        let env = ProcessInfo.processInfo.environment
        guard env["GITHUB_ACTIONS"] == "true", env["RUNNER_ENVIRONMENT"] == "github-hosted",
              CommandLine.arguments.count == 2,
              let package = Bundle(url: URL(fileURLWithPath: CommandLine.arguments[1])),
              let version = package.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String,
              let before = Registration.source() else { exit(1) }
        let enabled = Registration.enabled(before)
        try Installation.install(replacing: "0.9.1", package: package)
        guard Installation.installedVersion(at: Installation.destination) == version else { exit(2) }
        let status = Registration.register()
        for _ in 0..<30 {
            if let source = Registration.source(), Registration.enabled(source) == enabled {
                print("Verified upgrade from 0.9.1 fixture to \(version), registration \(status), enabled = \(enabled)")
                return
            }
            RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.2))
        }
        exit(3)
    }
}
