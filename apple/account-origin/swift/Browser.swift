func accountOriginAuthorize(
  _ view: SessionView, _ url: String, _ callback: String,
  _ done: @escaping AccountOriginHost.SheetDone
) {
  guard let request = URL(string: url) else { return done(2, nil) }
  startAuthSignIn(view, requestUrl: request, callbackUri: callback) {
    switch $0 {
    case .callback(let returned): done(0, returned)
    case .cancelled: done(1, nil)
    case .refused, .failed: done(2, nil)
    }
  }
}
