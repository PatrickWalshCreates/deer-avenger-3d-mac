import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// Plain observable state: SwiftUI's @State needs Xcode, and this builds with the Command Line Tools.
@MainActor final class ViewState: ObservableObject {
    @Published var dropping = false
    @Published var showingControls = false
    @Published var confirmingRemoval = false
}

struct LauncherView: View {
    @ObservedObject var game: Game
    @ObservedObject var settings: Settings
    @ObservedObject var view: ViewState

    var body: some View {
        ZStack(alignment: .topLeading) {
            if let title = game.ready ? game.title : game.unlabeled {
                // The picture comes from the player's own disc.
                Image(nsImage: title).resizable().interpolation(.high).frame(width: 760, height: 570).accessibilityLabel("Deer Avenger 3D")
            } else {
                DrawnTitle().accessibilityElement().accessibilityLabel("Deer Avenger 3D")
            }
            if view.dropping && !game.busy {
                RoundedRectangle(cornerRadius: 8).strokeBorder(Palette.gold, lineWidth: 5).frame(width: 760, height: 570).allowsHitTesting(false)
            }
            boards
            notices
        }
        .frame(width: 760, height: 570)
        .background(Palette.night)
        .preferredColorScheme(.dark)
        .tint(Palette.gold)
        .onDrop(of: [.fileURL], isTargeted: $view.dropping) { items in
            guard !game.busy, let item = items.first else { return false }
            _ = item.loadObject(ofClass: URL.self) { url, _ in
                if let url { Task { @MainActor in game.build(from: url) } }
            }
            return true
        }
        .sheet(isPresented: $view.showingControls) { Controls() }
        .confirmationDialog("Move the built game to the Trash?", isPresented: $view.confirmingRemoval) {
            Button("Move to Trash", role: .destructive) { game.remove() }
        } message: { Text("Your saves are kept. You can build the game again from your disc image.") }
    }

    // MARK: Boards

    // The title picture's wooden boards carry the labels of the original setup window. When the game
    // is ready its controls sit there. Before that the labels are painted over, the right board holds text and the left one the next step.
    @ViewBuilder private var boards: some View {
        switch game.phase {
        case .needsDisc:
            message("Load your disc", "Choose an ISO image of your own Deer Avenger 3D CD, or drop it here. The game is then built on this Mac in a minute or two.")
            bigButton("CHOOSE DISC", chooseDisc)
        case .needsTools:
            message("One download first", "Building needs Apple’s free Command Line Tools. Install them, and the build starts by itself.")
            Plank(title: "Cancel", icon: "xmark") { game.refresh() }.board(43, 382, 122, 47)
            bigButton("GET TOOLS", game.installTools)
        case .building:
            VStack(alignment: .leading, spacing: 9) {
                Carved(text: "Loading…", size: 28)
                ProgressView(value: game.progress).progressViewStyle(.linear).tint(Palette.gold).accessibilityLabel(game.step)
                HStack {
                    Text(game.step); Spacer(minLength: 4); Text("\(Int(game.progress * 100))%").monospacedDigit()
                }.font(.system(size: 13, weight: .semibold)).foregroundStyle(.white).shadow(color: .black, radius: 1, y: 1)
            }.padding(.horizontal, 14).board(Boards.rightWood.minX, Boards.rightWood.minY, Boards.rightWood.width, Boards.rightWood.height)
            Plank(title: "Cancel", icon: "xmark") { game.cancel() }.board(43, 382, 122, 47)
        case .ready, .playing: controls
        }
    }

    private func message(_ title: String, _ text: String) -> some View {
        VStack(alignment: .leading, spacing: 7) {
            Carved(text: title, size: 24)
            Text(text).font(.system(size: 13, weight: .semibold)).foregroundStyle(.white).shadow(color: .black, radius: 1, y: 1)
                .fixedSize(horizontal: false, vertical: true)
        }.padding(.horizontal, 12).frame(maxWidth: .infinity, alignment: .leading)
            .board(Boards.rightWood.minX, Boards.rightWood.minY, Boards.rightWood.width, Boards.rightWood.height)
    }

