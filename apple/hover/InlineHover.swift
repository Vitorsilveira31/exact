import UIKit

private let hoverKey = NSAttributedString.Key("ExactInlineHover")

/// Hears the pointer for the elements of a paragraph, which have no view with a size.
private final class RunHover: UIHoverGestureRecognizer {
  var paragraph = 0
  /// The elements under the pointer, from the outside in.
  var shown: [UInt32] = []
}

/// The nearest element around a run of the paragraph that hears the pointer.
@MainActor func markHover(
  _ attributes: inout [NSAttributedString.Key: Any], _ snapshot: Snapshot, _ run: UInt32,
  in paragraph: UInt32
) {
  if let element = hovered(snapshot, run, in: paragraph).last { attributes[hoverKey] = element }
}

/// The elements around a run of the paragraph that hear the pointer, from the outside in. A
/// control has a view with a place, and hears the pointer itself.
@MainActor private func hovered(
  _ snapshot: Snapshot, _ run: UInt32, in paragraph: UInt32
) -> [UInt32] {
  var (at, found): (UInt32?, [UInt32]) = (run, [])
  while let id = at, id != paragraph, let node = snapshot.node(id) {
    if node.flags & (SceneFlag.nativeHover | SceneFlag.pressable) == SceneFlag.nativeHover {
      found.insert(id, at: 0)
    }
    at = UInt32(exactly: snapshot.parent(id))
  }
  return found
}

/// Listens on the label of a paragraph while one of its elements hears the pointer.
@MainActor func hearHover(_ host: SessionView, _ text: NSAttributedString, _ label: UIView?) {
  guard let label else { return }
  let known = label.gestureRecognizers?.lazy.compactMap { $0 as? RunHover }.first
  var hears = false
  text.enumerateAttribute(hoverKey, in: NSRange(location: 0, length: text.length)) {
    value, _, stop in
    if value != nil { (hears, stop.pointee) = (true, true) }
  }
  guard hears else {
    if let known { label.removeGestureRecognizer(known) }
    return
  }
  let hover =
    known ?? RunHover(target: host, action: #selector(SessionView.runHoverChanged(_:)))
  if known == nil {
    hover.cancelsTouchesInView = false
    label.addGestureRecognizer(hover)
  }
  // A list gives the label of a row that went away to another one.
  if hover.paragraph != label.tag { (hover.paragraph, hover.shown) = (label.tag, []) }
}

/// The element of a paragraph at a point, with the boxes of all such elements.
@MainActor private func parts(_ label: UILabel) -> [(CGRect, UInt32)] {
  guard let text = label.attributedText else { return [] }
  let layout = SelectionLayout(label, text)
  var found: [(CGRect, UInt32)] = []
  text.enumerateAttribute(hoverKey, in: NSRange(location: 0, length: text.length)) {
    value, range, _ in
    guard let id = value as? UInt32 else { return }
    text.enumerateAttribute(.font, in: range) { _, run, _ in
      found += layout.rectangles(run, trimmed: true).map { ($0.intersection(label.bounds), id) }
    }
  }
  return found
}

/// The label of a paragraph where the pointer is over such an element. Touches pass the text.
@MainActor func hoverHit(_ view: UIView, _ point: CGPoint, _ event: UIEvent?) -> UIView? {
  guard event?.type == .hover, let label = view as? UILabel,
    parts(label).contains(where: { $0.0.contains(point) })
  else { return nil }
  return label
}

extension SessionView {
  @objc fileprivate func runHoverChanged(_ sample: RunHover) {
    guard let label = sample.view as? UILabel, let snapshot,
      let paragraph = UInt32(exactly: label.tag)
    else { return }
    let over = sample.state == .began || sample.state == .changed
    let (point, parts) = (sample.location(in: label), over ? parts(label) : [])
    let hit = parts.first { $0.0.contains(point) }
    let next = hit.map { hovered(snapshot, $0.1, in: paragraph) } ?? []
    for id in sample.shown.reversed() where !next.contains(id) {
      if let view = views[id] { deliverHover(view, entered: false) }
    }
    let line = hit?.0 ?? .null
    sample.shown = next.filter { id in
      if sample.shown.contains(id) { return true }
      guard let view = views[id] else { return false }
      let own = parts.filter { hovered(snapshot, $0.1, in: paragraph).contains(id) }.map(\.0)
      return deliverHover(
        view, entered: true,
        hoverBox(self, label, sample, lineBox(own, line, snapshot, id)))
    }
  }
}
