import UIKit

/// A scene can receive its first item while the collection is still opening.
@MainActor private final class PendingShortcut {
  static let key = unsafeBitCast(PendingShortcut.self, to: UnsafeRawPointer.self)
}

@MainActor func connectShortcut(_ screen: IconScreen, _ options: UIScene.ConnectionOptions) {
  if let item = options.shortcutItem { screen.keepShortcut(item) }
}

@MainActor func openingShortcut(_ screen: IconScreen, _ fallback: String) -> String {
  let key = PendingShortcut.key
  guard let item = objc_getAssociatedObject(screen, key) as? UIApplicationShortcutItem else {
    return fallback
  }
  objc_setAssociatedObject(screen, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  holdIconRow(screen, item)
  return item.userInfo?["url"] as? String ?? fallback
}

extension IconScreen {
  fileprivate func keepShortcut(_ item: UIApplicationShortcutItem) {
    objc_setAssociatedObject(self, PendingShortcut.key, item, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  @objc func windowScene(
    _ windowScene: UIWindowScene, performActionFor item: UIApplicationShortcutItem,
    completionHandler: @escaping (Bool) -> Void
  ) {
    let url = item.userInfo?["url"] as? String
    guard let mounted else {
      guard url != nil || item.userInfo?["button"] is String else {
        return completionHandler(false)
      }
      keepShortcut(item)
      return completionHandler(true)
    }
    if pressIconRow(self, item) { return completionHandler(true) }
    if let url { mounted.open(url) }
    completionHandler(url != nil)
  }
}