    private func bigButton(_ title: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title).font(.system(size: title.count > 7 ? 29 : 40, weight: .black)).fontWidth(.compressed).kerning(0.8)
                .multilineTextAlignment(.center).foregroundStyle(Palette.night).frame(width: 114, height: 92)
                .background(RoundedRectangle(cornerRadius: 8, style: .continuous).fill(Palette.gold).shadow(color: .black.opacity(0.5), radius: 5, y: 2))
                .contentShape(Rectangle())
        }.buttonStyle(.plain).keyboardShortcut(.defaultAction).accessibilityLabel(title.capitalized).board(43, 434, 122, 100)
    }

    private var controls: some View {
        ZStack(alignment: .topLeading) {
            TextField("Bambo", text: $settings.player).textFieldStyle(.roundedBorder)
                .accessibilityLabel("Name").board(546, 401, 172, 40)
            Picker("Display", selection: $settings.screen) {
                ForEach(Settings.screens, id: \.0) { Text($0.1).tag($0.0) }
            }.labelsHidden().frame(maxWidth: .infinity, alignment: .leading).board(546, 446, 172, 40)
            Picker("Frame rate", selection: $settings.fps) {
                ForEach([30, 60, 120], id: \.self) { Text("\($0) fps").tag($0) }
            }.labelsHidden().frame(maxWidth: .infinity, alignment: .leading).board(546, 493, 172, 40)
            Plank(title: settings.sound ? "Sound On" : "Sound Off", icon: settings.sound ? "speaker.wave.2.fill" : "speaker.slash.fill") {
                settings.sound.toggle()
            }.board(43, 328, 122, 52)
            Menu {
                Button("Controls…") { view.showingControls = true }
                Divider()
                Button("Show Saves") { game.showSaves() }
                Button("Show Logs") { game.showLogs() }
                Divider()
                Button("Build Again from Disc Image…", action: chooseDisc)
                Button("Remove Built Game…") { view.confirmingRemoval = true }
            } label: { PlankLabel(title: "More", icon: "ellipsis") }
                .menuStyle(.button).buttonStyle(.plain).menuIndicator(.hidden).board(43, 382, 122, 47)
            bigButton(game.phase == .playing ? "PLAYING" : "PLAY") { game.play(settings) }
        }
        .controlSize(.large)
        .disabled(game.phase == .playing)
    }

    /// Messages lie over the top of the picture, clear of the boards.
    private var notices: some View {
        VStack(spacing: 8) {
            if let problem = game.problem {
                ProblemBar(text: problem, dismiss: { game.problem = nil }, logs: game.showLogs).notice()
            }
            if game.outdated {
                HStack {
                    Text("This launcher can build a newer version of the game. Your saves are kept.")
                    Spacer(minLength: 8)
                    Button("Update from Disc Image…", action: chooseDisc)
                }.notice()
            }
            Spacer()
        }.padding(12)
    }

    private func chooseDisc() {
        let panel = NSOpenPanel()
        panel.message = "Choose an ISO image of your Deer Avenger 3D disc"
        panel.prompt = "Build Game"
        panel.allowedContentTypes = ["iso", "cdr"].compactMap { UTType(filenameExtension: $0) }
        if panel.runModal() == .OK, let url = panel.url { game.build(from: url) }
    }
}

extension View {
    /// Centers a control on a board of the title picture, given in window points.
    func board(_ x: CGFloat, _ y: CGFloat, _ width: CGFloat, _ height: CGFloat) -> some View {
        frame(width: width, height: height).offset(x: x, y: y)
    }
    func notice() -> some View {
        padding(12).background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Palette.night.opacity(0.94)))
    }
}

struct PlankLabel: View {
    let title: String, icon: String
    var body: some View {
        Label(title, systemImage: icon).font(.system(size: 14, weight: .bold)).foregroundStyle(.white)
            .shadow(color: .black, radius: 1, y: 1).frame(maxWidth: .infinity, maxHeight: .infinity).contentShape(Rectangle())
    }
}

struct Plank: View {
    let title: String, icon: String, action: () -> Void
    var body: some View { Button(action: action) { PlankLabel(title: title, icon: icon) }.buttonStyle(.plain) }
}

