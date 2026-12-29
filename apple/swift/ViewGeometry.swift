import UIKit

// The readable guide and the readable layout region can differ on the same
// view. Keep empty guide frames and subtract the moving bounds of a scroll view.
@MainActor func readableGuideInsets(_ view: UIView) -> ExactSafeAreaInsets {
  let frame = view.readableContentGuide.layoutFrame
  let bounds = view.bounds
  return ExactSafeAreaInsets(
    top: Float(max(0, frame.minY - bounds.minY)),
    right: Float(max(0, bounds.maxX - frame.maxX)),
    bottom: Float(max(0, bounds.maxY - frame.maxY)),
    left: Float(max(0, frame.minX - bounds.minX)))
}

private func withOptional<R>(
  _ insets: ExactSafeAreaInsets?, _ body: (UnsafePointer<ExactSafeAreaInsets>?) -> R
) -> R {
  guard let insets else { return body(nil) }
  return withUnsafePointer(to: insets, body)
}

@inline(__always) private func tabPresentation<T: UIView>(_: T, _: UInt32) -> UInt16 { 0 }
@inline(__always) func geometryPage<T: UIView>(_: T, _: UInt32) -> UIView? { nil }
@inline(__always) private func accessoryEnvironment<T: UIView>(_: T, _: UInt32) -> UInt16 { 0 }
@inline(__always) private func sizeClasses<T: UIView>(_: T, _: UInt32) -> UInt16 { 0 }
@inline(__always) private func arrangementState<T: UIView>(_: T, _: UInt32) -> UInt8 { 0 }
@inline(__always) private func barGuideInsets<T: UIView>(_: T) -> ExactSafeAreaInsets? { nil }
@inline(__always) private func refreshReadableLines<T: UIView>(_: T, _: UInt32) {}

// Use the same settled revision as scroll geometry. Reading a view never
// writes a margin, changes its constraints or requests a layout pass.
@MainActor func sampleViewGeometry(_ host: SessionView) -> Bool {
  guard let session = host.session, host.acknowledgement == nil,
    let revision = host.snapshot?.header.revision
  else { return false }
  var changed = false
  var cursor = 0
  var id = ExactContentOwnerId()
  while true {
    let fields = exact_session_next_view_geometry(session, &cursor, &id)
    guard fields != 0 else { break }
    guard host.snapshot?.node(id.node)?.generation == id.generation else { continue }
    // A box without a view of its own still has a place in its pane.
    let arrangement = fields & 64 == 0 ? 0 : UInt16(arrangementState(host, id.node))
    let classes = fields & 256 == 0 ? 0 : sizeClasses(host, id.node)
    let accessory = fields & 512 == 0 ? 0 : accessoryEnvironment(host, id.node)
    let tabs = fields & 1024 == 0 ? 0 : tabPresentation(host, id.node)
    let placement = arrangement | classes | accessory | tabs
    let page = fields & 128 == 0 ? nil : geometryPage(host, id.node)
    guard let view = host.views[id.node] ?? page, view.window != nil else {
      if exact_session_update_view_geometry(
        session, revision, id, nil, nil, nil, placement) > 0
      {
        changed = true
      }
      continue
    }
    var regions =
      fields & 1 == 0
      ? ExactLayoutRegions() : FoldHost.sampleRegions(of: view, families: UInt8((fields >> 2) & 15))
    let guide = fields & 2 == 0 ? nil : readableGuideInsets(view)
    let bar = fields & 128 == 0 ? nil : barGuideInsets(view)
    let result = withOptional(guide) { guide in
      withOptional(bar) {
        exact_session_update_view_geometry(
          session, revision, id, &regions, guide, $0, placement)
      }
    }
    if result > 0 {
      changed = true
      if fields & 2 != 0 { refreshReadableLines(host, id.node) }
    }
  }
  return changed
}
