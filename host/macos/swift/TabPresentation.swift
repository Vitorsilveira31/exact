import AppKit

// Run after the revision has been acknowledged and AppKit has applied the collapse.
@MainActor func sampleTabPresentation(_ host: SessionView) {
  DispatchQueue.main.async { [weak host] in
    guard let host, !host.retired, let session = host.session, let scene = host.snapshot else {
      return
    }
    let sidebar = host.window?.contentViewController as? MacTabSidebar
    let outlet = sidebar?.host === host ? sidebar?.visibleOutlet(scene) : nil
    var changed = false
    var cursor = 0
    var id = ExactContentOwnerId()
    while true {
      let fields = exact_session_next_view_geometry(session, &cursor, &id)
      guard fields != 0 else { break }
      guard fields & 1024 != 0 else { continue }
      var visible = false
      if let outlet {
        for node in sequence(first: id.node, next: { UInt32(exactly: scene.parent($0)) }) {
          if let page = scene.entries.first(where: { $0.node == node }) {
            visible =
              page.outlet == outlet && page.modal_group == 0
              && host.routeRoots.visible.contains(node)
            break
          }
          if node == outlet {
            visible = true
            break
          }
        }
      }
      if exact_session_update_view_geometry(
        session, scene.header.revision, id, nil, nil, nil, visible ? 0x50 : 0) > 0
      {
        changed = true
      }
    }
    if changed { host.take() }
  }
}
