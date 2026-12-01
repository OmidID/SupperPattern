// Renders the SuperPattern app icon (1024x1024 PNG) following the macOS icon grid:
// an 824x824 rounded square centred on a transparent 1024 canvas, with a soft drop shadow.
//
//   swift packaging/icon/make_icon.swift packaging/icon/icon_1024.png
//
// The design matches site/favicon.svg: four step pads, two lit (orange and teal).
import AppKit

let out = URL(fileURLWithPath: CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "icon_1024.png")
let S: CGFloat = 1024

func rgb(_ h: UInt32, _ a: CGFloat = 1) -> NSColor {
    NSColor(srgbRed: CGFloat((h >> 16) & 0xff) / 255, green: CGFloat((h >> 8) & 0xff) / 255,
            blue: CGFloat(h & 0xff) / 255, alpha: a)
}

let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(S), pixelsHigh: Int(S), bitsPerSample: 8,
                           samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB,
                           bytesPerRow: 0, bitsPerPixel: 0)!
rep.size = NSSize(width: S, height: S)
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)

// Body: 824 px square, 100 px margins, continuous-looking corners (~22.5% radius)
let body = NSRect(x: 100, y: 100, width: 824, height: 824)
let bodyPath = NSBezierPath(roundedRect: body, xRadius: 185, yRadius: 185)

NSGraphicsContext.saveGraphicsState()
let shadow = NSShadow()
shadow.shadowColor = NSColor.black.withAlphaComponent(0.35)
shadow.shadowBlurRadius = 24
shadow.shadowOffset = NSSize(width: 0, height: -12)
shadow.set()
rgb(0x14171f).setFill()
bodyPath.fill()
NSGraphicsContext.restoreGraphicsState()

// Subtle top-lit gradient and inner rim
NSGraphicsContext.saveGraphicsState()
bodyPath.addClip()
NSGradient(starting: rgb(0x232838), ending: rgb(0x101219))!.draw(in: body, angle: -90)
NSGraphicsContext.restoreGraphicsState()
rgb(0xffffff, 0.07).setStroke()
let rim = NSBezierPath(roundedRect: body.insetBy(dx: 2, dy: 2), xRadius: 183, yRadius: 183)
rim.lineWidth = 4
rim.stroke()

// Four pads (2x2). Top-left orange, bottom-right teal, others unlit.
let pad: CGFloat = 272, gap: CGFloat = 80
let x0 = body.midX - pad - gap / 2, y0 = body.midY - pad - gap / 2
let pads: [(CGFloat, CGFloat, UInt32, UInt32, Bool)] = [
    (x0,             y0 + pad + gap, 0xffc16e, 0xf9a23f, true),   // top-left
    (x0 + pad + gap, y0 + pad + gap, 0x343a4b, 0x2a2f3d, false),  // top-right
    (x0,             y0,             0x343a4b, 0x2a2f3d, false),  // bottom-left
    (x0 + pad + gap, y0,             0x62dcd1, 0x3fbfb3, true),   // bottom-right
]
for (x, y, top, bottom, lit) in pads {
    let r = NSRect(x: x, y: y, width: pad, height: pad)
    let p = NSBezierPath(roundedRect: r, xRadius: 56, yRadius: 56)
    NSGraphicsContext.saveGraphicsState()
    if lit {
        let glow = NSShadow()
        glow.shadowColor = rgb(top, 0.45)
        glow.shadowBlurRadius = 48
        glow.shadowOffset = .zero
        glow.set()
    }
    rgb(bottom).setFill()
    p.fill()
    NSGraphicsContext.restoreGraphicsState()
    NSGraphicsContext.saveGraphicsState()
    p.addClip()
    NSGradient(starting: rgb(top), ending: rgb(bottom))!.draw(in: r, angle: -90)
    NSGraphicsContext.restoreGraphicsState()
}

NSGraphicsContext.restoreGraphicsState()
try! rep.representation(using: .png, properties: [:])!.write(to: out)
print(out.path)
