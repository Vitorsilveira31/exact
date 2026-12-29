import UIKit

/// The scene of an account app that takes shares. A change of login replaces the view and does
/// not carry over what the app persisted, so a person who signs in from the page of a share gets
/// that page again.
@MainActor
final class AccountShare: AccountOriginStartup {
  /// The page of the share, from the pump that commits the login until the login's view opens.
  private var page: String?

  override func origin(
    _ area: CGRect, _ adapt: (inout AccountOriginEntries) -> Void = { _ in }
  ) -> AccountOriginHost {
    super.origin(area) { entries in
      adapt(&entries)
      let pump = entries.pump
      entries.pump = { [weak self] origin in
        // The pump retires the view of a login that changes.
        let signedOut = exact_account_origin_login(origin) == 1
        let page = signedOut ? self?.mounted.flatMap(sharePage) : nil
        let changed = pump(origin)
        if exact_account_origin_login(origin) != 2 {
          self?.page = nil
        } else if signedOut {
          self?.page = page
        }
        return changed
      }
    }
  }

  override func mount(
    _ session: UnsafeMutableRawPointer?, at url: String = "exact3:///",
    pictures: ((AnyObject) -> Void)? = nil
  ) {
    let shared = page
    super.mount(session, at: shared ?? url, pictures: pictures)
    // A login shows no view until its records are read.
    guard mounted != nil else { return }
    page = nil
    // The next foreground entry opens a share that arrived meanwhile, so that it does not cover this one.
    if shared == nil { receiveSharedText(self, foreground: false) }
  }

  // https://developer.apple.com/documentation/uikit/uiscenedelegate/scenewillenterforeground(_:)
  func sceneWillEnterForeground(_ scene: UIScene) {
    receiveSharedText(self, foreground: true)
  }
}

/// Where `view` is, if its address carries a share: the route of shares with a part that is not
/// empty.
@MainActor
private func sharePage(_ view: SessionView) -> String? {
  guard let session = view.session else { return nil }
  let url = stringBytes { exact_session_url(session, $0) }
  let path = { (url: String) in url.prefix { $0 != "?" } }
  guard path(url) == path(sharePrefix) else { return nil }
  let names = shareNames.map(\.removingPercentEncoding)
  let query = URLComponents(string: url)?.queryItems ?? []
  return query.contains { names.contains($0.name) && $0.value?.isEmpty == false } ? url : nil
}
