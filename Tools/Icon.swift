import AppKit

// Build-time only. The app and the smaller, optically adjusted template
// have separate vector masters and do not depend on a particular font.
let root = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
let icons = root.appendingPathComponent("PinYinAnything.iconset", isDirectory: true)
try FileManager.default.createDirectory(at: icons, withIntermediateDirectories: true)

func source(_ name: String) -> NSImage {
    guard let image = NSImage(contentsOfFile: "Assets/\(name).svg") else {
        fatalError("Could not load vector master \(name)")
    }
    image.cacheMode = .never
    return image
}

func render(_ image: NSImage, points: Int, scale: Int) -> NSBitmapImageRep {
    let side = points * scale
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: side, pixelsHigh: side,
                               bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                               colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    NSGraphicsContext.saveGraphicsState()
    let context = NSGraphicsContext(bitmapImageRep: rep)!
    NSGraphicsContext.current = context
    context.imageInterpolation = .high
    let rect = NSRect(x: 0, y: 0, width: side, height: side)
    context.cgContext.clear(rect)
    image.draw(in: rect, from: .zero, operation: .copy, fraction: 1)
    NSGraphicsContext.restoreGraphicsState()
    rep.size = NSSize(width: points, height: points)
    return rep
}

let tile = source("PinYinAnything")
for points in [16, 32, 128, 256, 512] {
    for scale in 1...2 {
        let rep = render(tile, points: points, scale: scale)
        let suffix = scale == 2 ? "@2x" : ""
        let name = "icon_\(points)x\(points)\(suffix).png"
        let data = rep.representation(using: .png, properties: [:])!
        try data.write(to: icons.appendingPathComponent(name))
    }
}

let mark = source("PinTemplate")
let reps = [1, 2].map { render(mark, points: 18, scale: $0) }
let template = NSImage(size: NSSize(width: 18, height: 18))
for rep in reps { template.addRepresentation(rep) }
let tiff = template.tiffRepresentation!
try tiff.write(to: root.appendingPathComponent("PinTemplate.tiff"))
