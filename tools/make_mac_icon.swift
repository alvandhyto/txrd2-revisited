// Makes a Mac app's icon from a square picture: rounded corners and the margin that macOS icons have.
//   swift tools/make_mac_icon.swift <picture.png> <out.icns>
import AppKit

func fail(_ what: String) -> Never {
    FileHandle.standardError.write((what + "\n").data(using: .utf8)!)
    exit(1)
}

guard CommandLine.arguments.count == 3 else { fail("usage: make_mac_icon.swift <picture.png> <out.icns>") }
let out = URL(fileURLWithPath: CommandLine.arguments[2])
guard let source = NSImage(contentsOfFile: CommandLine.arguments[1])?.cgImage(forProposedRect: nil, context: nil, hints: nil)
else { fail("can't read \(CommandLine.arguments[1])") }

let set = out.deletingPathExtension().appendingPathExtension("iconset")
try FileManager.default.createDirectory(at: set, withIntermediateDirectories: true)
for points in [16, 32, 128, 256, 512] {
    for scale in [1, 2] {
        let size = points * scale
        guard let c = CGContext(data: nil, width: size, height: size, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { fail("no drawing context") }
        let unit = CGFloat(size) / 1024 // Apple's template: 824 of 1024, corners of 185
        let body = CGRect(x: 100 * unit, y: 100 * unit, width: 824 * unit, height: 824 * unit)
        c.interpolationQuality = .high
        c.addPath(CGPath(roundedRect: body, cornerWidth: 185 * unit, cornerHeight: 185 * unit, transform: nil))
        c.clip()
        c.draw(source, in: body)
        guard let png = NSBitmapImageRep(cgImage: c.makeImage()!).representation(using: .png, properties: [:]) else { fail("no PNG") }
        try png.write(to: set.appendingPathComponent("icon_\(points)x\(points)\(scale == 2 ? "@2x" : "").png"))
    }
}
let pack = Process()
pack.executableURL = URL(fileURLWithPath: "/usr/bin/iconutil")
pack.arguments = ["-c", "icns", set.path, "-o", out.path]
try pack.run()
pack.waitUntilExit()
exit(pack.terminationStatus)
