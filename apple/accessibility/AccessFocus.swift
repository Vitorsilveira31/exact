import ObjectiveC
import UIKit

/// Tells the session which of its elements VoiceOver or Switch Control is on (LLP 1172.015 E3).
@MainActor private final class AccessFocus: NSObject {
  static let key = unsafeBitCast(AccessFocus.self, to: UnsafeRawPointer.self)
  private weak var host: SessionView?

  init(_ host: SessionView) {
    self.host = host
    super.init()
    let center = NotificationCenter.default
    center.addObserver(
      self, selector: #selector(moved), name: UIAccessibility.elementFocusedNotification,
      object: nil)
    for name in [
      UIAccessibility.voiceOverStatusDidChangeNotification,
      UIAccessibility.switchControlStatusDidChangeNotification,
    ] {
      center.addObserver(self, selector: #selector(switched), name: name, object: nil)
    }
  }

  @objc private func moved(_ note: Notification) {
    report(note.userInfo?[UIAccessibility.focusedElementUserInfoKey])
  }

  /// UIKit names no element when the technology that held one stops.
  @objc private func switched() {
    if !UIAccessibility.isVoiceOverRunning, !UIAccessibility.isSwitchControlRunning { report(nil) }
  }

  private func report(_ element: Any?) {
    guard let host, let scene = host.snapshot else { return }
    let next = node(element, host).flatMap(scene.node)
    guard let target = (next?.node ?? scene.order.first).flatMap(scene.nativeTarget) else { return }
    // A queued report can still be dropped. Only the engine knows which listeners heard it.
    _ = host.nativeInput(
      target, .accessibilityfocus, value: next == nil ? "none" : "", reportError: false)
  }

  /// The scene node that the element speaks for, or the nearest one around it.
  private func node(_ element: Any?, _ host: SessionView) -> UInt32? {
    var current = element
    var seen = Set<ObjectIdentifier>()
    while let item = current as? UIAccessibilityElement,
      seen.insert(ObjectIdentifier(item)).inserted
    {
      if let id = host.accessObjects.first(where: { $0.value.1 === item })?.key { return id }
      current = item.accessibilityContainer
    }
    var view = current as? UIView
    while let shown = view {
      if let id = UInt32(exactly: shown.tag), host.views[id] === shown { return id }
      view = shown.superview
    }
    return nil
  }
}

@MainActor func stopAccessFocus(_ host: SessionView) {
  guard let observer = objc_getAssociatedObject(host, AccessFocus.key) as? AccessFocus else {
    return
  }
  NotificationCenter.default.removeObserver(observer)
  objc_setAssociatedObject(host, AccessFocus.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

/// Runs after each accepted scene, so the first one starts the reports.
@MainActor func watchAccessFocus(_ host: SessionView) {
  guard objc_getAssociatedObject(host, AccessFocus.key) == nil else { return }
  objc_setAssociatedObject(
    host, AccessFocus.key, AccessFocus(host), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}
