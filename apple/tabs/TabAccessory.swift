import UIKit

@MainActor @inline(__always) private func accessoryContainer<T: UIView>(_: T, _ frame: CGRect)
  -> UIView
{
  UIView(frame: frame)
}

extension TabBarHost {
  func syncAccessory(accessoryId: UInt32, tbc: UITabBarController, on session: SessionView) {
    guard #available(iOS 26.0, *) else {
      let _ = (accessoryId, tbc, session)
      return
    }
    guard accessoryId != 0, let view = session.views[accessoryId] else {
      let old = accessoryNode
      releaseAccessory()
      if old != 0 && session.views[old] != nil {
        session.mount(old, ordering: true, framing: true)
      }
      return
    }
    if accessoryNode == accessoryId && accessoryView === view, let wrap = accessoryWrapper {
      if view.superview !== wrap { wrap.addSubview(view) }
      if hatchesSelected(session) {
        placeAccessory(accessoryId, view, size: view.bounds.size, notify: false, on: session)
      } else {
        view.frame = CGRect(origin: .zero, size: view.frame.size)
      }
      return
    }
    let old = accessoryNode
    releaseAccessory()
    if old != 0 && old != accessoryId && session.views[old] != nil {
      session.mount(old, ordering: true, framing: true)
    }
    let size = hatchesSelected(session) ? view.bounds.size : view.frame.size
    let wrap = accessoryContainer(session, CGRect(origin: .zero, size: size))
    wrap.backgroundColor = .clear
    view.removeFromSuperview()
    if !syncNativeAccessoryMaskHook(session, view, true) {
      view.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    }
    wrap.addSubview(view)
    accessoryNode = accessoryId
    accessoryView = view
    accessoryWrapper = wrap
    if hatchesSelected(session) {
      placeAccessory(accessoryId, view, size: size, notify: true, on: session)
    } else {
      view.frame = CGRect(origin: .zero, size: size)
      #if APPEARANCE
        if let layer = session.layers[accessoryId], !groupedPaint(session, accessoryId) {
          session.placeLayer(layer, below: view.layer, in: wrap.layer)
          layer.frame = view.frame
        }
      #endif
    }
    tbc.bottomAccessory = UITabAccessory(contentView: wrap)
  }

  func placeAccessory(
    _ id: UInt32, _ view: UIView, size: CGSize, notify: Bool?, on session: SessionView
  ) {
    guard id != 0, accessoryNode == id, accessoryView === view, let wrap = accessoryWrapper else {
      return
    }
    let rect = CGRect(origin: .zero, size: size)
    let owns = { [weak self] in
      self?.accessoryNode == id && self?.accessoryView === view && self?.accessoryWrapper === wrap
    }
    let needsChild = {
      view.bounds.size != rect.size || view.center != CGPoint(x: rect.midX, y: rect.midY)
    }
    func settleLayer() {
      #if APPEARANCE
        if let layer = session.layers[id], !groupedPaint(session, id) {
          session.placeLayer(layer, below: view.layer, in: wrap.layer)
          session.frameLayer(layer, rect)
        }
      #endif
    }
    guard let force = notify, force || needsChild() || hatchFrameChanged(session, view, rect) else {
      settleLayer()
      return
    }
    withHatchFrame(session, id, view, rect) {
      guard owns() else { return }
      settleLayer()
      if owns() && needsChild() { session.frameView(view, rect) }
    }
  }

  func releaseAccessory() {
    if #available(iOS 26.0, *) {
      tabController?.bottomAccessory = nil
    }
    if let view = accessoryView {
      if let session = sessionView {
        if !syncNativeAccessoryMaskHook(session, view, false) { view.autoresizingMask = [] }
      } else {
        view.autoresizingMask = []
      }
      view.removeFromSuperview()
    }
    #if APPEARANCE
      if accessoryNode != 0, let session = sessionView,
        let layer = session.layers[accessoryNode],
        let wrapLayer = accessoryWrapper?.layer,
        layer.superlayer === wrapLayer
      {
        layer.removeFromSuperlayer()
      }
    #endif
    accessoryView = nil
    accessoryWrapper = nil
    accessoryNode = 0
  }
}

extension SessionView {
  func mountTabBarAccessory(_ id: UInt32, _ object: UIView, _ frame: CGRect, _ framing: Bool)
    -> Bool
  {
    guard let host = TabBarHost.attached(to: self), host.ownsAccessory(id) else { return false }
    if hatchesSelected(self) {
      host.placeAccessory(
        id, object, size: framing ? frame.size : object.bounds.size,
        notify: framing ? true : nil, on: self)
      return true
    }
    if framing { frameView(object, CGRect(origin: .zero, size: frame.size)) }
    #if APPEARANCE
      if let layer = layers[id], !groupedPaint(self, id) {
        if let parent = object.layer.superlayer {
          placeLayer(layer, below: object.layer, in: parent)
        }
        frameLayer(layer, CGRect(origin: .zero, size: frame.size))
      }
    #endif
    return true
  }

}

@inline(__always) private func syncNativeAccessoryMaskHook<T: UIView>(
  _: T, _: UIView, _: Bool
) -> Bool { false }
@inline(__always) func hatchesSelected<T: UIView>(_: T) -> Bool { false }
@inline(__always) private func withHatchFrame<T: UIView>(
  _: T, _: UInt32, _: UIView, _: CGRect, _ body: () -> Void
) { body() }
@inline(__always) private func hatchFrameChanged<T: UIView>(
  _: T, _: UIView, _: CGRect
) -> Bool { false }
