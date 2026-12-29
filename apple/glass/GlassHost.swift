import ObjectiveC
import UIKit

private func boxEdgeContent(_ view: some UIView) -> UIView { view }
private func boxEdgeFace(_ view: some UIView) -> UIView { view }
private func ordersMaterialChildren<T>(_: T.Type) -> Bool { false }

// The two glass materials occupy slots 21 and 22 of the material table.
private func isGlassMaterial(_ material: UInt32) -> Bool {
  material == 21 || material == 22
}

// `progressive-blur` is the last material in kernel MATERIALS: a backdrop blur at the top of the view
// that fades to clear at its bottom, sized by the view's own bounds.
// `ProgressiveBlur.swift` draws it, and only a plan that names it links that file.
private let progressiveMaterial: UInt32 = 37
private func progressiveBlurHook(_: some UIView, _: Float?) {}

@MainActor
func barHasGlass(_ host: SessionView, _ id: UInt32) -> Bool {
  guard let row: ExactSceneMaterial = host.snapshot?.row(id, .material) else { return false }
  return isGlassMaterial(row.material)
}

// The mask path still limits hits. Each press extends the visible area near its own edges.
private final class GlassRoom: CALayer {}

@MainActor func hasGlassRoom(_ scroll: SceneScroll?) -> Bool {
  guard let scroll, let mask = scroll.layer.mask, mask.sublayers?.last is GlassRoom else {
    return false
  }
  // A pan or resize invalidates the opening in viewport coordinates.
  if mask.frame == scroll.bounds { return true }
  mask.sublayers = nil
  return false
}

@MainActor func isGlassContact(_ button: UIControl) -> Bool {
  button is GlassContact
}

private final class GlassContact: SceneControl {
  var forwarding = false

  override func cancelTracking(with event: UIEvent?) {
    super.cancelTracking(with: event)
    // UIKit may already have delivered touchCancel during super.cancelTracking.
    if forwarding { sendActions(for: .touchCancel) }
  }
}

private final class GlassPress: UIGestureRecognizer {
  private weak var scroll: SceneScroll?
  private weak var room: GlassRoom?
  private(set) weak var target: GlassContact?

  // UIKit animates glass only for touches in its subtree. Keep authored children
  // in front and let the original control own the action and accessibility.
  func install(on view: UIView, behindChildrenIn content: UIView) {
    cancelsTouchesInView = false
    delaysTouchesEnded = false
    view.addGestureRecognizer(self)
    guard view is SceneControl else { return }
    let button = GlassContact(frame: content.bounds)
    button.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    button.isAccessibilityElement = false
    for action: UIControl.Event in [
      .touchDown, .touchDragEnter, .touchDragExit, .touchUpOutside, .touchCancel,
    ] {
      button.addAction(UIAction { [weak self] _ in self?.forward(action) }, for: action)
    }
    button.addTarget(self, action: #selector(tap), for: .touchUpInside)
    content.insertSubview(button, at: 0)
    target = button
  }

  @objc private func tap(_: UIControl, event: UIEvent?) {
    forward(.touchUpInside, event)
  }

  private func forward(_ action: UIControl.Event, _ event: UIEvent? = nil) {
    guard let target, let control = view as? SceneControl else { return }
    let action = control.isEnabled && control.isUserInteractionEnabled ? action : .touchCancel
    guard action == .touchDown || target.forwarding else { return }
    target.forwarding =
      action == .touchDown || action == .touchDragEnter || action == .touchDragExit
    guard action == .touchUpInside else { return control.sendActions(for: action) }
    // The original control reads tap count and coordinates from the ending touch.
    control.enumerateEventHandlers { handler, receiver, events, _ in
      guard events.contains(.touchUpInside) else { return }
      if let handler { control.sendAction(handler) }
      if let receiver { control.sendAction(receiver.1, to: receiver.0, for: event) }
    }
  }

  override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent) {
    super.touchesBegan(touches, with: event)
    guard room?.superlayer == nil, let view,
      let scroll = sequence(first: view, next: \.superview).dropFirst().first(where: {
        $0 is SceneScroll
      }) as? SceneScroll, let host = scroll.host
    else { return }
    let current = scroll.layer.mask
    let shape = current as? CAShapeLayer
    // The mask of `-exact-scroll-clip-margin` has no path. Its frame is the visible area.
    let hasMargin = current != nil && shape == nil
    guard hasMargin || scroll.clipsToBounds || hasGlassRoom(scroll) else { return }
    let frame = hasMargin ? current!.frame : scroll.bounds
    let rect = scroll.convert(view.bounds, from: view).offsetBy(dx: -frame.minX, dy: -frame.minY)
    let port = shape?.path?.boundingBoxOfPath ?? CGRect(origin: .zero, size: frame.size)
    let expanded = rect.insetBy(dx: -8, dy: -8)
    guard port.contains(rect), !port.contains(expanded) else { return }
    let mask = current ?? CAShapeLayer()
    suppressLayerActions(mask)
    mask.frame = frame
    let room = GlassRoom()
    suppressLayerActions(room)
    room.frame = expanded
    room.backgroundColor = UIColor.black.cgColor
    mask.addSublayer(room)
    if scroll.layer.mask !== mask { scroll.layer.mask = mask }
    (self.scroll, self.room) = (scroll, room)
    host.clip(UInt32(scroll.tag), scroll)
  }

