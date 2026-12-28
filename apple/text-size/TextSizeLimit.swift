import UIKit

/// The largest text size of `id` or of the control that holds it. The scene has a limit only for
/// controls that UIKit draws, because a text outside of them carries its own size.
@MainActor
private func textSizeLimit(_ host: SessionView, _ id: UInt32) -> UIContentSizeCategory? {
  guard let scene = host.snapshot else { return nil }
  var at = Int(id)
  while at >= 0 {
    let limit = exact_snapshot_text_size_limit(scene.raw, UInt32(at))
    if limit != 0 { return textSizeCategory(limit) }
    at = Int(scene.parent(UInt32(at)))
  }
  return nil
}

extension SessionView {
  /// UIKit applies the smallest limit of a view and its ancestors
  /// (https://developer.apple.com/documentation/uikit/uiview/maximumcontentsizecategory).
  func limitTextSize(_ id: UInt32) {
    guard let view = views[id], let snapshot else { return }
    let limit = textSizeCategory(exact_snapshot_text_size_limit(snapshot.raw, id))
    if view.maximumContentSizeCategory != limit { view.maximumContentSizeCategory = limit }
  }
}

/// The traits that the control `id` is drawn with.
@MainActor
func limitedTraits(_ host: SessionView, _ id: UInt32) -> UITraitCollection {
  textSizeTraits(host.traitCollection, upTo: textSizeLimit(host, id))
}

/// The font of `id` when its text has no size of its own.
@MainActor
func limitedBody(_ host: SessionView, _ id: UInt32, _ body: UIFont) -> UIFont {
  guard host.snapshot?.font(id) == nil else { return body }
  let traits = limitedTraits(host, id)
  guard traits.preferredContentSizeCategory != host.traitCollection.preferredContentSizeCategory
  else { return body }
  return .preferredFont(forTextStyle: .body, compatibleWith: traits)
}

/// `nodes` and the controls whose limit alone changed. Swift's scene tables have no number for a
/// limit, so the scan of a revision leaves these out.
func withTextSizeLimits(_ nodes: [UInt32], _ revision: Revision) -> [UInt32] {
  var count = 0
  let rows = exact_revision_text_size_limits(revision.raw, &count)
  if count == 0 { return nodes }
  return nodes + UnsafeBufferPointer(start: rows, count: count).lazy.map(\.node)
}
