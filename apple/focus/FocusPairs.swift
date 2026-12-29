import ObjectiveC
import UIKit

/// Names the other element of each focus event of a field, as its node and generation.
///
/// UIKit ends one editing session before it begins the next, in the same call. A loss waits for that
/// gain, for the next input or for the end of the run loop turn.
@MainActor private final class FocusPairs {
  private static let key = unsafeBitCast(FocusPairs.self, to: UnsafeRawPointer.self)
  /// The element that the focus just left, and the event that it still owes if it listens.
  var left: (node: String, event: NativeTarget?)?

  static func of(_ host: SessionView) -> FocusPairs? {
    objc_getAssociatedObject(host, key) as? FocusPairs
  }

  static func leave(_ host: SessionView, _ node: String, _ event: NativeTarget?) {
    settleFocusLoss(host)
    let pairs = of(host) ?? FocusPairs()
    objc_setAssociatedObject(host, key, pairs, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    pairs.left = (node, event)
    DispatchQueue.main.async { [weak host] in
      if let host { settleFocusLoss(host) }
    }
  }

  func settle(_ host: SessionView, to next: String? = nil) {
    guard let left else { return }
    self.left = nil
    if let event = left.event {
      host.nativeInput(event, .blur, value: next ?? host.focusedNode(after: event.target.node))
    }
  }
}

extension SessionView {
  fileprivate func focusNode(_ id: UInt32) -> String {
    snapshot?.node(id).map { "\(id) \($0.generation)" } ?? ""
  }

  /// A fullscreen route detaches the session view. The field stays in the presented window.
  fileprivate func focusedNode(after id: UInt32) -> String {
    var view = (views[id]?.window ?? window).flatMap { KeyboardHost.firstResponder(in: $0) }
    while let shown = view {
      if let id = UInt32(exactly: shown.tag), views[id] === shown { return focusNode(id) }
      view = shown.superview
    }
    return ""
  }
}

@MainActor func settleFocusLoss(_ host: SessionView) {
  FocusPairs.of(host)?.settle(host)
}

/// Sends the focus event of a field with its other element. `target` is nil if nothing hears it.
@MainActor func pairFocus(
  _ host: SessionView, _ id: UInt32, _ target: NativeTarget?, _ kind: SceneNativeEvent
) -> Bool {
  let node = host.focusNode(id)
  guard kind == .focus else {
    FocusPairs.leave(host, node, target)
    return true
  }
  let pairs = FocusPairs.of(host)
  let from = pairs?.left?.node ?? ""
  pairs?.settle(host, to: node)
  if let target { host.nativeInput(target, .focus, value: from) }
  return true
}

/// A canvas or box that takes keys gives up the focus. It hears no focus event of its own.
@MainActor func leaveFocus(_ host: SessionView, _ view: UIView) {
  guard view.isFirstResponder, let id = UInt32(exactly: view.tag), host.views[id] === view else {
    return
  }
  FocusPairs.leave(host, host.focusNode(id), nil)
}