  override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent) {
    super.touchesEnded(touches, with: event)
    state = .failed
  }
  override func reset() {
    super.reset()
    releaseRoom()
  }

  func detach() {
    releaseRoom()
    if let target, target.isTracking || target.forwarding { target.cancelTracking(with: nil) }
    target?.removeFromSuperview()
    view?.removeGestureRecognizer(self)
  }

  private func releaseRoom() {
    defer { room = nil }
    guard let scroll, let room, let mask = room.superlayer, mask === scroll.layer.mask else {
      return
    }
    room.removeFromSuperlayer()
    scroll.host?.clip(UInt32(scroll.tag), scroll)
  }
}

private final class GlassEffectView: UIVisualEffectView {
  var isGroup = false
  var applied: ExactSceneMaterial?
  var press: GlassPress?
  var cornerRadii: [CGFloat]?

  override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
    let hit = super.hitTest(point, with: event)
    return (hit === self || hit === contentView) ? nil : hit
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    layoutProgressiveBlurHook(self)
  }
}
private func layoutProgressiveBlurHook(_: some UIView) {}

@MainActor
func removeEmptyMaterial(from view: UIView) {
  guard let effect = view.subviews.first as? GlassEffectView, effect.contentView.subviews.isEmpty
  else { return }
  effect.removeFromSuperview()
}

// A text view scrolls and can move its subviews by the text inset during rotation.
// Only the backdrop follows the visible bounds.
@MainActor
func layoutTextMaterial(_ editor: UITextView) {
  if let effect = editor.subviews.first(where: { $0 is GlassEffectView }),
    effect.frame != editor.bounds
  {
    effect.frame = editor.bounds
  }
}

/// Opt-in UIKit material backdrops and glass groups (LLP 1053.000).
@MainActor
private final class GlassHost {
  var entries: [UInt32: GlassEffectView] = [:]

  func sync(_ id: UInt32, on session: SessionView) {
    guard let snapshot = session.snapshot, let node = snapshot.node(id),
      let box = session.views[id]
    else { return retire(id, on: session) }
    let hostView = boxEdgeContent(box)
    guard var row: ExactSceneMaterial = snapshot.row(id, .material) else {
      return retire(id, restoringTo: hostView, on: session)
    }
    let isGroup = row.group != 0
    guard isGroup || row.material != 0 else {
      return retire(id, restoringTo: hostView, on: session)
    }
    if row.interactive == 0 {
      let enabled = node.flags & (SceneFlag.pressable | SceneFlag.disabled) == SceneFlag.pressable
      row.interactive = enabled ? 2 : 1
    }

    let effect: GlassEffectView
    if let existing = entries[id], existing.isGroup == isGroup, existing.superview === hostView {
      effect = existing
      if effect.frame != hostView.bounds { effect.frame = hostView.bounds }
      if effect.contentView.tag != Int(id) { effect.contentView.tag = Int(id) }
      if !effect.isUserInteractionEnabled { effect.isUserInteractionEnabled = true }
    } else {
      // Remount once, after the replacement effect is in place.
      retire(id, restoringTo: hostView)
      let ev = GlassEffectView(effect: nil)
      ev.autoresizingMask = [.flexibleWidth, .flexibleHeight]
      ev.frame = hostView.bounds
      ev.contentView.tag = Int(id)
      ev.isUserInteractionEnabled = true
      // A group lets its children overflow unless the box clips them.
      ev.isGroup = isGroup
      ev.clipsToBounds = !isGroup
      // Only scene children belong inside the effect. UIKit owns the editor's
      // scrolling text, selection and cursor.
      hostView.insertSubview(ev, at: 0)
      effect = ev
      entries[id] = ev
      refreshGradient(box)
      session.remountMaterialChildren(of: id)
    }

    let old = effect.applied
    if old?.material != row.material || old?.group != row.group
      || old?.group_spacing != row.group_spacing || old?.interactive != row.interactive
      || old?.tinted != row.tinted || old?.tint_light != row.tint_light
      || old?.tint_dark != row.tint_dark || old?.blur_radius != row.blur_radius
    {
      effect.applied = row
      applyEffect(to: effect, row)
      progressiveBlurHook(effect, row.material == progressiveMaterial ? row.blur_radius : nil)
      if #available(iOS 26, *), !isGroup, isGlassMaterial(row.material), row.interactive == 2 {
        if effect.press == nil {
          let press = GlassPress(target: nil, action: nil)
          press.install(on: box, behindChildrenIn: effect.contentView)
          effect.press = press
        }
      } else {
        effect.press?.detach()
        effect.press = nil
      }
    }

