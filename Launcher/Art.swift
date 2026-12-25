// The launcher's own artwork, drawn in code for the time before a disc is chosen, plus the
// cutouts it makes from the player's own title picture. No picture from the game ships with it.
import AppKit
import SwiftUI

enum Palette {
    static let night = Color(red: 0.05, green: 0.07, blue: 0.04)
    static let gold = Color(red: 1.0, green: 0.78, blue: 0.18)
    static let bone = Color(red: 0.95, green: 0.90, blue: 0.76)
    static let blood = Color(red: 0.80, green: 0.12, blue: 0.10)
    static let bark = Color(red: 0.36, green: 0.22, blue: 0.16)
}

struct Random {
    var state: UInt64
    init(_ seed: UInt64) { state = seed }
    mutating func next(_ low: CGFloat, _ high: CGFloat) -> CGFloat {
        state = state &* 6364136223846793005 &+ 1442695040888963407
        return low + (high - low) * CGFloat(state >> 40) / CGFloat(1 << 24)
    }
}

/// Where the two boards of the original title picture are, in points of the 760 x 570 window.
enum Boards {
    static let left = CGRect(x: 20, y: 310, width: 172, height: 246), right = CGRect(x: 360, y: 376, width: 382, height: 176)
    static let leftWood = CGRect(x: 42, y: 326, width: 124, height: 214), rightWood = CGRect(x: 379, y: 398, width: 346, height: 136)
}

/// Loose painted jungle.
struct Jungle: View {
    var body: some View {
        Canvas { context, size in
            let w = size.width, h = size.height
            context.fill(Path(CGRect(origin: .zero, size: size)), with: .linearGradient(
                Gradient(colors: [Color(red: 0.03, green: 0.20, blue: 0.08), Color(red: 0.08, green: 0.36, blue: 0.14), Color(red: 0.02, green: 0.14, blue: 0.07)]),
                startPoint: .zero, endPoint: CGPoint(x: w, y: h)))
            var random = Random(5)
            context.drawLayer { paint in
                paint.addFilter(.blur(radius: h * 0.022))
                for i in 0..<90 {
                    let light = i % 3 == 0
                    let color = light ? Color(red: random.next(0.20, 0.55), green: random.next(0.55, 0.80), blue: random.next(0.10, 0.25))
                        : Color(red: 0.01, green: random.next(0.08, 0.26), blue: random.next(0.05, 0.12))
                    var t = CGAffineTransform(translationX: random.next(0, w), y: random.next(0, h)).rotated(by: random.next(-0.9, 0.9))
                    t = t.scaledBy(x: random.next(0.5, 1.6), y: random.next(0.3, 1))
                    let r = h * random.next(0.03, 0.12)
                    paint.fill(Path(ellipseIn: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r)).applying(t), with: .color(color.opacity(light ? 0.42 : 0.6)))
                }
            }
            // Leaves close to the viewer, along the top corners.
            for i in 0..<34 {
                let left = i % 2 == 0, x = left ? random.next(-20, w * 0.34) : random.next(w * 0.66, w + 20)
                let length = h * random.next(0.10, 0.24)
                let turn = CGAffineTransform(translationX: x, y: random.next(-24, 10)).rotated(by: random.next(-0.8, 0.8))
                let leaf = Path { p in
                    p.move(to: .zero)
                    p.addQuadCurve(to: CGPoint(x: 0, y: length), control: CGPoint(x: length * 0.2, y: length * 0.45))
                    p.addQuadCurve(to: .zero, control: CGPoint(x: -length * 0.2, y: length * 0.45))
                }
                context.fill(leaf.applying(turn), with: .color(Color(red: 0.01, green: random.next(0.07, 0.17), blue: 0.05)))
            }
        }
    }
}

