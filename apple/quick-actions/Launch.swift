import UIKit

extension UIApplicationShortcutItem {
  /// The address of a link, of the page that owns a button, or of an item in Info.plist.
  fileprivate var location: String? { userInfo?["url"] as? String }
}

@MainActor func quickActionLocation(
  _ screen: ScreenController, _ options: UIScene.ConnectionOptions
) -> String? {
  guard let item = options.shortcutItem else { return nil }
  holdIconRow(screen, item)
  return item.location
}

extension SceneDelegate {
  @objc func windowScene(
    _ windowScene: UIWindowScene, performActionFor item: UIApplicationShortcutItem,
    completionHandler: @escaping (Bool) -> Void
  ) {
    guard let screen = window?.rootViewController as? ScreenController else {
      return completionHandler(false)
    }
    if pressIconRow(screen, item) { return completionHandler(true) }
    item.location.map(screen.open)
    completionHandler(item.location != nil)
  }
}
