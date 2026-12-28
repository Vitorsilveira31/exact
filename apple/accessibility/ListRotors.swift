import UIKit

/// Ask the view that publishes the reading order. UIKit can present a page outside the session view.
@MainActor protocol ListRotorScope: UIView {}

extension SessionView: ListRotorScope {
  override var accessibilityCustomRotors: [UIAccessibilityCustomRotor]? {
    get { listRotors(in: self) }
    set { super.accessibilityCustomRotors = newValue }
  }

  func listRotors(in scope: UIView) -> [UIAccessibilityCustomRotor]? {
    guard session != nil, let scene = snapshot, scope.window != nil else { return nil }
    var lists = Set<UInt32>()
    var rotors: [UIAccessibilityCustomRotor] = []
    let covered = coveredControllerRoots(self)
    let root = scope === self ? nil : UInt32(exactly: scope.tag)
    for id in scene.order {
      let name = listRotorName(scene, id)
      guard !name.isEmpty, let list = UInt32(exactly: scene.parent(id)), !lists.contains(list),
        let generation = scene.node(list)?.generation,
        accessReachable(id, in: scene, covered: covered, within: root),
        showsList(list, in: scope)
      else { continue }
      lists.insert(list)
      rotors.append(listRotor(self, scope, list, generation, name))
    }
    return rotors.isEmpty ? nil : rotors
  }

  fileprivate func showsList(_ list: UInt32, in scope: UIView) -> Bool {
    guard let window = scope.window, let view = views[list] ?? placement(list)?.0,
      sequence(first: view, next: \.superview).first(where: { $0 is ListRotorScope }) === scope
    else { return false }
    var front = window.rootViewController
    while let presented = front?.presentedViewController { front = presented }
    return front?.viewIfLoaded.map { view.isDescendant(of: $0) } == true
  }
}

@MainActor func listRotor(
  _ host: SessionView, _ scope: UIView, _ list: UInt32, _ generation: UInt32, _ name: String
) -> UIAccessibilityCustomRotor {
  let root = scope === host ? nil : UInt32(exactly: scope.tag)
  return UIAccessibilityCustomRotor(name: name) { [weak host, weak scope] predicate in
    guard let host, let scope, host.session != nil, let current = host.snapshot,
      current.node(list)?.generation == generation, host.showsList(list, in: scope)
    else { return nil }
    let covered = coveredControllerRoots(host)
    guard host.accessReachable(list, in: current, covered: covered, within: root) else {
      return nil
    }
    // Walk toward the starting row. If it is outside the list, the last match
    // we saw is the endpoint from which to enter.
    let item: UIAccessibilityCustomRotorItemResult? = predicate.currentItem
    let start = item?.targetElement
    let rows = current.children(list)
    var target: NSObject?
    for offset in rows.indices {
      let row = rows[predicate.searchDirection == .next ? rows.count - 1 - offset : offset]
      guard host.accessReachable(row, in: current, covered: covered, within: root) else {
        continue
      }
      let elements = stops(host.accessibleTree(row))
      if elements.contains(where: { $0 === start }) { break }
      if listRotorName(current, row) == name, let first = elements.first { target = first }
    }
    return target.map { UIAccessibilityCustomRotorItemResult(targetElement: $0, targetRange: nil) }
  }
}

@MainActor private func stops(_ elements: [Any]) -> [NSObject] {
  var result: [NSObject] = []
  for case let element as NSObject in elements {
    if element.isAccessibilityElement {
      result.append(element)
    } else if let children = element.accessibilityElements {
      result += stops(children)
    }
  }
  return result
}
