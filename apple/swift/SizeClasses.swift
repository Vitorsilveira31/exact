import ObjectiveC
import UIKit

@available(iOS 17, *)
@MainActor private final class SizeClassReader {
  static let key = unsafeBitCast(SizeClassReader.self, to: UnsafeRawPointer.self)
  weak var host: SessionView?

  init(_ view: UIView) {
    view.registerForTraitChanges([UITraitHorizontalSizeClass.self, UITraitVerticalSizeClass.self]) {
      [weak self] (_: UIView, _: UITraitCollection) in
      if let host = self?.host, sampleViewGeometry(host) { host.take() }
    }
    objc_setAssociatedObject(view, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
}

@MainActor func sizeClasses(_ host: SessionView, _ node: UInt32) -> UInt16 {
  // A flattened box inherits the traits of the view that hosts its contents.
  guard let view = host.views[node] ?? host.placement(node)?.0, view.window != nil else { return 0 }
  // On iOS 16 the session's trait callback schedules a layout and viewport sample.
  if #available(iOS 17, *) {
    let reader = objc_getAssociatedObject(view, SizeClassReader.key) as? SizeClassReader
    (reader ?? SizeClassReader(view)).host = host
  }
  let traits = view.traitCollection
  return UInt16(traits.horizontalSizeClass.rawValue) << 8
    | UInt16(traits.verticalSizeClass.rawValue) << 12
}
