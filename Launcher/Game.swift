import AppKit
import SwiftUI

/// Where things live, and the two jobs of the launcher: building the game and running it.
@MainActor final class Game: ObservableObject {
    enum Phase: Equatable { case needsDisc, needsTools, building, ready, playing }
    @Published var phase = Phase.needsDisc { didSet { trace("\(phase)") } }
    @Published var progress = 0.0
    @Published var step = ""
    @Published var problem: String? { didSet { if let problem { trace("problem: \(problem)") } } }
    @Published var title: NSImage? { didSet { unlabeled = title.map(Cutout.unlabeled); wearPortrait() } }
    private(set) var unlabeled: NSImage?
    @Published var outdated = false
    private var worker: Process?, waitingDisc: URL?, buildLog = "", cancelled = false

    nonisolated static let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("Deer Avenger 3D")
    static let app = support.appendingPathComponent("Game/Deer Avenger 3D.app")
    static let picture = support.appendingPathComponent("Title.bmp")
    static let saves = support.appendingPathComponent("save"), logs = support.appendingPathComponent("logs")
    private var resources: URL { Bundle.main.resourceURL! }
    private let files = FileManager.default

    /// For Launcher/test.sh.
    private func trace(_ text: String) {
        if ProcessInfo.processInfo.environment["DA3_TRACE_LAUNCHER"] != nil { FileHandle.standardError.write(Data("[launcher] \(text)\n".utf8)) }
    }

    init() { showPicture(); refresh(); keepEarlierSaves() }

    func refresh() {
        let contents = Self.app.appendingPathComponent("Contents")
        guard files.isExecutableFile(atPath: contents.appendingPathComponent("MacOS/Bambo").path) else {
            phase = .needsDisc; return
        }
        func number(_ url: URL, _ key: (Data) -> String?) -> String? { (try? Data(contentsOf: url)).flatMap(key) }
        let built = number(contents.appendingPathComponent("Resources/build.txt")) {
            String(decoding: $0, as: UTF8.self).trimmingCharacters(in: .whitespacesAndNewlines)
        }
        let current = number(resources.appendingPathComponent("port/disc.json")) {
            (try? JSONSerialization.jsonObject(with: $0) as? [String: Any])?["build"] as? String
        }
        outdated = built != current
        phase = .ready
    }

    private func showPicture() { title = NSImage(contentsOf: Self.picture) }

    /// Once a disc is known, the Dock shows its hero too.
    private func wearPortrait() {
        guard let title, let portrait = Cutout.portrait(title) else { return }
        let renderer = ImageRenderer(content: GameIcon(portrait: portrait).padding(50).frame(width: 512, height: 512))
        if let icon = renderer.nsImage { NSApp?.applicationIconImage = icon }
    }

    /// Test versions of this port kept their saves in another folder. Copy them once.
    private func keepEarlierSaves() {
        let earlier = Self.support.deletingLastPathComponent().appendingPathComponent("Deer Avenger 3D Recompiled/save")
        guard files.fileExists(atPath: earlier.path), !files.fileExists(atPath: Self.saves.path) else { return }
        try? files.createDirectory(at: Self.support, withIntermediateDirectories: true)
        try? files.copyItem(at: earlier, to: Self.saves)
    }

    // MARK: Building

    nonisolated static func toolsInstalled() -> Bool {
        func succeeds(_ tool: String, _ arguments: [String]) -> Bool {
            let p = Process()
            p.executableURL = URL(fileURLWithPath: tool); p.arguments = arguments
            p.standardOutput = FileHandle.nullDevice; p.standardError = FileHandle.nullDevice
            guard (try? p.run()) != nil else { return false }
            p.waitUntilExit()
            return p.terminationStatus == 0
        }
        // xcode-select first: the others put up Apple's install dialog when nothing is there.
        return succeeds("/usr/bin/xcode-select", ["-p"]) && succeeds("/usr/bin/xcrun", ["-f", "clang"])
            && succeeds("/usr/bin/python3", ["-c", ""])
    }