/// Planks in a frame of logs.
struct WoodBoard: View {
    var planks = 3
    var body: some View {
        Canvas { context, size in
            let w = size.width, h = size.height, log = min(w, h) * 0.115
            var random = Random(UInt64(w * 7 + h))
            let inner = CGRect(x: log * 0.6, y: log * 0.6, width: w - log * 1.2, height: h - log * 1.2)
            context.fill(Path(inner), with: .color(Color(red: 0.23, green: 0.15, blue: 0.09)))
            context.drawLayer { wood in
                wood.clip(to: Path(inner))
                for _ in 0..<Int(inner.height * 1.5) {
                    let y = random.next(inner.minY, inner.maxY), x = random.next(inner.minX - 40, inner.maxX), long = random.next(20, 130)
                    let grain = Path { p in
                        p.move(to: CGPoint(x: x, y: y))
                        p.addCurve(to: CGPoint(x: x + long, y: y + random.next(-2, 2)), control1: CGPoint(x: x + long * 0.3, y: y + random.next(-4, 4)),
                                   control2: CGPoint(x: x + long * 0.7, y: y + random.next(-4, 4)))
                    }
                    let light = random.next(0, 1) > 0.5
                    wood.stroke(grain, with: .color((light ? Color(red: 0.42, green: 0.29, blue: 0.17) : .black).opacity(random.next(0.12, 0.38))), lineWidth: random.next(0.5, 1.6))
                }
                for i in 1..<max(planks, 2) where planks > 1 {
                    let y = inner.minY + inner.height * CGFloat(i) / CGFloat(planks)
                    wood.fill(Path(CGRect(x: inner.minX, y: y, width: inner.width, height: 1.6)), with: .color(.black.opacity(0.75)))
                    wood.fill(Path(CGRect(x: inner.minX, y: y + 1.6, width: inner.width, height: 0.8)), with: .color(.white.opacity(0.16)))
                }
                wood.stroke(Path(inner), with: .color(.black.opacity(0.55)), lineWidth: 14)
            }
            func beam(_ from: CGPoint, _ to: CGPoint) {
                let long = hypot(to.x - from.x, to.y - from.y), turn = CGAffineTransform(translationX: from.x, y: from.y).rotated(by: atan2(to.y - from.y, to.x - from.x))
                context.drawLayer { layer in
                    layer.addFilter(.shadow(color: .black.opacity(0.7), radius: 3, x: 1, y: 2))
                    layer.concatenate(turn)
                    let body = Path(roundedRect: CGRect(x: 0, y: -log / 2, width: long, height: log), cornerRadius: log * 0.35)
                    layer.fill(body, with: .linearGradient(Gradient(colors: [Color(red: 0.58, green: 0.38, blue: 0.27), Palette.bark, Color(red: 0.13, green: 0.07, blue: 0.05)]),
                                                           startPoint: CGPoint(x: 0, y: -log / 2), endPoint: CGPoint(x: 0, y: log / 2)))
                    layer.clip(to: body)
                    for _ in 0..<Int(long * 0.9) {
                        let x = random.next(0, long), y = random.next(-log / 2, log / 2), piece = random.next(3, 14)
                        layer.stroke(Path { p in p.move(to: CGPoint(x: x, y: y)); p.addLine(to: CGPoint(x: x + piece, y: y + random.next(-1.5, 1.5))) },
                                     with: .color((random.next(0, 1) > 0.45 ? Color.black : Color(red: 0.75, green: 0.52, blue: 0.38)).opacity(random.next(0.15, 0.5))), lineWidth: random.next(0.6, 1.8))
                    }
                }
            }
            let m = log * 0.62
            beam(CGPoint(x: 0, y: m), CGPoint(x: w, y: m)); beam(CGPoint(x: 0, y: h - m), CGPoint(x: w, y: h - m))
            beam(CGPoint(x: m, y: 0), CGPoint(x: m, y: h)); beam(CGPoint(x: w - m, y: 0), CGPoint(x: w - m, y: h))
        }
    }
}

