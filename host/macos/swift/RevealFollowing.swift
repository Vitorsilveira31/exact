import AppKit

@MainActor func followMacReveal(
  _ host: SessionView, _ id: UInt32, _ kind: UInt32, _ ticket: UInt32?,
  _ reveal: @escaping (MacRevealMeasure?) -> Void
) -> Bool {
  let results = RevealResults.of(host) { [weak host] ticket, outcome in
    guard let host, !host.retired, let session = host.session else { return true }
    guard let scene = host.snapshot, let root = scene.order.first, let node = scene.node(root)
    else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: root, generation: node.generation)
    guard
      postAppNativeEventWithRequest(
        session, target, SceneNativeEvent.revealend.rawValue, UInt64(ticket), outcome, scene)
    else { return false }
    host.take()
    return true
  }
  guard kind != 101 else {
    results.missing(id)
    return true
  }
  let generation = host.snapshot?.node(id)?.generation
  var scrolls: [(id: UInt32, view: SceneScrollView)] = []
  var possible = generation != nil && host.snapshot?.inert(id) == false
  var path = [id]
  var parent = host.snapshot?.parent(id) ?? -1
  while parent >= 0 {
    let key = UInt32(parent)
    path.append(key)
    if let view = host.views[key] as? SceneScrollView {
      scrolls.append((key, view))
    } else if let node = host.snapshot?.node(key), node.flags & SceneFlag.scrolls != 0 {
      possible = false
    }
    parent = host.snapshot?.parent(key) ?? -1
  }
  let boxed = { [weak host] in
    !path.contains { host?.snapshot?.displayNone($0) == true }
  }
  let glance = { [weak host] () -> RevealResults.Glance in
    guard host?.snapshot?.node(id)?.generation == generation, boxed(),
      scrolls.allSatisfy({ $0.view.window != nil && !$0.view.isHiddenOrHasHiddenAncestor })
    else { return .init() }
    // An offset into a row is placed at once.
    var aims: [UInt32: CGPoint] = [:]
    if kind < 48 {
      reveal { aims[$0] = $1 }
    }
    return .init(
      places: .init(
        uniqueKeysWithValues: scrolls.map { ($0.id, $0.view.contentView.scrollPosition) }),
      aims: aims, held: scrolls.contains(where: \.view.isLiveScrolling))
  }
  possible =
    possible && boxed() && scrolls.allSatisfy { $0.view.window === macInputWindow(host) }
  results.follow(ticket, possible: possible, glance) { reveal(nil) }
  return true
}
