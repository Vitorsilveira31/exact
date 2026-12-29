struct MacPointerTarget {
  var down = false
  var motion = false
  var up = false
  var wheel = false
  var cursor: NSCursor?
  var touch: UInt32 = 0
  var double = false

  var listens: Bool { down || motion || up || touch & 4 != 0 }
  /// `touch` marks a swipe beside the bits of `touch-action` and a layout pan.
  var swipes: Bool { macosHasSwipes && touch & 32 != 0 }
  /// A double-click needs no capture: AppKit sends its release to the view that the click went
  /// down in.
  var takesDrag: Bool { listens || swipes || double }
  var hits: Bool { takesDrag || wheel || cursor != nil }
}

func macHasPointerTarget(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  exact_snapshot_row(snapshot.raw, SceneTable.pointertarget.rawValue, UInt64(id)) != nil
    || exact_snapshot_row(snapshot.raw, SceneTable.transform.rawValue, UInt64(id)) != nil
    || macSwipes(snapshot, id)
}

@MainActor private let macPointerCursors: [String: NSCursor] = [
  "col-resize": .resizeLeftRight, "ew-resize": .resizeLeftRight,
  "row-resize": .resizeUpDown, "ns-resize": .resizeUpDown,
  "e-resize": .resizeRight, "w-resize": .resizeLeft,
  "n-resize": .resizeUp, "s-resize": .resizeDown,
  "grab": .openHand, "grabbing": .closedHand, "pointer": .pointingHand,
  "text": .iBeam, "crosshair": .crosshair, "not-allowed": .operationNotAllowed,
  "copy": .dragCopy, "default": .arrow,
]

