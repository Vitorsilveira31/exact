import UIKit

// Custom containers forward to UIKit's own tab and navigation controllers.
class WindowScreen: LaunchScreen {
  @available(iOS 27.1, *)
  override var childForPreferredVerticalBarBehavior: UIViewController? {
    children.first { $0 is UITabBarController } ?? children.first { $0 is UINavigationController }
  }
}

@MainActor func makeTabSlot(_ host: SessionView) -> UIViewController { RouteTabSlot() }

private final class RouteTabSlot: UIViewController {
  @available(iOS 27.1, *)
  override var childForPreferredVerticalBarBehavior: UIViewController? { children.first }
}

@MainActor func makeRoutePage(_ host: SessionView) -> UIViewController { RoutePage() }

private final class RoutePage: UIViewController {
  private var verticalDisabled = false
  private var configured = false

  @available(iOS 27.1, *)
  override var preferredVerticalBarBehavior: UIVerticalBarBehavior {
    verticalDisabled ? .disabled : super.preferredVerticalBarBehavior
  }

  @available(iOS 27.0, *)
  func install(_ settings: ArrangementSettings?) {
    guard settings != nil || configured else { return }
    configured = settings != nil
    let bar = settings ?? ArrangementSettings()
    bar.apply(to: navigationItem)
    guard #available(iOS 27.1, *) else { return }
    let preference: UIVerticalBarCompressionBehavior
    switch bar.compression {
    case "prefers-bar-items": preference = .prefersBarItems
    case "prefers-tab-bar": preference = .prefersTabBar
    default: preference = .automatic
    }
    if navigationItem.verticalBarCompressionBehavior != preference {
      navigationItem.verticalBarCompressionBehavior = preference
    }
    let disabled = bar.vertical == "disabled"
    if disabled != verticalDisabled {
      verticalDisabled = disabled
      setNeedsUpdateOfVerticalBarConfiguration()
    }
  }
}

// A route's own item follows its visit. The title and the nominated
// content scroll view stay with the normal navigation projection.
@MainActor
func syncRouteBarSettings(_ host: SessionView, _ revision: Revision, _ moved: Bool) {
  guard #available(iOS 27.0, *), let scene = host.snapshot else { return }
  func apply(_ node: UInt32) {
    guard let entry = host.entryByNode[node], let page = host.controllers[entry.visit] as? RoutePage
    else { return }
    guard let _: ExactSceneNativeViewData = scene.row(node, .nativeviewdata) else {
      page.install(nil)
      return
    }
    let payload = stringBytes {
      exact_snapshot_side_text(scene.raw, SceneTable.nativeviewdata.rawValue, UInt64(node), $0)
    }
    page.install(ArrangementSettings.decode(payload, prefix: "navigation-bar\0"))
  }
  if moved {
    for node in host.entryByNode.keys { apply(node) }
  } else {
    for row in revision.native_views { apply(row.node) }
    for row in revision.removals where row.table == SceneTable.nativeviewdata.rawValue {
      apply(UInt32(truncatingIfNeeded: row.key))
    }
  }
}