    let face = boxEdgeFace(box).layer
    let corners = session.layers[id] ?? (face.cornerRadius > 0 ? face : nil)
    clipCorners(id, from: corners, on: session)
  }

  func clipCorners(_ id: UInt32, from paintLayer: CALayer?, on session: SessionView) {
    guard let ev = entries[id] else { return }
    if #available(iOS 26.0, *) {
      // Glass draws a square under a layer mask. It takes its corners from the configuration only.
      let isGlass = !ev.isGroup && isGlassMaterial(ev.applied?.material ?? 0)
      let radii = isGlass ? session.fittedCorners(id) : nil
      if ev.cornerRadii != radii {
        ev.cornerRadii = radii
        let fixed = radii?.map { UICornerRadius.fixed($0) }
        ev.cornerConfiguration = .corners(
          topLeftRadius: fixed?[0], topRightRadius: fixed?[1], bottomLeftRadius: fixed?[3],
          bottomRightRadius: fixed?[2])
      }
      if isGlass {
        if ev.layer.mask != nil { ev.layer.mask = nil }
        if ev.layer.cornerRadius != 0 { ev.layer.cornerRadius = 0 }
        ev.clipsToBounds = true
        return
      }
    }
    if let m = paintLayer?.mask as? CAShapeLayer, let p = m.path {
      let c = (ev.layer.mask as? CAShapeLayer) ?? CAShapeLayer()
      (c.frame, c.contentsScale, c.path) = (m.frame, m.contentsScale, p)
      if ev.layer.mask !== c { ev.layer.mask = c }
      if ev.layer.cornerRadius != 0 { ev.layer.cornerRadius = 0 }
      ev.clipsToBounds = true
      return
    }
    if ev.layer.mask != nil { ev.layer.mask = nil }
    let radius = max(0, paintLayer?.cornerRadius ?? 0)
    if ev.layer.cornerRadius != radius { ev.layer.cornerRadius = radius }
    ev.clipsToBounds = radius > 0 || !ev.isGroup
    guard radius > 0, let l = paintLayer else { return }
    if ev.layer.cornerCurve != l.cornerCurve { ev.layer.cornerCurve = l.cornerCurve }
    if ev.layer.maskedCorners != l.maskedCorners { ev.layer.maskedCorners = l.maskedCorners }
  }

  func retire(
    _ id: UInt32, restoringTo parent: UIView? = nil, on session: SessionView? = nil,
    removingNode: Bool = false, keepingDisplay: Bool = false
  ) {
    let removed = entries.removeValue(forKey: id)
    removed?.press?.detach()
    removed?.press = nil
    guard !keepingDisplay, let effect = removed else { return }
    // Keep retained children in the window when their backdrop leaves.
    if !removingNode, let parent = parent ?? effect.superview {
      for child in effect.contentView.subviews { parent.addSubview(child) }
    }
    effect.removeFromSuperview()
    if !removingNode { session?.remountMaterialChildren(of: id) }
  }

  private func applyEffect(to ev: GlassEffectView, _ row: ExactSceneMaterial) {
    ev.contentView.backgroundColor = nil
    if row.group != 0 {
      if #available(iOS 26.0, *) {
        let container = UIGlassContainerEffect()
        container.spacing = CGFloat(row.group_spacing)
        ev.effect = container
      } else {
        ev.effect = nil
      }
    } else if isGlassMaterial(row.material) {
      let material = row.material
      let tint = glassTint(row)
      if #available(iOS 26.0, *) {
        let glass = UIGlassEffect(style: material == 22 ? .clear : .regular)
        glass.isInteractive = row.interactive == 2
        glass.tintColor = tint
        ev.effect = glass
      } else {
        let fallbackStyle: UIBlurEffect.Style =
          material == 22 ? .systemUltraThinMaterial : .systemThinMaterial
        ev.effect = UIBlurEffect(style: fallbackStyle)
        ev.contentView.backgroundColor =
          tint
          ?? UIColor { traits in
            if traits.userInterfaceStyle == .dark {
              return UIColor(white: 0.15, alpha: material == 22 ? 0.15 : 0.32)
            }
            return UIColor(white: 1.0, alpha: material == 22 ? 0.18 : 0.42)
          }
      }
    } else if row.material == progressiveMaterial {
      ev.effect = nil
    } else {
      ev.effect = UIBlurEffect(style: blurStyle(for: row.material))
    }
  }

  private func blurStyle(for material: UInt32) -> UIBlurEffect.Style {
    switch material {
    case 1: return .systemUltraThinMaterial
    case 2, 24, 26, 27: return .systemThinMaterial
    case 3, 25, 35, 36: return .systemMaterial
    case 4, 29, 30, 32, 34: return .systemThickMaterial
    case 5, 23, 28, 33: return .systemChromeMaterial
    case 6: return .systemUltraThinMaterialLight
    case 7: return .systemThinMaterialLight
    case 8: return .systemMaterialLight
    case 9: return .systemThickMaterialLight
    case 10: return .systemChromeMaterialLight
    case 11: return .systemUltraThinMaterialDark
    case 12: return .systemThinMaterialDark
    case 13: return .systemMaterialDark
    case 14: return .systemThickMaterialDark
    case 15, 31: return .systemChromeMaterialDark
    case 16: return .regular
    case 17: return .prominent
    case 18: return .light
    case 19: return .extraLight
    case 20: return .dark
    default: return .systemMaterial
    }
  }

  private func glassTint(_ row: ExactSceneMaterial) -> UIColor? {
    guard row.tinted != 0, (row.tint_light | row.tint_dark) & 255 != 0 else { return nil }
    if row.tint_light == row.tint_dark { return Self.unpack(row.tint_light) }
    return UIColor { Self.unpack($0.userInterfaceStyle == .dark ? row.tint_dark : row.tint_light) }
  }

  private static func unpack(_ packed: UInt32) -> UIColor {
    UIColor(
      red: CGFloat((packed >> 24) & 0xFF) / 255.0,
      green: CGFloat((packed >> 16) & 0xFF) / 255.0,
      blue: CGFloat((packed >> 8) & 0xFF) / 255.0,
      alpha: CGFloat(packed & 0xFF) / 255.0)
  }
}

