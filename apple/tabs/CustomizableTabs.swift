import UIKit

struct TabPolicy: Equatable {
  let scope: String
  let key: String
  let placement: String

  init(_ fields: (String, String, String)) {
    (scope, key, placement) = fields
  }

  func sameDestination(as other: Self?, search: Bool) -> Bool {
    scope == other?.scope && (search || key == other?.key)
  }
}

@available(iOS 18.0, *)
@MainActor func editableTab(
  _ host: TabBarHost, _ controller: UITabBarController, _ spec: TabBarHost.ItemSpec,
  _ title: String, _ image: UIImage?, _ page: UIViewController
) -> UITab? {
  guard let policy = spec.policy else { return nil }
  // Keep authored keys disjoint from the reserved UISearchTab identifier.
  let tab = UITab(title: title, image: image, identifier: "exact.destination.\(policy.key)") { _ in
    page
  }
  policy.apply(to: tab)
  return tab
}

extension TabPolicy {
  @available(iOS 18.0, *)
  @MainActor func apply(to tab: UITab) {
    let words = placement.utf8.split { byte in
      byte == 32 || byte == 9 || byte == 10 || byte == 12 || byte == 13
    }.map { String(decoding: $0, as: UTF8.self) }
    switch words.first {
    case "fixed": tab.preferredPlacement = .fixed
    case "optional": tab.preferredPlacement = .optional
    case "movable": tab.preferredPlacement = .movable
    case "pinned": tab.preferredPlacement = .pinned
    case "sidebar-only": tab.preferredPlacement = .sidebarOnly
    default: tab.preferredPlacement = .default
    }
    tab.isHiddenByDefault = words.contains("hidden-by-default")
    tab.allowsHiding = tab.isHiddenByDefault || words.contains("hideable")
  }
}