/// Raised wooden letters, like the game's own Loading sign.
struct Carved: View {
    let text: String, size: CGFloat
    var body: some View {
        Text(text.uppercased()).font(.custom("Rockwell-Bold", size: size)).foregroundStyle(Color(red: 0.86, green: 0.70, blue: 0.54))
            .shadow(color: .white.opacity(0.35), radius: 0, x: -0.7, y: -0.7).shadow(color: .black.opacity(0.9), radius: 1.5, x: 2, y: 2)
            .lineLimit(1).minimumScaleFactor(0.7)
    }
}

struct ProblemBar: View {
    let text: String, dismiss: () -> Void, logs: () -> Void
    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(Palette.blood).accessibilityHidden(true)
            Text(text).fixedSize(horizontal: false, vertical: true).textSelection(.enabled)
            Spacer(minLength: 0)
            Button("Show Logs", action: logs)
            Button("Dismiss", systemImage: "xmark", action: dismiss).labelStyle(.iconOnly)
        }
    }
}

struct Controls: View {
    @Environment(\.dismiss) private var dismiss
    private let rows = [("In the cabin", [("↑ ↓ ← →", "Walk and turn"), ("Click", "Use what you point at: calendar, weapon rack, TV, Hunt door"), ("↓", "Step back from what you are looking at")]),
                        ("On a hunt", [("Click", "The crosshair icon to take aim, then to fire"), ("Mouse", "Aim"), ("↑ ↓ ← →", "Move"), ("Shift", "Hold to slow down"), ("Right-click", "While aiming: the scope, if the gun has one, then stop aiming"),
                                      ("C, L", "Call, lure"), ("1, 2, 3", "Tracking, magnet and atomic fart"), ("Delete", "Back to the cabin, or keep playing")]),
                        ("Anywhere", [("F1", "Settings, sound and controls. The hunt waits meanwhile"), ("Esc", "Skip a video, or ask to quit (Y or N)"), ("⌘Q", "Quit at once")])]
    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("Controls").font(.title2.bold())
            ForEach(rows, id: \.0) { section in
                VStack(alignment: .leading, spacing: 7) {
                    Text(section.0).font(.headline).foregroundStyle(Palette.gold)
                    ForEach(section.1, id: \.1) { row in
                        HStack(alignment: .firstTextBaseline) {
                            Text(row.0).fontWeight(.semibold).frame(width: 96, alignment: .leading)
                            Text(row.1)
                        }
                    }
                }
            }
            HStack { Spacer(); Button("Done") { dismiss() }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 470)
    }
}

@MainActor final class AppDelegate: NSObject, NSApplicationDelegate {
    static let shared = AppDelegate()
    var game: Game!
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { game.phase != .playing }
    @objc func about(_ sender: Any?) {
        let text = "By PatrickWalshCreates. Built with the original NFS Classics for Apple Silicon project by Oleksandr Kostenko (sanyokkua), with inspiration from my father and guidance from a very helpful AI."
        let style = NSMutableParagraphStyle(); style.alignment = .center
        NSApp.orderFrontStandardAboutPanel(options: [.credits: NSAttributedString(string: text, attributes: [
            .font: NSFont.systemFont(ofSize: NSFont.smallSystemFontSize), .foregroundColor: NSColor.labelColor, .paragraphStyle: style])])
    }
    func applicationWillTerminate(_ note: Notification) { if game.phase == .building { game.cancel() } }
    func application(_ app: NSApplication, open urls: [URL]) { if let disc = urls.first { game.build(from: disc) } }
}

// Helpers: --icon <png> draws the app icon, --shot <png> [phase] draws the window.
@MainActor func write<V: View>(_ view: V, _ size: CGSize, _ scale: CGFloat, _ path: String) {
    let host = NSHostingView(rootView: view.frame(width: size.width, height: size.height))
    host.frame = CGRect(origin: .zero, size: size)
    let off = NSWindow(contentRect: host.frame, styleMask: .borderless, backing: .buffered, defer: false)
    off.contentView = host; off.backgroundColor = .clear; off.appearance = NSAppearance(named: .darkAqua)
    RunLoop.main.run(until: Date().addingTimeInterval(0.6))
    let image = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(size.width * scale), pixelsHigh: Int(size.height * scale), bitsPerSample: 8,
                                 samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    image.size = size
    host.cacheDisplay(in: host.bounds, to: image)
    try! image.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: path))
}

