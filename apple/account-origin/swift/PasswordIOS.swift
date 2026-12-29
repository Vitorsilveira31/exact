@MainActor
func passwordSheet(
  _ window: UIWindow, _ service: String, _ finish: @escaping (String?, String?) -> Void
) -> AuthSheet {
  let alert = UIAlertController(
    title: "Sign in to \(service)", message: nil, preferredStyle: .alert)
  alert.addTextField {
    $0.placeholder = "User name"
    $0.textContentType = .username
    $0.autocapitalizationType = .none
    $0.autocorrectionType = .no
  }
  alert.addTextField {
    $0.placeholder = "Password"
    $0.isSecureTextEntry = true
    $0.textContentType = .password
  }
  let fields = alert.textFields!
  let clear = { fields.forEach { $0.text = nil } }
  alert.addAction(
    UIAlertAction(title: "Cancel", style: .cancel) { _ in
      clear()
      finish(nil, nil)
    })
  let submit = UIAlertAction(title: "Sign in", style: .default) { _ in
    let user = fields[0].text
    let password = fields[1].text
    clear()
    finish(user, password)
  }
  submit.isEnabled = false
  alert.addAction(submit)
  for field in fields {
    field.addAction(
      UIAction { [weak alert, weak submit] _ in
        submit?.isEnabled = alert?.textFields?.allSatisfy { !($0.text ?? "").isEmpty } == true
      }, for: .editingChanged)
  }
  var cancelled = false
  return PasswordSheet(
    show: {
      guard var owner = window.rootViewController else { return false }
      while let next = owner.presentedViewController {
        guard !next.isBeingDismissed else { return false }
        owner = next
      }
      owner.present(alert, animated: true) {
        if cancelled { alert.dismiss(animated: false) }
      }
      return true
    },
    dismiss: {
      clear()
      cancelled = true
      if !alert.isBeingPresented { alert.dismiss(animated: false) }
    })
}
