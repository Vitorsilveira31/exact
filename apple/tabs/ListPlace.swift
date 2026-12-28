import UIKit

/// Puts the tab controller into the nearest view that holds both the tab list and the pages, right
/// after the list, so that what comes later or has a higher rank covers the pages. The controller
/// fills `target`. Returns false if a view on the way from there would cut or scroll it.
@MainActor func placeAtList(
  _ tbc: UITabBarController, _ bar: UInt32, _ outlet: UInt32, in target: UIView,
  on session: SessionView
) -> Bool {
  guard let scene = session.snapshot, let page = session.entryGroups()[outlet]?.first
  else { return false }
  func ancestors(_ id: UInt32) -> some Sequence<UInt32> {
    sequence(first: id) { UInt32(exactly: scene.parent($0)) }.dropFirst()
  }
  let around = Set(ancestors(page.node))
  var (list, holder) = (bar, UInt32?.none)
  for id in ancestors(bar) where session.views[id] != nil {
    if around.contains(id) {
      holder = id
      break
    }
    // A box around the list alone does not fade or clip the pages.
    list = id
  }
  guard let parent = session.placement(list)?.0, canPlaceTabs(in: parent, over: target)
  else { return false }
  let view: UIView = tbc.view
  view.layer.zPosition = session.mountedRank(list, scene)
  let siblings = holder.map(scene.children) ?? session.mountedRoots
  let last = lastLayer(siblings, through: list, below: view.layer, in: parent, session, scene)
  let layers = parent.layer.sublayers ?? []
  let index = last.flatMap { layers.firstIndex(of: $0) } ?? -1
  if view.superview === parent, layers.dropFirst(index + 1).first === view.layer { return true }
  let owner = tbc.parent == nil ? session.hostViewController() : nil
  owner?.addChild(tbc)
  view.frame = parent.convert(target.bounds, from: target)
  let below = parent.subviews.last { sibling in
    sibling !== view && layers.firstIndex(of: sibling.layer).map { $0 <= index } == true
  }
  if let below {
    parent.insertSubview(view, aboveSubview: below)
  } else {
    parent.insertSubview(view, at: 0)
  }
  if let last, last !== below?.layer { parent.layer.insertSublayer(view.layer, above: last) }
  if let owner { tbc.didMove(toParent: owner) }
  return true
}

/// The front layer in `parent` of the list or of what the app wrote before it. One with a higher
/// rank than the tabs covers them from any place.
@MainActor private func lastLayer(
  _ siblings: [UInt32], through list: UInt32, below tabs: CALayer, in parent: UIView,
  _ session: SessionView, _ scene: Snapshot
) -> CALayer? {
  var last: CALayer?
  func reaches(_ id: UInt32) -> Bool {
    let view = session.views[id]
    if let layer = view?.layer ?? session.layers[id], layer.superlayer === parent.layer,
      layer.zPosition <= tabs.zPosition
    {
      last = layer
    }
    // A mounted view and a page hold their own children.
    let children = view == nil && session.entryByNode[id] == nil ? scene.children(id) : []
    return children.contains(where: reaches) || id == list
  }
  _ = siblings.contains(where: reaches)
  return last
}
