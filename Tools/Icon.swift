import AppKit
let image = NSImage(size: NSSize(width: 18, height: 18))
image.lockFocus()
let glyph = "拼" as NSString
let attrs: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 15, weight: .semibold),
                                          .foregroundColor: NSColor.black]
let size = glyph.size(withAttributes: attrs)
glyph.draw(at: NSPoint(x: (18-size.width)/2, y: (18-size.height)/2), withAttributes: attrs)
image.unlockFocus()
try image.tiffRepresentation!.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