@MainActor func launch() {
    let app = NSApplication.shared
    let arguments = CommandLine.arguments
    if arguments.count > 2, ["--icon", "--game-icon", "--shot"].contains(arguments[1]) { app.setActivationPolicy(.prohibited) }
    if arguments.count > 2, arguments[1] == "--icon" {
        write(AppMark().padding(100), CGSize(width: 1024, height: 1024), 1, arguments[2]); exit(0)
    }
    if arguments.count > 3, arguments[1] == "--game-icon" {
        // The builder uses this for the finished game's icon: Bambo's portrait from the player's disc.
        guard let art = NSImage(contentsOfFile: arguments[2]), let portrait = Cutout.portrait(art) else { exit(1) }
        write(GameIcon(portrait: portrait).padding(100), CGSize(width: 1024, height: 1024), 1, arguments[3]); exit(0)
    }
    let game = Game(), settings = Settings(), view = ViewState()
    if arguments.count > 2, arguments[1] == "--shot" {
        switch arguments.count > 3 ? arguments[3] : "" {
        case "building": game.phase = .building; game.progress = 0.62; game.step = "Compiling the game"
        case "tools": game.phase = .needsTools
        case "problem": game.problem = "This is a different release of Deer Avenger 3D. Only the original English disc is supported."
        case "jungle": write(Jungle(), CGSize(width: 1600, height: 1000), 1, arguments[2]); exit(0)
    case "controls": write(Controls().background(Palette.night), CGSize(width: 470, height: 560), 2, arguments[2]); exit(0)
        default: break
        }
        if arguments.count > 4 { game.title = NSImage(contentsOfFile: arguments[4]) }
    write(LauncherView(game: game, settings: settings, view: view), CGSize(width: 760, height: 570), 2, arguments[2]); exit(0)
    }
    AppDelegate.shared.game = game
    app.delegate = AppDelegate.shared
    app.setActivationPolicy(.regular)
    let bar = NSMenu()
    func submenu(_ title: String, _ items: [NSMenuItem]) {
        let item = NSMenuItem(), menu = NSMenu(title: title)
        items.forEach(menu.addItem); item.submenu = menu; bar.addItem(item)
    }
    submenu("Deer Avenger 3D", [
        NSMenuItem(title: "About Deer Avenger 3D", action: #selector(AppDelegate.about(_:)), keyEquivalent: ""), .separator(),
        NSMenuItem(title: "Hide Deer Avenger 3D", action: #selector(NSApplication.hide(_:)), keyEquivalent: "h"),
        NSMenuItem(title: "Quit Deer Avenger 3D", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")])
    submenu("Edit", [NSMenuItem(title: "Cut", action: #selector(NSText.cut(_:)), keyEquivalent: "x"),
                     NSMenuItem(title: "Copy", action: #selector(NSText.copy(_:)), keyEquivalent: "c"),
                     NSMenuItem(title: "Paste", action: #selector(NSText.paste(_:)), keyEquivalent: "v"),
                     NSMenuItem(title: "Select All", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")])
    submenu("Window", [NSMenuItem(title: "Minimize", action: #selector(NSWindow.performMiniaturize(_:)), keyEquivalent: "m"),
                       NSMenuItem(title: "Close", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")])
    app.mainMenu = bar
    let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 760, height: 570),
                          styleMask: [.titled, .closable, .miniaturizable], backing: .buffered, defer: false)
    window.title = "Deer Avenger 3D"
    window.isReleasedWhenClosed = false
    window.contentView = NSHostingView(rootView: LauncherView(game: game, settings: settings, view: view))
    window.center()
    window.makeKeyAndOrderFront(nil)
    app.activate()
    if let i = arguments.firstIndex(of: "--build"), arguments.count > i + 1 { game.build(from: URL(fileURLWithPath: arguments[i + 1])) }
    if arguments.contains("--play") { game.play(settings) }
    if arguments.contains("--crashed") { game.explainCrash() }
    app.run()
}
MainActor.assumeIsolated { launch() }
