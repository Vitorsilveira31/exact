import UIKit

// UIKit resolves the status bar tap before it consults a scroll delegate.
// Group mounted ports by controller so a retained page keeps its own reader
// through an interactive pop, including when the gesture is cancelled.
@MainActor private final class StatusBarPorts {
  static let key = unsafeBitCast(StatusBarPorts.self, to: UnsafeRawPointer.self)
  let ports = NSHashTable<UIScrollView>.weakObjects()
  var changed = false
  var multiple = false

  static func attached(_ host: SessionView) -> StatusBarPorts? {
    objc_getAssociatedObject(host, key) as? StatusBarPorts
  }

  func select(_ ports: [UIScrollView], in page: UIViewController) {
    if ports.count == 1 {
      ports[0].scrollsToTop = true
      return
    }
    let named = page.contentScrollView(for: .top)
    let visible = ports.filter { port in
      var view: UIView? = port
      while let current = view, current !== page.viewIfLoaded {
        if current.isHidden || current.alpha == 0 { return false }
        view = current.superview
      }
      return view != nil && !port.bounds.isEmpty
    }
    let vertical = visible.filter { port in
      port.contentSize.height + port.adjustedContentInset.top
        + port.adjustedContentInset.bottom > port.bounds.height
    }
    func first(in view: UIView) -> UIScrollView? {
      if let port = view as? UIScrollView, visible.contains(port) { return port }
      for child in view.subviews {
        if let port = first(in: child) { return port }
      }
      return nil
    }
    let reader =
      vertical.first { $0 === named }
      ?? vertical.max { a, b in
        if (a is UITextView) != (b is UITextView) { return a is UITextView }
        if a.bounds.height != b.bounds.height { return a.bounds.height < b.bounds.height }
        return a.tag > b.tag
      } ?? (visible.count < 2 ? visible.first : first(in: page.view))
    for port in ports {
      let eligible = port === reader
      if port.scrollsToTop != eligible { port.scrollsToTop = eligible }
    }
  }
}

@MainActor func registerStatusBarPort(_ host: SessionView, _ view: UIView) {
  guard let scroll = view as? UIScrollView, host.traitCollection.userInterfaceIdiom == .phone else {
    return
  }
  let state: StatusBarPorts
  if let existing = StatusBarPorts.attached(host) {
    state = existing
  } else {
    state = StatusBarPorts()
    objc_setAssociatedObject(host, StatusBarPorts.key, state, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  if !state.ports.contains(scroll) {
    state.ports.add(scroll)
    state.changed = true
  }
}

@MainActor func disposeStatusBarPorts(_ host: SessionView) {
  objc_setAssociatedObject(host, StatusBarPorts.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@MainActor func retireStatusBarPort(_ host: SessionView, _ view: UIView) {
  guard let scroll = view as? UIScrollView, let state = StatusBarPorts.attached(host) else {
    return
  }
  state.ports.remove(scroll)
  state.changed = true
  scroll.scrollsToTop = false
}

@MainActor func syncStatusBarPorts(_ host: SessionView, _ changed: @autoclosure () -> Bool) {
  guard let state = StatusBarPorts.attached(host), state.changed || (state.multiple && changed())
  else { return }
  state.changed = false
  var groups: [UIViewController: [UIScrollView]] = [:]
  for port in state.ports.allObjects {
    var responder = port.next
    while let next = responder, !(next is UIViewController) { responder = next.next }
    if let page = responder as? UIViewController {
      groups[page, default: []].append(port)
    }
  }
  state.multiple = groups.values.contains { $0.count > 1 }
  for (page, ports) in groups { state.select(ports, in: page) }
}
