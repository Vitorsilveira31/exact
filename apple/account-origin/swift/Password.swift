@MainActor
func accountOriginAuthorize(
  _ view: SessionView, _ endpoint: String, _ callback: String,
  _ done: @escaping AccountOriginHost.SheetDone
) {
  guard callback.isEmpty, let window = view.window,
    let url = URL(string: endpoint), let host = url.host
  else { return done(2, nil) }
  let service = host + (url.port.map { ":\($0)" } ?? "")
  authHost(view).present(done: { outcome in
    switch outcome {
    case .callback(let fields): done(0, fields)
    case .cancelled: done(1, nil)
    case .failed, .refused: done(2, nil)
    }
  }) { finish in
    passwordSheet(window, service) { user, password in
      guard let user, let password else { return finish(.cancelled) }
      guard !user.isEmpty, !password.isEmpty, !user.utf8.contains(0), !password.utf8.contains(0)
      else { return finish(.failed(0)) }
      finish(.callback(user + "\0" + password))
    }
  }
}

private final class PasswordSheet: AuthSheet {
  let show: () -> Bool
  let dismiss: () -> Void
  init(show: @escaping () -> Bool, dismiss: @escaping () -> Void) {
    self.show = show
    self.dismiss = dismiss
  }
  func start() -> Bool { show() }
  func cancel() { dismiss() }
}
