import UIKit

@available(iOS 26, *)
@MainActor private final class AccessoryReader: UIView {
  weak var host: SessionView?
  private var observation: (any UITraitChangeRegistration)?

  override func didMoveToWindow() {
    super.didMoveToWindow()
    if let observation {
      unregisterForTraitChanges(observation)
      self.observation = nil
    }
    guard window != nil else { return }
    observation = registerForTraitChanges([UITraitTabAccessoryEnvironment.self]) {
      (wrapper: AccessoryReader, _: UITraitCollection) in
      guard let host = wrapper.host, !wrapper.subviews.isEmpty else { return }
      host.scheduleViewportUpdate()
    }
  }
}

@available(iOS 26, *)
@MainActor func accessoryContainer(_ host: SessionView, _ frame: CGRect) -> UIView {
  let wrapper = AccessoryReader(frame: frame)
  wrapper.host = host
  return wrapper
}

@MainActor func accessoryEnvironment(_ host: SessionView, _ node: UInt32) -> UInt16 {
  guard #available(iOS 26, *), let view = host.views[node] ?? host.placement(node)?.0,
    view.window != nil
  else { return 0 }
  switch view.traitCollection.tabAccessoryEnvironment {
  case .regular: return 1 << 14
  case .inline: return 2 << 14
  default: return 0
  }
}