@MainActor func applyMacPointerTarget(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {
  guard let box = view as? SceneBoxView else {
    return applyMacTextWheel(view, snapshot, id)
  }
  let transform: ExactSceneTransform? = snapshot.row(id, .transform)
  let row: ExactScenePointerTarget? = snapshot.row(id, .pointertarget)
  box.pointerTarget = MacPointerTarget(
    down: row?.down ?? 0 != 0, motion: row?.motion ?? 0 != 0, up: (row?.up ?? 0) & 1 != 0,
    wheel: row?.wheel ?? 0 != 0 || row?.history ?? 0 != 0,
    cursor: row.flatMap { _ in macPointerCursors[snapshot.sideText(id, .pointertarget)] },
    touch: (transform?.touch_action ?? 0) | (macSwipes(snapshot, id) ? 32 : 0),
    double: (row?.up ?? 0) & 2 != 0)
}

@MainActor func macMounts(_ host: SessionView, _ id: UInt32, _ view: NSView) -> Bool {
  let mounted = host.views[id]
  return mounted === view || (mounted as? SceneIdentifiedView)?.pad === view
}

@MainActor func macPointerBox(_ hit: NSView?, _ accepts: (SceneBoxView) -> Bool) -> SceneBoxView? {
  guard let box = hit as? SceneBoxView else { return nil }
  let path = sequence(first: box) { $0.isPressable ? nil : $0.enclosingBox }
  return path.first { !$0.isDisabled && !$0.pointerEventsNone && accepts($0) }
}

@MainActor /* $final */ class MacPointerInput {
  private let wheelInput = MacWheelInput()

  fileprivate class Listener {
    weak var owner: SceneBoxView?
    var target: (node: UInt32, generation: UInt32)

    init(_ box: SceneBoxView?, _ node: ExactSceneNode) {
      owner = box
      target = (node.node, node.generation)
    }
  }

  fileprivate final class Contact: Listener {
    weak var slider: NSView?
    var observers: [Listener] = []
    var button: Listener?
    var nativeLink = false
    var canDrag = false
    var last: NSEvent
    var dragged = false
    var ending = false
    var touch: UInt32
    var panning = false
    var movement = MacMovement()
    var delivered: NSPoint
    var velocity: NSPoint = .zero
    private var lastMotion: TimeInterval

    @MainActor init(_ box: SceneBoxView?, _ node: ExactSceneNode, _ event: NSEvent) {
      last = event
      touch = box?.pointerTarget.touch ?? 0
      delivered = event.locationInWindow
      lastMotion = event.timestamp
      super.init(box, node)
    }

    func record(_ event: NSEvent) {
      defer { last = event }
      let p = event.locationInWindow
      guard canDrag else { return }
      if !dragged {
        let dx = abs(p.x - delivered.x)
        let dy = abs(p.y - delivered.y)
        guard dx * dx + dy * dy > 16 else { return }
        dragged = true
        guard event.type == .leftMouseDragged, touch & 4 != 0 else { return }
        let axis = touch & 3
        panning = axis < 2 || (axis == 2 ? dy > dx : dx > dy)
      }
      guard panning else { return }
      let q = last.locationInWindow
      let dt = event.timestamp - last.timestamp
      if p != q {
        velocity = dt > 0 ? NSPoint(x: (p.x - q.x) / dt, y: (q.y - p.y) / dt) : .zero
        lastMotion = event.timestamp
      } else if event.timestamp - lastMotion > 0.1 {
        velocity = .zero
      }
    }
  }

  fileprivate var held: Contact?
  private var pending: Contact?
  private var hoverContact: Contact?
  private var frame: CADisplayLink?
  fileprivate weak var sessionView: SessionView?

  func cursor(_ hit: NSView?) -> NSCursor? {
    let captured = held.flatMap { c in sessionView.flatMap { live(c, $0) } }
    if held?.ending == false, let cursor = captured?.pointerTarget.cursor { return cursor }
    return macPointerBox(hit) { $0.pointerTarget.cursor != nil }?.pointerTarget.cursor
  }

  fileprivate func grip(_ id: UInt32) -> Bool { false }
  fileprivate func track(_ c: Contact, _ phase: UInt32) -> Bool { false }
  fileprivate func key(_ event: NSEvent, _ active: () -> NSWindow?) -> Bool { false }
  fileprivate func animate() -> Bool { false }

  fileprivate func startsPan(_ box: SceneBoxView, _ event: NSEvent) -> Bool {
    let policy = box.pointerTarget.touch
    guard policy & 4 != 0 else { return false }
    guard policy >> 8 != 0 else { return true }
    let p = event.locationInWindow
    let b = box.convert(box.bounds, to: nil)
    guard p.x >= b.minX, p.x <= b.maxX, p.y >= b.minY, p.y <= b.maxY else { return false }
    let distance: CGFloat
    switch (policy >> 6) & 3 {
    case 0: distance = p.x - b.minX
    case 1: distance = b.maxX - p.x
    case 2: distance = b.maxY - p.y
    default: distance = p.y - b.minY
    }
    return distance <= CGFloat(Float(bitPattern: (policy >> 8) << 7))
  }

  private func listeners(_ host: SessionView, _ hit: NSView?, up: Bool = false) -> [Listener] {
    guard let box = hit as? SceneBoxView, let scene = host.snapshot else { return [] }
    return sequence(first: box, next: \.enclosingBox).compactMap { view in
      let target = view.pointerTarget
      guard target.up || (!up && target.down), !view.isDisabled,
        !view.pointerEventsNone, !scene.inert(view.nodeId), let node = scene.node(view.nodeId)
      else { return nil }
      return Listener(view, node)
    }
  }

  fileprivate func contact(_ host: SessionView, _ hit: NSView?, _ event: NSEvent) -> Contact? {
    guard let snapshot = host.snapshot, let first = hit as? SceneBoxView else { return nil }
    if event.type == .leftMouseDown {
      let path = sequence(first: first, next: \.enclosingBox)
      let eligible = path.lazy.filter {
        !$0.isDisabled && !$0.pointerEventsNone && !snapshot.inert($0.nodeId)
      }
      // An enclosing listener can observe a button, but a layout pan stops at the button.
      let drag = macPointerBox(hit) { box in
        let t = box.pointerTarget
        return !snapshot.inert(box.nodeId)
          && (startsPan(box, event) || (t.motion && t.down && t.up) || grip(box.nodeId))
      }
      let box =
        drag
        ?? eligible.first {
          let t = $0.pointerTarget
          return t.down || t.motion || t.up
        }
      guard let box,
        macMovesWindow(hit, unless: box) != true, let node = snapshot.node(box.nodeId)
      else { return nil }
      let c = Contact(box, node, event)
      c.canDrag = drag != nil
      if !startsPan(box, event) { c.touch &= ~4 }
      return c
    }
    guard let box = macPointerBox(hit, { $0.pointerTarget.motion && !snapshot.inert($0.nodeId) }),
      let node = snapshot.node(box.nodeId)
    else { return nil }
    let c = pending ?? hoverContact ?? Contact(box, node, event)
    if hoverContact == nil || c.owner !== box || c.target != (node.node, node.generation) {
      c.owner = box
      c.movement.previous = nil
    }
    hoverContact = c
    c.target = (node.node, node.generation)
    c.last = event
    c.ending = false
    return c
  }

  private func live(_ contact: Listener, _ host: SessionView) -> SceneBoxView? {
    let (id, generation) = contact.target
    guard let box = contact.owner, macMounts(host, id, box), box.nodeId == id,
      let snapshot = host.snapshot, snapshot.node(id)?.generation == generation,
      !snapshot.inert(id), !box.isDisabled, !box.pointerEventsNone,
      !box.isHiddenOrHasHiddenAncestor, box.window === host.pointerRoot.window
    else { return nil }
    return box
  }

  /// Several elements can hear one event, and each reports the same distance.
  private func reach(_ host: SessionView, _ c: Contact, _ event: NSEvent) {
    guard macPointerMovement else { return }
    c.movement.previous = host.pointerRoot.convert(event.locationInWindow, from: nil)
  }

  private func post(
    _ host: SessionView, _ c: Listener, _ kind: SceneNativeEvent, _ event: NSEvent,
    _ movement: MacMovement
  ) {
    guard let box = live(c, host) else { return }
    post(host, c, box, kind, event, movement)
  }

  private func post(
    _ host: SessionView, _ c: Listener, _ box: NSView, _ kind: SceneNativeEvent,
    _ event: NSEvent, _ movement: MacMovement
  ) {
    let offset = box.convert(event.locationInWindow, from: nil)
    let point = host.pointerRoot.convert(event.locationInWindow, from: nil)
    let pressed = kind != .pointerup && kind != .pointercancel && event.type != .mouseMoved
    let pressure = pressed ? (event.pressure > 0 ? min(event.pressure, 1) : 0.5) : 0
    var payload =
      "\(offset.x),\(offset.y),\(point.x),\(point.y),\(pressure),\(pressed ? 1 : 0),\(macPointerModifiers(event))"
      + macCharacterRange(nil, nil)
    // A display turn can combine several moves. Measure from the last point the action heard.
    if macPointerMovement {
      let last = movement.previous ?? point
      payload += ";\(point.x - last.x),\(point.y - last.y)"
    }
    // A drag takes the pointer, so its events name the element that holds it.
    if macPointerTarget, let held, held.dragged { payload += "!\(held.target.node)" }
    send(host, c.target, kind, payload)
  }

  private func pan(
    _ host: SessionView, _ c: Contact, ending: Bool = false, interrupted: Bool = false
  ) {
    guard c.panning, (live(c, host)?.pointerTarget.touch ?? 0) & 63 == c.touch & 63 else { return }
    let p = c.last.locationInWindow
    let scale = host.pointerRoot === host ? host.pageZoom.factor : 1
    if p != c.delivered {
      let previous = c.delivered
      c.delivered = p
      send(host, c.target, .pan, "\((p.x - previous.x) / scale),\((previous.y - p.y) / scale)")
    }
    guard ending, held === c, (live(c, host)?.pointerTarget.touch ?? 0) & 63 == c.touch & 63 else {
      return
    }
    finishPan(
      host, c, interrupted ? .zero : NSPoint(x: c.velocity.x / scale, y: c.velocity.y / scale),
      interrupted)
  }

  private func finishPan(
    _ host: SessionView, _ c: Contact, _ velocity: NSPoint, _ interrupted: Bool
  ) {
    guard c.panning else { return }
    c.panning = false
    if interrupted && c.touch & 16 != 0 {
      send(host, c.target, .pancancel, "")
    } else if c.touch & 8 != 0 {
      send(host, c.target, .panrelease, "\(velocity.x),\(velocity.y)")
    }
  }

  @discardableResult fileprivate func send(
    _ host: SessionView, _ key: (UInt32, UInt32), _ kind: SceneNativeEvent, _ value: String
  ) -> Bool {
    guard let snapshot = host.snapshot, let session = host.session else { return false }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: key.0, generation: key.1)
    let delivered = postAppNativeEvent(session, target, kind.rawValue, value, snapshot)
    if delivered || !macCoreOffMain { host.take() }
    return delivered
  }

  fileprivate func schedule(_ host: SessionView, _ c: Contact? = nil) {
    guard pending == nil else { return }
    pending = c
    sessionView = host
    let root = host.pointerRoot
    if root.window?.occlusionState.contains(.visible) == true {
      if frame == nil {
        frame = root.displayLink(target: self, selector: #selector(step))
        frame?.add(to: .main, forMode: .common)
      }
      frame?.isPaused = false
    } else if c == nil {
      DispatchQueue.main.asyncAfter(deadline: .now() + 1.0 / 60) { [weak self] in self?.step() }
    } else {
      DispatchQueue.main.async { [weak self] in self?.step() }
    }
  }

  @objc fileprivate func step() {
    if let c = pending, let host = sessionView {
      pending = nil
      let movement = c.movement
      reach(host, c, c.last)
      if c.owner?.pointerTarget.motion == true { post(host, c, .pointermove, c.last, movement) }
      if held === c { pan(host, c) }
    }
    if animate() {
      if frame == nil, let host = sessionView { schedule(host) }
    } else if held != nil {
      frame?.isPaused = true
    } else {
      frame?.invalidate()
      frame = nil
    }
  }

  // NSSlider consumes the drag and release inside mouseDown. Keep the contact here so
  // losing the key window or opening a sheet can still end it during that loop.
  func sliderMoved(_ host: SessionView, _ slider: NSView) -> Bool {
    guard let c = held, c.slider === slider else { return false }
    guard let event = NSApp.currentEvent, event.type == .leftMouseDragged, c.last !== event
    else { return true }
    c.record(event)
    let movement = c.movement
    reach(host, c, event)
    if let row: ExactScenePointerTarget = host.snapshot?.row(c.target.node, .pointertarget),
      row.motion != 0
    {
      post(host, c, slider, .pointermove, event, movement)
    }
    return held === c
  }

  func trackSlider(
    _ host: SessionView, _ view: NSView, _ id: UInt32, _ event: NSEvent, _ track: (Bool) -> Void
  ) -> Bool {
    guard let generation = host.snapshot?.node(id)?.generation else { return false }
    if held != nil || pending != nil { end(host) }
    leaveHover()
    host.flushPendingFocusOut()
    guard held == nil, host.views[id] === view, macFormControlNodeId(view) == id,
      let scene = host.snapshot, let node = scene.node(id), node.generation == generation,
      node.flags & SceneFlag.disabled == 0, !scene.inert(id), !view.isHiddenOrHasHiddenAncestor
    else { return false }
    guard let row: ExactScenePointerTarget = scene.row(id, .pointertarget),
      row.down != 0 || row.up & 1 != 0 || row.motion != 0
    else {
      track(false)
      return true
    }
    let c = Contact(nil, node, event)
    sessionView = host
    c.slider = view
    held = c
    reach(host, c, event)
    if row.down != 0 { post(host, c, view, .pointerdown, event, c.movement) }
    guard held === c else { return false }
    track(true)
    guard held === c else { return false }
    let up = NSApp.currentEvent
    return end(host, release: up?.type == .leftMouseUp ? up : c.last)
  }

  func revalidate(_ host: SessionView) {
    guard let c = held ?? pending else { return }
    if let slider = c.slider {
      let (id, generation) = c.target
      guard host.views[id] === slider, macFormControlNodeId(slider) == id,
        let scene = host.snapshot,
        let node = scene.node(id), node.generation == generation
      else { return cancel() }
      if scene.inert(id) || node.flags & SceneFlag.disabled != 0
        || slider.isHiddenOrHasHiddenAncestor
      {
        end(host)
      }
      return
    }
    guard let box = live(c, host) else { return cancel() }
    guard c === held, c.touch & 4 != 0, box.pointerTarget.touch & 4 == 0 else { return }
    // A pointer listener can still own this contact. A pan needs a new down.
    c.touch &= ~4
    if !box.pointerTarget.listens { cancel() }
    finishPan(host, c, .zero, true)
  }

  func cancel() {
    if held?.slider != nil, let host = sessionView { end(host) }
    wheelInput.cancel()
    frame?.invalidate()
    frame = nil
    pending = nil
    hoverContact = nil
    (held?.button?.owner as? SceneControlView)?.setPressed(false)
    held = nil
  }

  @discardableResult func end(_ host: SessionView, release: NSEvent? = nil) -> Bool {
    if release == nil { wheelInput.cancel() }
    guard let c = held ?? pending, !c.ending else { return false }
    c.ending = true
    if let slider = c.slider {
      held = nil
      let (id, generation) = c.target
      guard host.views[id] === slider, macFormControlNodeId(slider) == id,
        let scene = host.snapshot,
        scene.node(id)?.generation == generation
      else { return false }
      if let row: ExactScenePointerTarget = scene.row(id, .pointertarget), row.up & 1 != 0 {
        post(
          host, c, slider, release == nil ? .pointercancel : .pointerup, release ?? c.last,
          c.movement)
      }
      return release != nil
    }
    if pending != nil { step() }
    guard held === c else { return false }
    if let release { c.record(release) } else { c.velocity = .zero }
    pan(host, c, ending: true, interrupted: release == nil)
    guard held === c else { return false }
    var recipients: [Listener] = []
    if let release, !c.dragged {
      recipients = listeners(host, host.contentHit(at: release.locationInWindow), up: true)
    }
    recipients.removeAll { hit in c.observers.contains { $0.target == hit.target } }
    recipients += c.observers.filter { $0.owner?.pointerTarget.up == true }
    for listener in recipients {
      guard held === c else { return false }
      post(
        host, listener, release == nil ? .pointercancel : .pointerup, c.last, c.movement)
    }
    guard held === c else { return false }
    if release == nil || !track(c, 2) { cancel() }
    return true
  }

  /// A move that still waits for the display must not arrive after the pointer has left.
  func leaveHover() {
    if macPointerMovement { hoverContact = nil }
    if pending !== held { pending = nil }
  }

  func moved(_ host: SessionView, _ event: NSEvent, _ hit: NSView?) {
    guard held == nil else { return }
    guard let c = contact(host, hit, event) else { return leaveHover() }
    schedule(host, c)
  }

  func route(_ host: SessionView, _ event: NSEvent, from sender: NSWindow? = nil) -> Bool {
    func activeWindow() -> NSWindow? {
      guard let window = sender ?? host.window, event.belongs(to: window) else { return nil }
      return host.activePointerRoot(in: window)?.window
    }
    switch event.type {
    case .scrollWheel: return wheelInput.route(host, event, sender ?? host.window)
    case .keyDown, .flagsChanged: return key(event, activeWindow)
    case .leftMouseDown:
      guard activeWindow() != nil else { return false }
      if pending != nil || held != nil { end(host) }
      guard held == nil, activeWindow() != nil else { return false }
      guard let hit = host.contentHit(at: event.locationInWindow) as? SceneBoxView,
        !hit.isDisabled
      else { return false }
      let button = sequence(first: hit, next: \.enclosingBox).first {
        $0.isPressable && !$0.isDisabled && !$0.pointerEventsNone && !$0.isInert
      }
      guard let c = contact(host, hit, event) else { return false }
      // Keep observing the click while AppKit tracks a draggable link outside a card.
      if let button, button.axRole == .link, !c.canDrag {
        c.nativeLink = button.accessibilityURL() != nil || !button.gestureRecognizers.isEmpty
      }
      c.observers = listeners(host, hit)
      if !c.nativeLink, let button, let node = host.snapshot?.node(button.nodeId) {
        c.button = Listener(button, node)
      }
      host.flushPendingFocusOut()
      guard held == nil, activeWindow() != nil, live(c, host) != nil else { return true }
      sessionView = host
      held = c
      if let button = c.button, let control = live(button, host) as? SceneControlView {
        focusMacList(control)
        control.setPressed(true)
      }
      _ = track(c, 0)
      reach(host, c, event)
      for listener in c.observers where listener.owner?.pointerTarget.down == true {
        guard held === c else { break }
        post(host, listener, .pointerdown, event, c.movement)
      }
      return !c.nativeLink
    case .leftMouseDragged, .leftMouseUp:
      guard let c = held, !c.ending, activeWindow() != nil else { return false }
      if c.nativeLink {
        if event.type == .leftMouseUp { end(host, release: event) }
        return false
      }
      if event.type == .leftMouseUp {
        if end(host, release: event), !c.dragged, activeWindow() != nil, live(c, host) != nil {
          if c.button == nil {
            releaseMacDoubleClick(host, event, from: c.delivered)
          } else if let button = c.button, let box = live(button, host),
            box.acceptsPointerPress(at: event.locationInWindow)
          {
            _ = host.performAccessiblePress(button.target.node, mouse: event)
          }
        }
      } else {
        c.record(event)
        if track(c, 1) { c.panning = false }
        if !c.dragged, let button = c.button, let control = live(button, host) as? SceneControlView
        {
          let inside = control.acceptsPointerPress(at: event.locationInWindow)
          if control.pressed != inside { control.setPressed(inside) }
        }
        if held === c, c.panning || c.owner?.pointerTarget.motion == true { schedule(host, c) }
      }
    default: return false
    }
    return true
  }
}
