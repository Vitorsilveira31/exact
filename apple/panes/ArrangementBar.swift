import UIKit

struct ArrangementSettings: Decodable {
  var layout: String?
  var resolvedLayout: String { layout ?? "automatic" }
  var title: String?
  var minimization: String?
  var adjustment: String?
  var scroll: String?

  var vertical: String?
  var compression: String?
  var extended: String?
  var underOpaque: String?

  enum CodingKeys: String, CodingKey {
    case layout = "pane-layout"
    case title = "title-display"
    case minimization = "bar-minimization"
    case adjustment = "safe-area-adjustment"
    case scroll = "content-scroll"
    case vertical = "vertical-bar"
    case compression = "vertical-bar-compression"
    case extended = "extended-layout"
    case underOpaque = "extend-under-opaque-bars"
  }

  static func decode(_ payload: String, prefix: String) -> Self? {
    guard payload.hasPrefix(prefix) else { return nil }
    return try? JSONDecoder().decode(Self.self, from: Data(payload.dropFirst(prefix.count).utf8))
  }

  /// `restoration` holds the item's own setting while the page replaces it.
  @available(iOS 27.0, *)
  @MainActor func apply(
    to item: UINavigationItem, restoration: inout Int?, inheriting route: UIBarMinimization? = nil
  ) {
    var bar = item.navigationBarMinimization
    let words = minimization?.split(separator: " ") ?? []
    switch words.first {
    case "never": bar.minimizationBehavior = .never
    case "on-scroll-down": bar.minimizationBehavior = .onScrollDown
    case "on-scroll-up": bar.minimizationBehavior = .onScrollUp
    case nil: bar.minimizationBehavior = route?.minimizationBehavior ?? .automatic
    default: bar.minimizationBehavior = .automatic
    }
    switch adjustment {
    case "enabled": bar.safeAreaAdjustment = .enabled
    case "disabled": bar.safeAreaAdjustment = .disabled
    case nil: bar.safeAreaAdjustment = route?.safeAreaAdjustment ?? .automatic
    default: bar.safeAreaAdjustment = .automatic
    }
    if words.contains("at-scroll-edge") {
      if restoration == nil { restoration = bar.restorationBehavior.rawValue }
      bar.restorationBehavior = .atScrollEdge
    } else if let own = restoration {
      bar.restorationBehavior = .init(rawValue: own) ?? .automatic
      restoration = nil
    }
    if bar != item.navigationBarMinimization { item.navigationBarMinimization = bar }
  }
}

@available(iOS 27.1, *)
@MainActor
final class ArrangementBar {
  private(set) var settings: ArrangementSettings?
  private weak var selected: UIScrollView?
  private var original: (UINavigationItem.LargeTitleDisplayMode, UIBarMinimization)?
  private var restoration: Int?

  func apply(
    _ next: ArrangementSettings, to owner: UIViewController,
    primary: UIScrollView?, secondary: UIScrollView?
  ) {
    defer { settings = next }
    guard let title = next.title else {
      release(owner)
      return
    }
    let item = owner.navigationItem
    if original == nil { original = (item.largeTitleDisplayMode, item.navigationBarMinimization) }
    if next.title != settings?.title {
      switch title {
      case "large":
        owner.navigationController?.navigationBar.prefersLargeTitles = true
        item.largeTitleDisplayMode = .always
      case "inline": item.largeTitleDisplayMode = .never
      default: item.largeTitleDisplayMode = .automatic
      }
    }
    if next.minimization != settings?.minimization || next.adjustment != settings?.adjustment {
      next.apply(to: item, restoration: &restoration, inheriting: original?.1)
    }
    let scroll: UIScrollView?
    switch next.scroll {
    case "primary": scroll = primary
    case "secondary": scroll = secondary
    default: scroll = nil
    }
    if scroll !== selected || next.scroll != settings?.scroll {
      owner.setContentScrollView(scroll, for: .top)
      selected = scroll
    }
  }

  func release(_ owner: UIViewController) {
    guard let original else { return }
    owner.navigationItem.largeTitleDisplayMode = original.0
    owner.navigationItem.navigationBarMinimization = original.1
    if selected != nil { owner.setContentScrollView(nil, for: .top) }
    selected = nil
    self.original = nil
    restoration = nil
    settings = nil
  }
}