/// A stag in the dark, with a grudge and a headband.
struct Stag: View {
    var body: some View {
        Canvas { context, size in
            let s = min(size.width, size.height), cx = size.width / 2
            func at(_ x: CGFloat, _ y: CGFloat, _ side: CGFloat = 1) -> CGPoint { CGPoint(x: cx + x * s * side, y: y * s) }
            let hide = Color(red: 0.50, green: 0.25, blue: 0.09), dark = Color(red: 0.17, green: 0.08, blue: 0.03)
            for side in [CGFloat(1), -1] {
                let antler = Path { p in
                    p.move(to: at(0.07, 0.42, side))
                    p.addCurve(to: at(0.44, 0.02, side), control1: at(0.22, 0.36, side), control2: at(0.52, 0.32, side))
                    for (a, b, c, d, e, f) in [(0.21, 0.35, 0.20, 0.24, 0.13, 0.13), (0.33, 0.29, 0.33, 0.17, 0.26, 0.05), (0.42, 0.20, 0.50, 0.16, 0.50, 0.08)] as [(CGFloat, CGFloat, CGFloat, CGFloat, CGFloat, CGFloat)] {
                        p.move(to: at(a, b, side)); p.addQuadCurve(to: at(e, f, side), control: at(c, d, side))
                    }
                }
                context.stroke(antler, with: .color(.black.opacity(0.85)), style: StrokeStyle(lineWidth: s * 0.052, lineCap: .round, lineJoin: .round))
                context.stroke(antler, with: .linearGradient(Gradient(colors: [Color(red: 0.78, green: 0.70, blue: 0.40), Color(red: 0.36, green: 0.34, blue: 0.12)]),
                                                              startPoint: at(0, 0), endPoint: at(0, 0.45)), style: StrokeStyle(lineWidth: s * 0.034, lineCap: .round, lineJoin: .round))
                let ear = Path { p in
                    p.move(to: at(0.12, 0.47, side)); p.addQuadCurve(to: at(0.37, 0.45, side), control: at(0.26, 0.38, side))
                    p.addQuadCurve(to: at(0.13, 0.55, side), control: at(0.27, 0.57, side)); p.closeSubpath()
                }
                context.fill(ear, with: .color(hide)); context.stroke(ear, with: .color(.black.opacity(0.85)), lineWidth: s * 0.010)
            }
            let head = Path { p in
                p.move(to: at(0, 0.38))
                p.addCurve(to: at(0.17, 0.56), control1: at(0.12, 0.38), control2: at(0.18, 0.46))
                p.addCurve(to: at(0.085, 0.86), control1: at(0.16, 0.70), control2: at(0.10, 0.74))
                p.addQuadCurve(to: at(0, 0.95), control: at(0.08, 0.95)); p.addQuadCurve(to: at(-0.085, 0.86), control: at(-0.08, 0.95))
                p.addCurve(to: at(-0.17, 0.56), control1: at(-0.10, 0.74), control2: at(-0.16, 0.70))
                p.addCurve(to: at(0, 0.38), control1: at(-0.18, 0.46), control2: at(-0.12, 0.38))
            }
            context.fill(head, with: .linearGradient(Gradient(colors: [Color(red: 0.72, green: 0.38, blue: 0.12), hide, dark]), startPoint: at(-0.15, 0.4), endPoint: at(0.16, 0.95)))
            context.drawLayer { layer in
                layer.clip(to: head)
                layer.addFilter(.blur(radius: s * 0.012))
                layer.fill(Path { p in p.move(to: at(-0.035, 0.52)); p.addLine(to: at(0.035, 0.52)); p.addLine(to: at(0.075, 0.96)); p.addLine(to: at(-0.075, 0.96)) },
                           with: .color(Color(red: 0.92, green: 0.78, blue: 0.48).opacity(0.75)))
            }
            context.drawLayer { band in
                band.clip(to: head)
                band.fill(Path { p in p.move(to: at(-0.2, 0.46)); p.addQuadCurve(to: at(0.2, 0.46), control: at(0, 0.40)); p.addLine(to: at(0.2, 0.525)); p.addQuadCurve(to: at(-0.2, 0.525), control: at(0, 0.47)) },
                          with: .linearGradient(Gradient(colors: [Color(red: 0.92, green: 0.20, blue: 0.16), Color(red: 0.55, green: 0.05, blue: 0.06)]), startPoint: at(0, 0.42), endPoint: at(0, 0.53)))
            }
            context.stroke(head, with: .color(.black.opacity(0.9)), lineWidth: s * 0.012)
            for side in [CGFloat(1), -1] {
                let eye = Path { p in
                    p.move(to: at(0.035, 0.605, side)); p.addLine(to: at(0.128, 0.565, side))
                    p.addQuadCurve(to: at(0.035, 0.605, side), control: at(0.115, 0.645, side))
                }
                context.fill(eye, with: .color(Color(red: 0.80, green: 0.92, blue: 0.42)))
                context.fill(Path(ellipseIn: CGRect(x: at(0.082, 0, side).x - s * 0.012, y: s * 0.585, width: s * 0.024, height: s * 0.026)), with: .color(.black))
                context.stroke(Path { p in p.move(to: at(0.026, 0.603, side)); p.addLine(to: at(0.138, 0.553, side)) }, with: .color(.black), style: StrokeStyle(lineWidth: s * 0.022, lineCap: .round))
            }
            let nose = Path { p in
                p.move(to: at(-0.06, 0.835)); p.addQuadCurve(to: at(0.06, 0.835), control: at(0, 0.80)); p.addQuadCurve(to: at(0, 0.90), control: at(0.05, 0.89)); p.addQuadCurve(to: at(-0.06, 0.835), control: at(-0.05, 0.89))
            }
            context.fill(nose, with: .color(Color(red: 0.06, green: 0.06, blue: 0.05)))
            context.fill(Path(ellipseIn: CGRect(x: cx - s * 0.03, y: s * 0.832, width: s * 0.026, height: s * 0.012)), with: .color(.white.opacity(0.55)))
        }
    }
}

