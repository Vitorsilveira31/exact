@MainActor
func passwordSheet(
  _ window: NSWindow, _ service: String, _ finish: @escaping (String?, String?) -> Void
) -> AuthSheet {
  let alert = NSAlert()
  alert.messageText = "Sign in to \(service)"
  let submit = alert.addButton(withTitle: "Sign in")
  submit.isEnabled = false
  alert.addButton(withTitle: "Cancel")
  let user = NSTextField(frame: NSRect(x: 0, y: 32, width: 280, height: 24))
  let password = NSSecureTextField(frame: NSRect(x: 0, y: 0, width: 280, height: 24))
  user.placeholderString = "User name"
  password.placeholderString = "Password"
  let fields = NSView(frame: NSRect(x: 0, y: 0, width: 280, height: 56))
  fields.addSubview(user)
  fields.addSubview(password)
  alert.accessoryView = fields
  alert.window.initialFirstResponder = user
  user.nextKeyView = password
  let edits = PasswordEdits {
    submit.isEnabled = !user.stringValue.isEmpty && !password.stringValue.isEmpty
  }
  user.delegate = edits
  password.delegate = edits
  let clear = {
    user.stringValue = ""
    password.stringValue = ""
    edits.update()
  }
  return PasswordSheet(
    show: {
      guard window.attachedSheet == nil else { return false }
      alert.beginSheetModal(for: window) { response in
        let values = (user.stringValue, password.stringValue)
        clear()
        if response == .alertFirstButtonReturn {
          finish(values.0, values.1)
        } else {
          finish(nil, nil)
        }
      }
      return true
    },
    dismiss: {
      clear()
      window.endSheet(alert.window, returnCode: .cancel)
    })
}

private final class PasswordEdits: NSObject, NSTextFieldDelegate {
  let update: () -> Void
  init(_ update: @escaping () -> Void) { self.update = update }
  func controlTextDidChange(_ notification: Notification) { update() }
}
