import AppKit

// Verify the actual resources selected by the bundled Info.plist, including
// the iconset decoded back from ICNS rather than just the input PNGs.
let contents = URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent("Contents")
let decoded = URL(fileURLWithPath: CommandLine.arguments[2])
let info = NSDictionary(contentsOf: contents.appendingPathComponent("Info.plist"))!
func resource(_ key: String) -> URL {
    contents.appendingPathComponent("Resources").appendingPathComponent(info[key] as! String)
}
let icon = resource("CFBundleIconFile")
precondition(icon.lastPathComponent == "PinYinAnything.icns" && NSImage(contentsOf: icon) != nil)
for pt in [16, 32, 128, 256, 512] {
    for scale in 1...2 {
        let suffix = scale == 2 ? "@2x" : ""
        let url = decoded.appendingPathComponent("icon_\(pt)x\(pt)\(suffix).png")
        let rep = NSBitmapImageRep(data: try Data(contentsOf: url))!
        let side = pt * scale
        precondition(rep.pixelsWide == side && rep.pixelsHigh == side)
        func pixel(_ x: Int, _ y: Int) -> NSColor {
            rep.colorAt(x: x * side / 1024, y: y * side / 1024)!.usingColorSpace(.sRGB)!
        }
        precondition(pixel(0, 0).alphaComponent < 0.1)
        let rose = pixel(512, 576)
        precondition(rose.alphaComponent > 0.9 && rose.redComponent > rose.greenComponent + 0.3)
        if side >= 128 {
            precondition(pixel(512, 306).greenComponent > 0.8, "Macron missing")
            precondition(pixel(512, 363).greenComponent < 0.7, "Macron touches letter")
            precondition(pixel(512, 430).greenComponent > 0.8, "Letter missing")
        }
    }
}
let template = resource("tsInputMethodIconFileKey")
precondition(template.lastPathComponent == "PinTemplate.tiff")
let data = try Data(contentsOf: template)
let reps = NSBitmapImageRep.imageReps(with: data).compactMap { $0 as? NSBitmapImageRep }
precondition(reps.map { $0.pixelsWide }.sorted() == [18, 36])
for rep in reps {
    precondition(rep.pixelsHigh == rep.pixelsWide && abs(rep.size.width - 18) < 0.1)
    let scale = rep.pixelsWide / 18
    func alpha(_ x: Int, _ y: Int) -> CGFloat {
        rep.colorAt(x: x * scale, y: y * scale)!.alphaComponent
    }
    precondition(alpha(9, 1) > 0.8 && alpha(9, 3) < 0.1 && alpha(9, 6) > 0.8)
    precondition(alpha(9, 11) < 0.1 && alpha(4, 11) > 0.8)
    for y in 0..<rep.pixelsHigh {
        for x in 0..<rep.pixelsWide {
            let color = rep.colorAt(x: x, y: y)!.usingColorSpace(.sRGB)!
            if color.alphaComponent > 0.1 {
                precondition(max(color.redComponent, color.greenComponent, color.blueComponent) < 0.05)
            }
        }
    }
}
print("Verified 10 app icon representations and both 18 pt template scales")
