import AppKit
let fm = FileManager.default
let user = fm.homeDirectoryForCurrentUser
let base = Bundle.main.bundleURL.deletingLastPathComponent().resolvingSymlinksInPath()
let app = base.appendingPathComponent("isolated-test/The Movies - Superstar.app")
let home = base.appendingPathComponent("home")
let host = base.appendingPathComponent("mac32/mac32")
let volume = URL(fileURLWithPath: "/Volumes/MoviesData", isDirectory: true)
let check = CommandLine.arguments.contains("--verify")
let debug = CommandLine.arguments.contains("--diagnostic")
func problem(_ message: String) -> Never {
    if check || debug {
        FileHandle.standardError.write(Data((message + "\n").utf8))
        exit(1)
    }
    let gui = NSApplication.shared
    gui.setActivationPolicy(.regular)
    gui.activate(ignoringOtherApps: true)
    let alert = NSAlert()
    alert.messageText = "The Movies couldn’t start"
    alert.informativeText = message
    alert.addButton(withTitle: "Close")
    alert.runModal()
    exit(1)
}
let game = app.appendingPathComponent("Contents/MacOS/The Movies - Superstar")
let frameworks = app.appendingPathComponent("Contents/Frameworks")
let guestRoot = app.resolvingSymlinksInPath()
guard guestRoot.lastPathComponent == "The Movies - Superstar.app",
      !guestRoot.path.hasPrefix("/Applications/") else {
    problem("Use a separate game bundle in isolated-test. Keep the installed copy untouched.")
}
guard fm.isExecutableFile(atPath: game.path), fm.isExecutableFile(atPath: host.path),
      fm.isWritableFile(atPath: home.path), home.resolvingSymlinksInPath().path == home.path else {
    problem("The local runtime, isolated game or save folder is missing beside The Movies.app. Keep the launcher in your checkout and follow the README.")
}
if !fm.fileExists(atPath: volume.path) && !check {
    let mount = Process()
    mount.executableURL = URL(fileURLWithPath: "/usr/bin/hdiutil")
    mount.arguments = ["attach","-readonly","-nobrowse","-noautoopen","/Applications/The Movies - Superstar Edition/MoviesData.dmg"]
    do { try mount.run(); mount.waitUntilExit() } catch { problem(error.localizedDescription) }
    guard mount.terminationStatus == 0 else { problem("Couldn’t mount MoviesData.dmg read-only.") }
}
guard fm.isReadableFile(atPath:volume.appendingPathComponent("data/intro/feral.mov").path),
      fm.isReadableFile(atPath:volume.appendingPathComponent("data/text/EN-UK/macstringdatabase.lhts").path),
      (try? volume.resourceValues(forKeys:[.volumeIsReadOnlyKey]).volumeIsReadOnly) == true else {
    problem("The original read-only MoviesData volume is unavailable.")
}
let task = Process()
task.currentDirectoryURL = volume
task.executableURL = URL(fileURLWithPath:"/usr/bin/sandbox-exec")
let policy = """
(version 1)
(allow default)(deny network*)(deny process-fork)
(deny file-write* (require-not (subpath (param "TEST"))))
(deny file-read-data (subpath "/Applications/The Movies - Superstar Edition") (subpath (param "USERROOT")))
(allow file-read-data (subpath (param "BASE")) (subpath (param "GUEST")))
"""
task.arguments = ["-D","TEST="+home.path,"-D","BASE="+base.path,"-D","USERROOT="+user.path,"-D","GUEST="+guestRoot.path,"-p",policy,host.path] +
    (check ? ["--input-test", game.path, frameworks.path] : ["-v",app.path])
var env = ProcessInfo.processInfo.environment.filter { ["PATH","USER","LOGNAME","LANG","LC_CTYPE","__CF_USER_TEXT_ENCODING"].contains($0.key) }
env["HOME"]=home.path
env["CFFIXED_USER_HOME"]=home.path
env["TMPDIR"]=home.path+"/"
env["MOVIES_TEST_TEMP"]=home.path+"/"
env["MOVIES_TEXT_IO"]="1"
task.environment=env
let pipe=Pipe()
task.standardError=pipe
task.standardOutput=pipe
do {try task.run()} catch {problem(error.localizedDescription)}
var tail=Data()
while true {
    let chunk=pipe.fileHandleForReading.availableData
    if chunk.isEmpty {break}
    if check || debug { FileHandle.standardError.write(chunk) }
    tail.append(chunk)
    if tail.count > 98304 {tail=Data(tail.suffix(65536))}
}
task.waitUntilExit()
if check {exit(task.terminationStatus)}
let lines=String(decoding:tail,as:UTF8.self).split(separator:"\n").filter{!$0.contains("unresolved ") && !$0.contains("objc:") && !$0.contains("initializer ")}
let report=lines.suffix(60).joined(separator:"\n")+"\nexit \(task.terminationStatus)\n"
try? report.write(to:home.appendingPathComponent("last-launch.txt"),atomically:true,encoding:.utf8)
if task.terminationStatus != 0 && !debug {
    let stop = lines.last(where:{$0.contains("fatal:") || $0.contains("signal ")}) ?? "See home/last-launch.txt for details."
    problem("The compatibility runtime stopped.\n\n"+String(stop))
}
exit(task.terminationStatus)