    func build(from disc: URL) {
        guard phase != .building, phase != .playing else { return }
        guard running == nil else { problem = "Quit the game first, then update it."; return }
        problem = nil
        let forced = ProcessInfo.processInfo.environment["DA3_TEST_NO_TOOLS"] != nil
        Task {
            if await Task.detached(operation: { !forced && Self.toolsInstalled() }).value { start(disc) }
            else { waitingDisc = disc; phase = .needsTools }
        }
    }

    func installTools() {
        let p = Process()
        p.executableURL = URL(fileURLWithPath: "/usr/bin/xcode-select"); p.arguments = ["--install"]
        try? p.run()
        Task {
            while phase == .needsTools {
                try? await Task.sleep(for: .seconds(4))
                if await Task.detached(operation: { Self.toolsInstalled() }).value, phase == .needsTools, let disc = waitingDisc {
                    start(disc)
                }
            }
        }
    }

    private func start(_ disc: URL) {
        let p = Process(), pipe = Pipe()
        p.executableURL = URL(fileURLWithPath: "/usr/bin/python3")
        p.arguments = ["-E", "-s", "-B", resources.appendingPathComponent("build_game.py").path, resources.path, disc.path,
                       Self.support.appendingPathComponent("Build").path, Self.app.path, Self.picture.path]
        p.standardOutput = pipe; p.standardError = pipe
        buildLog = ""; cancelled = false; progress = 0; step = "Reading the disc image"; phase = .building; worker = p
        let lines = Lines()
        pipe.fileHandleForReading.readabilityHandler = { handle in
            let data = handle.availableData
            if data.isEmpty { handle.readabilityHandler = nil; return }
            guard let text = lines.add(data) else { return }
            Task { @MainActor in text.split(separator: "\n").forEach { self.read(String($0)) } }
        }
        p.terminationHandler = { done in
            let ok = done.terminationStatus == 0 && done.terminationReason == .exit
            Task { @MainActor in
                try? await Task.sleep(for: .milliseconds(300)) // let the last lines arrive
                self.finished(ok)
            }
        }
        do { try p.run() } catch { problem = "The build couldn’t start: \(error.localizedDescription)"; refresh() }
    }

    private func read(_ line: String) {
        buildLog += line + "\n"
        let parts = line.split(separator: " ", maxSplits: 2).map(String.init)
        if line.hasPrefix("P "), parts.count == 3, let percent = Double(parts[1]) {
            withAnimation(.easeOut(duration: 0.4)) { progress = percent / 100 }
            step = parts[2]
        } else if line.hasPrefix("T ") {
            showPicture()
        } else if line.hasPrefix("E ") { problem = String(line.dropFirst(2)) }
    }

    private func finished(_ ok: Bool) {
        worker = nil
        try? files.createDirectory(at: Self.logs, withIntermediateDirectories: true)
        try? buildLog.write(to: Self.logs.appendingPathComponent("build.log"), atomically: true, encoding: .utf8)
        if cancelled { problem = nil } else if !ok, problem == nil { problem = "The build stopped unexpectedly." }
        refresh()
    }

    func cancel() { cancelled = true; worker?.terminate() }

    func remove() {
        do { try files.trashItem(at: Self.app, resultingItemURL: nil) } catch { problem = error.localizedDescription }
        refresh()
    }

    // MARK: Playing

    func play(_ settings: Settings) {
        guard phase == .ready else { return }
        problem = nil
        if let running { running.activate(); NSApp.terminate(nil); return }
        let p = Process()
        p.executableURL = Self.app.appendingPathComponent("Contents/MacOS/Bambo")
        var environment = ProcessInfo.processInfo.environment
        environment.merge(settings.environment) { $1 }
        environment["DA3_LAUNCHER"] = Bundle.main.executablePath // reopened with --crashed (Static/crash.h)
        p.environment = environment
        p.standardInput = FileHandle.nullDevice; p.standardOutput = FileHandle.nullDevice; p.standardError = FileHandle.nullDevice
        let began = Date()
        p.terminationHandler = { done in
            let failed = done.terminationReason == .uncaughtSignal || done.terminationStatus == 2 // 2: could not set up
            Task { @MainActor in self.stopped(failed, began) }
        }
        do { try p.run() } catch { problem = "The game couldn’t start: \(error.localizedDescription)"; return }
        worker = p; phase = .playing
        NSApp.yieldActivation(toApplicationWithBundleIdentifier: "deeravenger3dmac.game")
        NSApp.hide(nil)
        // From here on the game looks after itself. The wait is for one that can't even start.
        // A game from an earlier version can't reopen the launcher, so stay for that one.
        if !outdated { Task { try? await Task.sleep(for: .seconds(3)); if phase == .playing { leave() } } }
    }

