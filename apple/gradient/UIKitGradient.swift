import UIKit

// A mount can precede trait propagation. Forcing an update here reenters the host's style pass.
@MainActor func gradientIsDark(_ view: UIView) -> Bool {
  // Before iOS 17 ordinary view overrides did not cross controller boundaries.
  guard #available(iOS 17, *) else { return view.traitCollection.userInterfaceStyle == .dark }
  let scheme = UITraitUserInterfaceStyle.self
  var root = view
  for ancestor in sequence(first: view, next: \.superview) {
    root = ancestor
    if ancestor.traitOverrides.contains(scheme) {
      return ancestor.traitOverrides.userInterfaceStyle == .dark
    }
    let local = ancestor.overrideUserInterfaceStyle
    if local != .unspecified { return local == .dark }
    guard let controller = ancestor.next as? UIViewController else { continue }
    if controller.traitOverrides.contains(scheme) {
      return controller.traitOverrides.userInterfaceStyle == .dark
    }
    let inherited = controller.parent?.overrideTraitCollection(forChild: controller)
    if let style = inherited?.userInterfaceStyle, style != .unspecified { return style == .dark }
    let style = controller.overrideUserInterfaceStyle
    if style != .unspecified { return style == .dark }
    if controller.presentingViewController != nil && controller.parent == nil {
      // UIKit resolves presentation overrides differently when a sheet has its own window.
      let overridden = controller.presentationController?.traitOverrides.contains(scheme)
      if overridden != true { root = ancestor.window ?? ancestor }
      break
    }
  }
  return root.traitCollection.userInterfaceStyle == .dark
}

@MainActor func syncGradient(_ host: SessionView, _ id: UInt32, _ snapshot: Snapshot) {
  guard let view = host.views[id] else { return }
  let backing = host.layers[id]
  let owner = backing ?? boxEdgeFace(view).layer
  let bounds = backing?.bounds ?? host.paintBounds(id, view)
  // A box without a size has no row. Its layers stay, because a transition can still close it. A
  // gradient that the same change removes stays too, because nothing tells the two apart.
  if bounds.isEmpty, snapshot.row(id, .lineargradient) as ExactSceneLinearGradient? == nil,
    let layer = NativeGradient.current(view)?.layer
  {
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    // Painting a box of another size removes what is in its paint layer.
    if layer.superlayer !== owner { owner.insertSublayer(layer, at: 0) }
    layer.frame = bounds
    for above in layer.sublayers ?? [] { above.frame = layer.bounds }
    return CATransaction.commit()
  }
  NativeGradient.configure(view, snapshot, id)
  guard let gradient = NativeGradient.current(view) else { return }
  let paint = { gradient.paint(owner, dark: gradientIsDark(view), bounds: bounds) }
  guard gradient.layer.superlayer === owner, gradient.layer.frame != bounds else { return paint() }
  joinLayout(host, gradient.layer, ["position", "bounds"], paint)
}

private func boxEdgeFace(_ view: some UIView) -> UIView { view }
private func joinLayout(_: some UIView, _: CALayer, _: [String], _ change: () -> Void) { change() }

/// Keeps the layers of a gradient with a box whose size is in transition, and returns them.
@MainActor func resizeGradient(_ host: SessionView, _ id: UInt32, with face: CALayer) -> [CALayer] {
  guard let gradient = host.views[id].flatMap(NativeGradient.current) else { return [] }
  let layers =
    [gradient.layer] + (gradient.layer.sublayers ?? []).compactMap { $0 as? CAGradientLayer }
  let clock = ["width", "height"].compactMap {
    face.animation(forKey: "exact.bounds.size." + $0) as? CABasicAnimation
  }.max { $0.beginTime < $1.beginTime }
  // A transition with a delay and no duration holds the first size.
  let holds = clock.map { $0.fromValue as? CGFloat == $0.toValue as? CGFloat } ?? false
  let ends = layers.map { ($0.type, start: $0.startPoint, end: $0.endPoint) }
  // With another number of layers, a layer can belong to another gradient than before.
  let last = gradient.ends.count == ends.count ? gradient.ends : ends
  for (index, layer) in layers.enumerated() {
    layer.followSize(of: face)
    // The ends are fractions of the box, so those of a diagonal line or a circle change with its
    // size. They move linearly, so they are approximate between the two sizes. A new direction is
    // not in transition and shows at once, with the ends for the last size.
    let (old, new) = (last[index], ends[index])
    let turns =
      old.0 == new.0 && (old.end.x - old.start.x).hasSign(of: new.end.x - new.start.x)
      && (old.end.y - old.start.y).hasSign(of: new.end.y - new.start.y)
    for (key, from, to) in [
      ("startPoint", old.start, new.start), ("endPoint", old.end, new.end),
    ] {
      let name = "exact." + key
      let running = layer.animation(forKey: name) as? CABasicAnimation
      if let running, running.beginTime == clock?.beginTime,
        holds ? turns : running.toValue as? CGPoint == to
      {
        continue
      }
      let shown = running == nil ? from : layer.presentation()?.value(forKey: key) as? CGPoint
      layer.removeAnimation(forKey: name)
      guard turns, running?.beginTime != clock?.beginTime, let shown, shown != to,
        let track = clock?.copy() as? CABasicAnimation
      else { continue }
      (track.keyPath, track.fromValue, track.toValue) = (key, shown, holds ? shown : to)
      layer.add(track, forKey: name)
    }
  }
  gradient.ends = ends
  return layers
}

@MainActor func stopGradientEnds(_ layers: [CALayer]) {
  for layer in layers {
    for key in ["startPoint", "endPoint"] { layer.removeAnimation(forKey: "exact." + key) }
  }
}

extension CGFloat {
  fileprivate func hasSign(of other: CGFloat) -> Bool {
    (self > 0, self < 0) == (other > 0, other < 0)
  }
}

@MainActor func resetGradient(_ view: UIView) { NativeGradient.clear(view) }

@MainActor func refreshGradient(_ view: UIView) {
  NativeGradient.current(view)?.refresh(dark: gradientIsDark(view))
}

@MainActor func refreshGradientForTraits(_ view: UIView) {
  NativeGradient.current(view)?.refresh(dark: view.traitCollection.userInterfaceStyle == .dark)
}
