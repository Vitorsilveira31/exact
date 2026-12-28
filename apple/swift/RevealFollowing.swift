import UIKit

extension SessionView {
  func followReveal(_ batch: ArraySlice<(UInt32, UInt32)>) -> Bool {
    guard let first = batch.first, let (kind, id) = batch.last, kind != 56 else { return false }
    let results = RevealResults.of(self) { [weak self] ticket, outcome in
      guard let self, self.session != nil else { return true }
      guard let scene = self.snapshot, let root = scene.order.first,
        let target = scene.nativeTarget(root)
      else { return false }
      return self.nativeInput(
        target, .revealend, request: UInt64(ticket), value: outcome, reportError: false)
    }
    guard kind != 101 else {
      results.missing(id)
      return true
    }
    let ticket = first.0 == 100 ? first.1 : nil
    let command = ticket == nil ? batch : batch.dropFirst()
    let generation = snapshot?.node(id)?.generation
    var scrolls: [(id: UInt32, view: UIScrollView)] = []
    var possible = generation != nil && snapshot?.inert(id) == false
    var path = [id]
    var parent = snapshot?.parent(id) ?? -1
    while let key = UInt32(exactly: parent) {
      path.append(key)
      if let view = views[key] as? UIScrollView {
        scrolls.append((key, view))
      } else if let node = snapshot?.node(key), node.flags & SceneFlag.scrolls != 0 {
        possible = false
      }
      parent = snapshot?.parent(key) ?? -1
    }
    let boxed = { [weak self] in
      !path.contains { self?.snapshot?.displayNone($0) == true }
    }
    let glance = { [weak self] () -> RevealResults.Glance in
      guard let self, self.snapshot?.node(id)?.generation == generation, boxed(),
        scrolls.allSatisfy({ $0.view.window != nil && !$0.view.isHidden })
      else { return .init() }
      // An offset into a row is placed at once.
      var aims: [UInt32: CGPoint] = [:]
      if kind < 48 {
        self.revealElement(command) { aims[$0] = $1 }
      }
      return .init(
        places: .init(uniqueKeysWithValues: scrolls.map { ($0.id, $0.view.contentOffset) }),
        aims: aims,
        held: scrolls.contains {
          // A drag ends the host's own motion. A resting finger only holds it.
          !endRevealActive($0.view) && ($0.view.isTracking || $0.view.isDragging)
        },
        driven: scrolls.contains { endRevealActive($0.view) })
    }
    results.follow(ticket, possible: possible && boxed(), glance) {
      revealElement(command)
    }
    return true
  }
}

private func endRevealActive(_: some UIScrollView) -> Bool { false }
