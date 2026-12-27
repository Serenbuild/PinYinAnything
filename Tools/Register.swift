import Foundation
import Carbon

// Install-time check only. Never enable or switch input sources.
// Ask macOS for this exact input source, including disabled entries.
let expected = "com.serenbuild.inputmethod.PinYinAnything"
let path = URL(fileURLWithPath: NSHomeDirectory(), isDirectory: true)
    .appendingPathComponent("Library/Input Methods/PinYinAnything.app", isDirectory: true)
guard Bundle(url: path)?.bundleIdentifier == expected else {
    print("Unexpected or missing bundle in ~/Library/Input Methods/")
    exit(1)
}
let status = TISRegisterInputSource(path as CFURL)
let filter = [kTISPropertyInputSourceID as String: expected] as CFDictionary
for _ in 0..<25 {
    if let matches = TISCreateInputSourceList(filter, true)?.takeRetainedValue(),
       CFArrayGetCount(matches) > 0 {
        print("macOS found PinYinAnything in the input source list. Registration status = \(status)")
        exit(0)
    }
    RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.2))
}
print("PinYinAnything not yet listed. Registration status = \(status). Log out and back in before checking again.")
exit(2)
