import UIKit

// A page keeps its snap area when the band of populated pages moves.
// Match complete child lists under two surviving stops of the same port.
// Explicit list replacements have their own pairing and reset rules.
@MainActor func pagePairs(
  _ host: SessionView, _ scene: Snapshot, _ revision: Revision, _ removed: [UInt32]
) -> RowRecyclePlan {
  guard revision.header.whole == 0, !removed.isEmpty, revision.replaces.isEmpty,
    !scene.snapAreas.owner.isEmpty
  else { return [] }
  func children(_ n: ExactSceneNode) -> Slice<UnsafeBufferPointer<UInt32>>? {
    let start = Int(n.children_offset)
    let end = start + Int(n.children_count)
    return end <= revision.children.count ? revision.children[start..<end] : nil
  }

  var outgoing = [UInt32: [[UInt32]]]()
  var incoming = [(UInt32, [UInt32])]()
  for n in revision.nodes {
    guard let port = scene.snapAreas.owner[n.node],
      scene.node(n.node)?.generation == n.generation
    else { continue }
    let old = scene.children(n.node)
    if n.children_count == 0, !old.isEmpty {
      // A text-only page has no containers to keep mounted.
      if old.allSatisfy({ host.views[$0] is UILabel }) { continue }
      outgoing[port, default: []].append(old)
    } else if old.isEmpty, n.children_count != 0, let next = children(n) {
      incoming.append((port, Array(next)))
    }
  }
  guard !outgoing.isEmpty, !incoming.isEmpty else { return [] }

  let gone = Set(removed)
  var records = [UInt32: ExactSceneNode]()
  for n in revision.nodes {
    guard records.updateValue(n, forKey: n.node) == nil else { return [] }
  }
  var result = RowRecyclePlan()
  var seenOld = Set<UInt32>()
  var seenNew = Set<UInt32>()
  for (port, next) in incoming {
    guard !gone.contains(port), let previous = outgoing[port]?.popLast(),
      previous.count == next.count
    else { continue }
    var pending = Array(zip(previous, next))
    while let (old, new) = pending.popLast() {
      guard gone.contains(old), records[old] == nil,
        seenOld.insert(old).inserted, seenNew.insert(new).inserted,
        let a = scene.node(old), let b = records[new], scene.node(new) == nil,
        a.kind == b.kind, a.flags == b.flags, a.tier == b.tier,
        a.kind == SceneKind.box.rawValue || a.kind == SceneKind.scroll.rawValue
          || a.kind == SceneKind.text.rawValue,
        let kids = children(b)
      else { return [] }
      let prior = scene.children(old)
      guard prior.count == kids.count else { return [] }
      pending.append(contentsOf: zip(prior, kids))
      if a.kind != SceneKind.text.rawValue, let view = host.views[old],
        host.canMovePageView(view, old)
      {
        result.append((old, new))
      }
    }
  }
  return result
}

extension SessionView {
  func canMovePageView(_ view: UIView, _ id: UInt32) -> Bool {
    guard view.layer.contents == nil, view.layer.mask == nil,
      view.layer.animationKeys()?.isEmpty != false,
      !view.isFirstResponder, !view.isFocused, !view.isAccessibilityElement,
      view.accessibilityIdentifier == nil, view.accessibilityElements == nil,
      !view.accessibilityElementsHidden, view.accessibilityLabel?.isEmpty != false,
      view.accessibilityValue == nil, view.accessibilityHint == nil,
      !view.accessibilityElementIsFocused(),
      !view.accessibilityTraits.contains(.selected),
      !containerAccess.contains(ObjectIdentifier(view)),
      canPairView(id, view),
      let snapshot
    else { return false }
    if #available(iOS 17.0, *), view.automationElements != nil { return false }
    if let paint = layers[id],
      paint.contents != nil || paint.mask != nil || paint.animationKeys()?.isEmpty == false
    {
      return false
    }
    let state = (snapshot.row(id, .authored) as ExactSceneAuthored?)?.state ?? 0
    guard state == 0 else { return false }
    if let scroll = view as? UIScrollView {
      guard type(of: view) == PlatformScroll.self, snapshot.role(id) == .list,
        scroll.panGestureRecognizer.isEnabled, !scroll.isTracking, !scroll.isDragging,
        !scroll.isDecelerating, !scroll.isZooming,
        !scroll.isZoomBouncing, scroll.contentOffset == .zero, scroll.zoomScale == 1,
        scroll.refreshControl == nil, (scroll as? CompletionScroll)?.animatingOffset != true,
        reports.pending[id] == nil, reports.moved[id] == nil, !reports.settle.contains(id),
        reports.settleWork[id] == nil, !reports.scrollingToTop.contains(id),
        !reports.skipped.contains(id),
        exact_snapshot_row(snapshot.raw, SceneTable.gesture.rawValue, UInt64(id)) == nil
      else { return false }
      return (scroll.gestureRecognizers ?? []).allSatisfy {
        $0.state == .possible && $0.numberOfTouches == 0
      }
    }
    return type(of: view) == PlatformBox.self
      && !accessCustom.contains(id) && view.gestureRecognizers?.isEmpty != false
  }
}
