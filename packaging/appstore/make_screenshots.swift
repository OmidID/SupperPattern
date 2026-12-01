// Composes 2880x1800 App Store screenshots from docs/images.
// swift packaging/appstore/make_screenshots.swift docs/images packaging/appstore/screenshots
import AppKit

let args = CommandLine.arguments
let src = URL(fileURLWithPath: args[1]), out = URL(fileURLWithPath: args[2])
try? FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)

let W: CGFloat = 2880, H: CGFloat = 1800
func rgb(_ h: UInt32, _ a: CGFloat = 1) -> NSColor {
    NSColor(srgbRed: CGFloat((h >> 16) & 0xff) / 255, green: CGFloat((h >> 8) & 0xff) / 255, blue: CGFloat(h & 0xff) / 255, alpha: a)
}

let shots: [(String, String, String, NSColor)] = [
    ("main.png",       "A rack of MIDI pattern sequencers", "No sounds of its own: it plays your synths, drum apps and DAW over MIDI", rgb(0x4fd1c5)),
    ("melody-rack.png","Drums and melody, side by side",    "Each part on its own MIDI channel, all in sync",               rgb(0xa98bfa)),
    ("melody.png",     "Melodies that stay in key",         "Rhythm and ties rings, a chord per bar, a drawn melody line",  rgb(0xa98bfa)),
    ("collapsed.png",  "The whole song at a glance",        "Collapse any device to one line with a live step view",        rgb(0xffb454)),
]

for (i, s) in shots.enumerated() {
    guard let img = NSImage(contentsOf: src.appendingPathComponent(s.0)),
          let rep = img.representations.first else { print("missing \(s.0)"); continue }
    let iw = CGFloat(rep.pixelsWide), ih = CGFloat(rep.pixelsHigh)

    let bmp = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(W), pixelsHigh: Int(H), bitsPerSample: 8,
                               samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB,
                               bytesPerRow: 0, bitsPerPixel: 0)!
    bmp.size = NSSize(width: W, height: H)
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: bmp)

    // Background: dark gradient with a soft accent glow
    NSGradient(starting: rgb(0x1d2130), ending: rgb(0x0e1016))!.draw(in: NSRect(x: 0, y: 0, width: W, height: H), angle: -90)
    NSGradient(colors: [s.3.withAlphaComponent(0.20), s.3.withAlphaComponent(0.06), s.3.withAlphaComponent(0)])!
        .draw(fromCenter: NSPoint(x: W / 2, y: H + 200), radius: 0, toCenter: NSPoint(x: W / 2, y: H + 200), radius: 1700, options: [])

    // Text
    let para = NSMutableParagraphStyle(); para.alignment = .center
    let title: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 112, weight: .heavy), .foregroundColor: NSColor.white, .paragraphStyle: para]
    let sub: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 56, weight: .medium), .foregroundColor: s.3, .paragraphStyle: para]
    (s.1 as NSString).draw(in: NSRect(x: 0, y: H - 250, width: W, height: 150), withAttributes: title)
    (s.2 as NSString).draw(in: NSRect(x: 0, y: H - 345, width: W, height: 80), withAttributes: sub)

    // Screenshot, scaled to fit the area below the text
    let box = NSRect(x: 140, y: 110, width: W - 280, height: H - 480)
    let k = min(box.width / iw, box.height / ih, 1.5)
    let r = NSRect(x: (W - iw * k) / 2, y: box.minY + (box.height - ih * k) / 2, width: iw * k, height: ih * k)

    NSGraphicsContext.saveGraphicsState()
    let shadow = NSShadow(); shadow.shadowColor = NSColor.black.withAlphaComponent(0.6)
    shadow.shadowBlurRadius = 60; shadow.shadowOffset = NSSize(width: 0, height: -20); shadow.set()
    let clip = NSBezierPath(roundedRect: r, xRadius: 24, yRadius: 24)
    rgb(0x1b1e26).setFill(); clip.fill()
    NSGraphicsContext.restoreGraphicsState()

    NSGraphicsContext.saveGraphicsState()
    clip.addClip()
    img.draw(in: r, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: [.interpolation: NSImageInterpolation.high])
    NSGraphicsContext.restoreGraphicsState()
    rgb(0xffffff, 0.08).setStroke(); clip.lineWidth = 3; clip.stroke()

    NSGraphicsContext.restoreGraphicsState()

    // Opaque JPEG (App Store rejects alpha)
    let ci = CIImage(bitmapImageRep: bmp)!
    let ctx = CIContext()
    let name = (s.0 as NSString).deletingPathExtension
    let file = out.appendingPathComponent(String(format: "%d-%@.jpg", i + 1, name))
    try! ctx.writeJPEGRepresentation(of: ci, to: file, colorSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
                                     options: [CIImageRepresentationOption(rawValue: kCGImageDestinationLossyCompressionQuality as String): 0.95])
    print(file.path)
}
