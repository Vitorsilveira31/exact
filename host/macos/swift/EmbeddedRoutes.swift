import AppKit
import ObjectiveC

// Only sessions participating in an embedding have associated storage.
@MainActor private final class EmbeddedRoutes {
  private static let token = NSObject()
  private static let key = UnsafeRawPointer(Unmanaged.passUnretained(token).toOpaque())
  weak var parent: SessionView?
  weak var context: ExactModuleContext?
  var requestedPath: String?
  var epoch: UInt64 = 0
  var children: [ObjectIdentifier: SessionView] = [:]

  static func attached(_ view: SessionView) -> EmbeddedRoutes? {
    objc_getAssociatedObject(view, key) as? EmbeddedRoutes
  }

  init(_ view: SessionView) {
    objc_setAssociatedObject(view, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  func remove(_ id: ObjectIdentifier) {
    guard let child = children.removeValue(forKey: id) else { return }
    child.retireWindow()
    child.removeFromSuperview()
  }
}

@MainActor func checkEmbeddedRoutes(_ view: SessionView, epoch: UInt64) -> Bool {
  guard let routes = EmbeddedRoutes.attached(view) else { return true }
  if let parent = routes.parent {
    return checkEmbeddedRoutes(parent, epoch: epoch) && !view.retired
  }
  for (id, child) in routes.children {
    if view.retired || child.superview == nil || EmbeddedRoutes.attached(child)?.epoch != epoch {
      routes.remove(id)
    }
  }
  return !view.retired
}

@MainActor func closeEmbeddedRoute(_ child: SessionView) -> Bool {
  guard let parent = EmbeddedRoutes.attached(child)?.parent,
    let routes = EmbeddedRoutes.attached(parent),
    let id = routes.children.first(where: { $0.value === child })?.key
  else { return false }
  routes.remove(id)
  return true
}

@MainActor func applyEmbeddedScheme(_ host: SessionView, _ scheme: UInt32) {
  guard let routes = EmbeddedRoutes.attached(host) else { return }
  for child in routes.children.values { child.applyWindowScheme(scheme) }
}

extension SessionView: ExactRouteHost {
  func unmountRoutes(for context: ExactModuleContext) {
    guard let routes = EmbeddedRoutes.attached(self) else { return }
    for (id, child) in routes.children where EmbeddedRoutes.attached(child)?.context === context {
      routes.remove(id)
    }
  }

  func mountRoute(_ path: String?, in container: NSView, for context: ExactModuleContext) throws {
    guard !retired, let appHandle, let app = NSApp.delegate as? ExactMacAppDelegate,
      let registry = app.windowRegistryStorage as? MacWindowRegistry,
      EmbeddedRoutes.attached(self)?.parent == nil, container !== self,
      !(container is SessionView), !isDescendant(of: container)
    else { throw CocoaError(.featureUnsupported) }

    let epoch = exact_app_auth_epoch(appHandle)
    _ = checkEmbeddedRoutes(self, epoch: epoch)
    let routes = EmbeddedRoutes.attached(self) ?? EmbeddedRoutes(self)
    let id = ObjectIdentifier(container)
    if let child = routes.children[id], EmbeddedRoutes.attached(child)?.context !== context {
      throw CocoaError(.featureUnsupported)
    }
    guard let path else {
      routes.remove(id)
      return
    }

    // With no candidate windows the router only validates the destination.
    // The rooted session applies the same guards as an auxiliary window.
    var recipient: UInt64 = 0
    let bytes = Array(path.utf8)
    guard path.hasPrefix("/"), !path.hasPrefix("//"),
      bytes.withUnsafeBufferPointer({
        exact_app_protocol_window(appHandle, $0.baseAddress, $0.count, nil, 0, &recipient)
      }), epoch == exact_app_auth_epoch(appHandle)
    else { throw CocoaError(.fileReadInvalidFileName) }

    if let child = routes.children[id] {
      guard let session = child.session, let mount = EmbeddedRoutes.attached(child) else {
        throw CocoaError(.userCancelled)
      }
      // The worker can still be publishing an earlier request.
      if mount.requestedPath == path { return }
      guard
        bytes.withUnsafeBufferPointer({
          exact_session_open(session, $0.baseAddress, $0.count)
        })
      else { throw CocoaError(.userCancelled) }
      mount.requestedPath = path
      child.take()
      return
    }
    guard container.subviews.isEmpty else { throw CocoaError(.featureUnsupported) }
    let child = SessionView(
      planData: app.planData, startURL: path, frame: container.bounds,
      appHandle: appHandle, sessionId: registry.allocateSessionId(), isPrimary: false, rooted: true)
    let mount = EmbeddedRoutes(child)
    mount.requestedPath = path
    mount.parent = self
    mount.context = context
    mount.epoch = epoch
    routes.children[id] = child
    child.appearance = appearance
    child.autoresizingMask = [.width, .height]
    container.addSubview(child)
    child.bootIfNeeded()
    guard child.session != nil, !child.retired, epoch == exact_app_auth_epoch(appHandle) else {
      routes.remove(id)
      throw CocoaError(.userCancelled)
    }
  }
}