@MainActor func materialBackdropLayer(_ host: SessionView, _ id: UInt32) -> CALayer? {
  host.glassHost?.entries[id]?.layer
}

extension SessionView {
  private static let glassToken = NSObject()
  private static let glassKey = UnsafeRawPointer(Unmanaged.passUnretained(glassToken).toOpaque())
  fileprivate var glassHost: GlassHost? {
    get { objc_getAssociatedObject(self, Self.glassKey) as? GlassHost }
    set {
      objc_setAssociatedObject(self, Self.glassKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  func syncMaterialFace(_ id: UInt32) {
    if let glassHost { return glassHost.sync(id, on: self) }
    let host = GlassHost()
    glassHost = host
    host.sync(id, on: self)
  }

  func materialMountTarget(for view: UIView) -> UIView {
    guard view.tag > 0, let effect = glassHost?.entries[UInt32(view.tag)],
      effect.superview === boxEdgeContent(view)
    else { return view }
    return effect.contentView
  }

  func glassPressTarget(in content: UIView) -> UIView? {
    guard let id = UInt32(exactly: content.tag),
      let effect = glassHost?.entries[id], effect.contentView === content
    else { return nil }
    return effect.press?.target
  }

  func clipMaterialCorners(_ id: UInt32, _ layer: CALayer?) {
    glassHost?.clipCorners(id, from: layer, on: self)
  }

  func retireMaterialView(_ id: UInt32, _ view: UIView, keepingDisplay: Bool = false) {
    glassHost?.retire(
      id, restoringTo: view, on: self, removingNode: true, keepingDisplay: keepingDisplay)
  }

  func resetRecycledMaterialView(_ id: UInt32, _ view: UIView) {
    if let scroll = view as? SceneScroll, hasGlassRoom(scroll) {
      scroll.layer.mask?.sublayers = nil
      clip(id, scroll)
    }
    glassHost?.retire(id, restoringTo: boxEdgeContent(view), on: self, removingNode: false)
  }

  // Switching the material moves views and standalone paint layers between
  // containers. Viewless descendants share their parent's sibling order.
  fileprivate func remountMaterialChildren(of id: UInt32) {
    guard !ordersMaterialChildren(SessionView.self), let snapshot else { return }
    var stack = Array(paintChildren(id, in: snapshot).reversed())
    var (lastView, lastLayer) = ([ObjectIdentifier: UIView](), [ObjectIdentifier: CALayer]())
    while let child = stack.popLast() {
      mount(
        child, ordering: true, tail: false, framing: true,
        lastView: &lastView, lastLayer: &lastLayer)
      if views[child] == nil {
        stack.append(contentsOf: paintChildren(child, in: snapshot).reversed())
      }
    }
  }

  func refreshMaterialAppearance() {
    guard let glassHost else { return }
    for id in Array(glassHost.entries.keys) { glassHost.sync(id, on: self) }
  }

  func detachMaterialHost() {
    guard let glassHost else { return }
    for effect in glassHost.entries.values {
      effect.press?.detach()
      effect.removeFromSuperview()
    }
    self.glassHost = nil
  }
}
