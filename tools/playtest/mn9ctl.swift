import AppKit
import CoreGraphics

// mn9ctl win | activate | key <vk> [hold_ms] | seq "<vk>:<ms> <vk>:<ms> ..." (ms = hold, gap 120 ms)
func app() -> NSRunningApplication? {
    NSWorkspace.shared.runningApplications.first { ($0.executableURL?.lastPathComponent ?? "") == "MN9Game" }
}

func window(_ pid: pid_t) -> Int? {
    let list = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as? [[String: Any]] ?? []
    return list.first { ($0[kCGWindowOwnerPID as String] as? pid_t) == pid && ($0[kCGWindowLayer as String] as? Int) == 0 }?[kCGWindowNumber as String] as? Int
}

func press(_ a: NSRunningApplication, _ vk: CGKeyCode, _ hold: UInt32) {
    let src = CGEventSource(stateID: .hidSystemState)
    CGEvent(keyboardEventSource: src, virtualKey: vk, keyDown: true)?.postToPid(a.processIdentifier)
    usleep(hold * 1000)
    CGEvent(keyboardEventSource: src, virtualKey: vk, keyDown: false)?.postToPid(a.processIdentifier)
}

let args = CommandLine.arguments
guard let a = app() else { print("not running"); exit(1) }
switch args.count > 1 ? args[1] : "" {
case "win": print(window(a.processIdentifier) ?? -1)
case "activate": a.activate(options: [.activateIgnoringOtherApps]); usleep(300_000)
case "key":
    a.activate(options: [.activateIgnoringOtherApps]); usleep(200_000)
    press(a, CGKeyCode(args[2])!, args.count > 3 ? UInt32(args[3])! : 80)
case "seq":
    a.activate(options: [.activateIgnoringOtherApps]); usleep(200_000)
    for step in args[2].split(separator: " ") {
        let p = step.split(separator: ":")
        press(a, CGKeyCode(p[0])!, p.count > 1 ? UInt32(p[1])! : 80)
        usleep(120_000)
    }
default: print("usage: win | activate | key <vk> [ms] | seq \"vk:ms ...\"")
}
