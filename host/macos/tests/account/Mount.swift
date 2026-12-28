import AppKit

// Drive the real window swap with two different engine handles. Keep the old view alive
// through the second mount so relying on deinit to retire its editor fails this check.
@main @MainActor
final class ExactMacAppDelegate: NSObject, NSApplicationDelegate {
  private var sessionView: SessionView?
  func replacePrimarySession(_ view: SessionView) { sessionView = view }

  static func main() {
    let app = NSApplication.shared
    let delegate = ExactMacAppDelegate()
    app.delegate = delegate
    let frame = NSRect(x: 0, y: 0, width: 400, height: 640)
    let window = ExactWindow(
      contentRect: frame, styleMask: .titled, backing: .buffered, defer: true)
    let initial = SessionView(planData: Data(), startURL: "/", frame: frame)
    window.contentView = initial
    window.sessionView = initial
    MacAccountStartup.begin(in: initial)
    if CommandLine.arguments.contains("unsigned") {
      precondition(initial.refusal == macAccountSigningRemedy && initial.mount == 0)
      let label = initial.originStartupStorage as? NSTextField
      precondition(label?.stringValue == macAccountSigningRemedy)
      return
    }
    guard let host = initial.originStartupStorage as? AccountOriginHost else {
      fatalError("no account host")
    }
    let first = window.sessionView!
    precondition(initial.retired && first.mount == 1 && first.window === window)
    host.onMount(UnsafeMutableRawPointer(bitPattern: 2))
    let second = window.sessionView!
    guard first.retired else { exit(2) }
    precondition(second !== first && second.mount == 2)
    precondition(window.contentView === second && delegate.sessionView === second)
    precondition(second.originStartupStorage === host && window.initialFirstResponder === second)
    host.onUpdate()
    precondition(second.updates == 1 && first.updates == 0)
    var results: [Int32] = []
    let authorize = {
      host.onAuthorize("https://example.org", "app:/oauth") { status, _ in
        results.append(status)
      }
    }
    authorize()
    precondition(second.asked && !first.asked && results == [0])
    second.teardownForTermination()
    authorize()
    precondition(results == [0, 1])
  }
}