    private func leave() { trace("closed"); NSApp.terminate(nil) }

    private func stopped(_ failed: Bool, _ began: Date) {
        worker = nil
        guard failed else { leave(); return }
        phase = .ready
        NSApp.unhide(nil); NSApp.activate()
        explainCrash(since: began)
    }

    /// The game of this player, if it is open. The launcher closes when a game starts, but can be opened again.
    private var running: NSRunningApplication? {
        NSRunningApplication.runningApplications(withBundleIdentifier: "deeravenger3dmac.game")
            .first { $0.bundleURL?.resolvingSymlinksInPath().path == Self.app.resolvingSymlinksInPath().path }
    }

    func explainCrash(since began: Date = .distantPast) {
        // The next start replaces game.log, so keep this one.
        let log = Self.logs.appendingPathComponent("game.log"), kept = Self.logs.appendingPathComponent("last-crash.log")
        var reason: String?
        if let written = (try? log.resourceValues(forKeys: [.contentModificationDateKey]))?.contentModificationDate, written >= began,
           let data = try? Data(contentsOf: log) {
            try? data.write(to: kept)
            reason = String(decoding: data, as: UTF8.self).split(separator: "\n").last { $0.contains("fatal: ") }?
                .components(separatedBy: "fatal: ").last
        }
        problem = "The game stopped unexpectedly. Anything since your last save may be lost."
            + (reason.map { "\n\($0.prefix(200))" } ?? "")
    }

    var ready: Bool { phase == .ready || phase == .playing }
    var busy: Bool { phase == .building || phase == .playing }
    func showLogs() { reveal(Self.logs) }
    func showSaves() { reveal(Self.saves) }
    private func reveal(_ folder: URL) {
        try? files.createDirectory(at: folder, withIntermediateDirectories: true)
        NSWorkspace.shared.open(folder)
    }
}

/// Collects output until a line is complete. Only the pipe's own queue uses it.
private final class Lines: @unchecked Sendable {
    private var pending = Data()
    func add(_ data: Data) -> String? {
        pending.append(data)
        guard let end = pending.lastIndex(of: 10) else { return nil }
        let text = String(decoding: pending[..<end], as: UTF8.self)
        pending.removeSubrange(...end)
        return text
    }
}

@MainActor final class Settings: ObservableObject {
    @AppStorage("player") var player = "Bambo"
    @AppStorage("screen") var screen = "960x720"
    @AppStorage("fps") var fps = 60
    @AppStorage("sound") var sound = true

    static var screens: [(String, String)] {
        let room = NSScreen.main?.visibleFrame.size ?? CGSize(width: 1440, height: 900)
        return [(640, 480), (800, 600), (960, 720), (1280, 960), (1600, 1200)]
            .filter { CGFloat($0.0) <= room.width && CGFloat($0.1) <= room.height }
            .map { ("\($0.0)x\($0.1)", "\($0.0) × \($0.1) window") } + [("full", "Full screen")]
    }
    /// The game keeps 19 plain characters.
    var cleanPlayer: String {
        String(player.filter { $0.isASCII && ($0.isLetter || $0.isNumber || " _-".contains($0)) }
            .trimmingCharacters(in: .whitespaces).prefix(19))
    }
    var environment: [String: String] {
        ["NFSPC_FULLSCREEN": screen == "full" ? "1" : "0", "NFSPC_WINDOW_SIZE": screen == "full" ? "960x720" : screen,
         "NFSPC_MUTE": sound ? "0" : "1", "DA3_FPS": String(fps), "DA3_PLAYER": cleanPlayer.isEmpty ? "Bambo" : cleanPlayer]
    }
}
