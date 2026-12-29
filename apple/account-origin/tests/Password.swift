import AppKit

final class SessionView: NSView {}
enum AccountOriginHost {
  typealias SheetDone = (Int32, String?) -> Void
}

@main struct Check {
  @MainActor static func main() {
    _ = NSApplication.shared
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 400, height: 300),
      styleMask: [.titled], backing: .buffered, defer: false)
    let view = SessionView()
    window.contentView = view
    window.orderFront(nil)
    defer { window.orderOut(nil) }
    var answers: [(Int32, String?)] = []
    func open() -> NSWindow {
      accountOriginAuthorize(view, "https://login.example:8443/token", "") {
        answers.append(($0, $1))
      }
      return window.attachedSheet!
    }
    func descendants(_ view: NSView) -> [NSView] {
      [view] + view.subviews.flatMap(descendants)
    }
    let sheet = open()
    let fields = descendants(sheet.contentView!).compactMap { $0 as? NSTextField }
    precondition(fields.contains { $0.stringValue.contains("login.example:8443") })
    let user = fields.first { $0.placeholderString == "User name" }!
    let password = fields.compactMap { $0 as? NSSecureTextField }.first!
    let submit = descendants(sheet.contentView!).compactMap { $0 as? NSButton }.first {
      $0.title == "Sign in"
    }!
    func edit(_ field: NSTextField, _ text: String) {
      field.stringValue = text
      NotificationCenter.default.post(name: NSControl.textDidChangeNotification, object: field)
    }
    precondition(!submit.isEnabled)
    edit(user, "person")
    precondition(!submit.isEnabled)
    edit(password, "sample")
    precondition(submit.isEnabled)
    edit(password, "")
    precondition(!submit.isEnabled)
    edit(password, "sample")
    window.endSheet(sheet, returnCode: .alertFirstButtonReturn)
    let deadline = Date().addingTimeInterval(15)
    while answers.isEmpty && Date() < deadline {
      RunLoop.main.run(mode: .default, before: deadline)
    }
    precondition(answers.count == 1 && answers[0].0 == 0 && answers[0].1 == "person\0sample")
    precondition(password.stringValue.isEmpty && user.stringValue.isEmpty)
    for pair in [("a\0b", "sample"), ("person", "a\0b")] {
      let invalid = open()
      let controls = descendants(invalid.contentView!).compactMap { $0 as? NSTextField }
      controls.first { $0.placeholderString == "User name" }!.stringValue = pair.0
      controls.first { $0 is NSSecureTextField }!.stringValue = pair.1
      let count = answers.count
      window.endSheet(invalid, returnCode: .alertFirstButtonReturn)
      while answers.count == count && Date() < deadline {
        RunLoop.main.run(mode: .default, before: deadline)
      }
      precondition(answers.count == count + 1 && answers.last!.0 == 2 && answers.last!.1 == nil)
    }
    _ = open()
    closeAuthHost(view)
    precondition(answers.count == 4 && answers[3].0 == 1 && answers[3].1 == nil)
  }
}