struct Lettering: View {
    var body: some View {
        ZStack(alignment: .topLeading) {
            Text("DEER").font(.custom("Rockwell-Bold", size: 128)).scaleEffect(x: 0.72, y: 1.12, anchor: .topLeading).foregroundStyle(.white)
                .shadow(color: .black, radius: 0, x: 4, y: 4).shadow(color: .black.opacity(0.7), radius: 8, y: 4).fixedSize().offset(x: 26, y: 30)
            Text("Avenger").font(.custom("MarkerFelt-Wide", size: 118)).foregroundStyle(LinearGradient(colors: [Color(red: 1, green: 0.90, blue: 0.25), Color(red: 0.95, green: 0.55, blue: 0.08)], startPoint: .top, endPoint: .bottom))
                .shadow(color: .black, radius: 1, x: 2, y: 2).shadow(color: .black.opacity(0.85), radius: 7).fixedSize().rotationEffect(.degrees(-7)).offset(x: 302, y: 34)
            Text("3D").font(.system(size: 104, weight: .black)).fontWidth(.compressed).foregroundStyle(Palette.blood)
                .padding(.horizontal, 20).padding(.vertical, 2)
                .background(UnevenRoundedRectangle(topLeadingRadius: 6, bottomLeadingRadius: 30, bottomTrailingRadius: 8, topTrailingRadius: 26, style: .continuous).fill(Color(red: 0.87, green: 0.95, blue: 0.88)).shadow(color: .black.opacity(0.6), radius: 7, y: 4))
                .rotationEffect(.degrees(12)).fixedSize().offset(x: 560, y: 190)
        }.frame(width: 760, height: 570, alignment: .topLeading)
    }
}

/// The first screen, laid out like the game's title picture.
struct DrawnTitle: View {
    var body: some View {
        ZStack(alignment: .topLeading) {
            Jungle()
            Lettering()
            Stag().frame(width: 450, height: 390).offset(x: 50, y: 158)
            WoodBoard().frame(width: Boards.left.width, height: Boards.left.height).offset(x: Boards.left.minX, y: Boards.left.minY)
            WoodBoard().frame(width: Boards.right.width, height: Boards.right.height).offset(x: Boards.right.minX, y: Boards.right.minY)
        }.frame(width: 760, height: 570).clipped()
    }
}

struct AppMark: View {
    var body: some View {
        GeometryReader { g in
            let s = g.size.width
            ZStack {
                Jungle()
                WoodBoard(planks: 1).frame(width: s * 1.06, height: s * 0.30).offset(y: s * 0.40)
                Stag().frame(width: s, height: s * 0.88).offset(y: s * 0.01).shadow(color: .black.opacity(0.6), radius: s * 0.03, y: s * 0.01)
            }.frame(width: s, height: s).clipShape(RoundedRectangle(cornerRadius: s * 0.225, style: .continuous))
        }
    }
}

/// Pieces of the player's own title picture (500 x 375 pixels).
enum Cutout {
    static func piece(_ image: NSImage, _ box: CGRect) -> NSImage? {
        image.cgImage(forProposedRect: nil, context: nil, hints: nil)?.cropping(to: box).map { NSImage(cgImage: $0, size: box.size) }
    }
    /// Bare planks from beside the printed labels.
    static func planks(_ image: NSImage) -> NSImage? { piece(image, CGRect(x: 360, y: 262, width: 116, height: 90)) }
    /// The picture with bare planks painted over the printed labels, for the screens that show text there.
    static func unlabeled(_ image: NSImage) -> NSImage {
        guard let whole = image.cgImage(forProposedRect: nil, context: nil, hints: nil),
              let wood = planks(image)?.cgImage(forProposedRect: nil, context: nil, hints: nil),
              let context = CGContext(data: nil, width: 500, height: 375, bitsPerComponent: 8, bytesPerRow: 0,
                                      space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue) else { return image }
        context.draw(whole, in: CGRect(x: 0, y: 0, width: 500, height: 375))
        // Mirrored, so the grain meets itself at the seam. Core Graphics counts from the bottom.
        context.translateBy(x: 249 + 116, y: 375 - 262 - 90); context.scaleBy(x: -1, y: 1)
        context.draw(wood, in: CGRect(x: 0, y: 0, width: 116, height: 90))
        return context.makeImage().map { NSImage(cgImage: $0, size: CGSize(width: 500, height: 375)) } ?? image
    }
    static func portrait(_ image: NSImage) -> NSImage? { piece(image, CGRect(x: 119, y: 135, width: 141, height: 141)) }
}

struct GameIcon: View {
    let portrait: NSImage
    var body: some View {
        GeometryReader { g in
            Image(nsImage: portrait).resizable().interpolation(.high).clipShape(RoundedRectangle(cornerRadius: g.size.width * 0.225, style: .continuous))
        }
    }
}
