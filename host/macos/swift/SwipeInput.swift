/// Tracks swipes, pans and long presses from the primary mouse button.
///
/// A box is known here only while it is away from its authored place. Placement adds the distance,
/// so its hit area, shadow and accessibility frame go with it.
@MainActor final class MacSwipeInput: GestureSessionHost {
  private struct Card {
    let generation: UInt32
    var spec: String
    var authored: CGPoint
    /// The authored place that the runtime knows. It takes no new one during a contact.
    var observed: CGPoint
    var distance: CGPoint = .zero
    /// Whether the press under the drag lasts until the knee.
    var keepsPress: Bool
    var pressOnly = false
  }
  private var cards: [UInt32: Card] = [:]
  /// The swipes under the contact, from the inside out.
  private var chain: [UInt32] = []
  /// Whether the drag has reached the knee of a swipe with `cancel-press=knee`, or committed.
  private var took = false
  let holds = MacHoldClock()

  func distance(_ id: UInt32, _ scene: Snapshot) -> CGPoint {
    guard let card = cards[id], scene.node(id)?.generation == card.generation else { return .zero }
    return card.distance
  }

  override fileprivate func contact(
    _ host: SessionView, _ hit: NSView?, _ event: NSEvent
  ) -> Contact? {
    let known = super.contact(host, hit, event)
    guard event.type == .leftMouseDown else { return known }
    chain = []
    guard let scene = host.snapshot, let box = hit as? SceneBoxView else { return known }
    // The innermost box that takes a drag gets it.
    let path = Array(sequence(first: box, next: \.enclosingBox))
    let card = path.first {
      guard !$0.isDisabled, !$0.pointerEventsNone, !scene.inert($0.nodeId) else { return false }
      return $0.pointerTarget.swipes || startsPan($0, event) || grip($0.nodeId)
    }
    guard let card, card.pointerTarget.swipes, !grip(card.nodeId),
      macMovesWindow(hit, unless: card) != true
    else { return known }
    // A press can belong to a button in the card, to the card or to a button around it.
    let button = path.first(where: \.isPressable)
    let owner = known?.owner ?? (button?.isDisabled == false ? button : nil) ?? card
    // A link that can be dragged out of the window keeps its own drag.
    guard (button ?? owner).gestureRecognizers.isEmpty, let node = scene.node(owner.nodeId) else {
      return known
    }
    let contact = known ?? Contact(owner, node, event)
    // A hold observes the click without claiming a drag from the button or an enclosing pan.
    for box in path where !box.isDisabled && !box.pointerEventsNone && !scene.inert(box.nodeId) {
      if box.pointerTarget.swipes {
        chain.append(box.nodeId)
        begin(box.nodeId, scene)
        if cards[box.nodeId]?.pressOnly == false { contact.canDrag = true }
      }
      if box === owner && contact.touch & 4 != 0 { break }
    }
    return contact
  }

  private func begin(_ id: UInt32, _ scene: Snapshot) {
    guard let node = scene.node(id),
      let row: ExactSceneGesture = scene.row(id, .gesture)
    else { return }
    var spec = scene.sideText(id, .gesture)
    if let card = cards[id], card.generation == node.generation {
      guard spec != card.spec else { return }
      // Replace the recognizer, keeping the return and its authored origin.
      exact_gesture_unregister_node(raw, UInt64(id))
      cards[id]?.spec = spec
      cards[id]?.keepsPress = spec.contains("cancel-press")
    } else {
      if cards[id] != nil { exact_gesture_detach_node(raw, UInt64(id)) }
      let place = CGPoint(x: CGFloat(row.tx), y: CGFloat(row.ty))
      cards[id] = Card(
        generation: node.generation, spec: spec, authored: place, observed: place,
        keepsPress: spec.contains("cancel-press"))
      exact_gesture_observe_style(raw, UInt64(id), 0, place.x, place.y, 0)
    }
    holds.prepare(&spec)
    let registration = spec.withUTF8 {
      exact_gesture_register_dsl(raw, UInt64(id), $0.baseAddress, $0.count)
    }
    cards[id]?.pressOnly = registration.pressOnly
  }

  /// A switch to `none` can finish a return even when the target stays put.
  @discardableResult
  private func timing(_ id: UInt32, _ scene: Snapshot) -> Bool {
    guard var row: ExactSceneTransform = scene.row(id, .transform),
      row.transitions & (1 | 4 | 128) != 0
    else { return false }
    precondition(exact_gesture_set_transitions(raw, UInt64(id), &row))
    return row.translate_timing.curve == .max
  }

  private func step(_ phase: UInt32, _ point: CGPoint, _ now: Double) -> Bool {
    let nodes = phase == 0 ? chain.map(UInt64.init) : []
    let state = exact_gesture_step_pointer(
      raw, 1, phase, point.x, point.y, now, .infinity, .infinity, nodes, nodes.count)
    // BRIDGE_TAKES_PRESS in apple/src/gestures.rs.
    if state & 8 != 0 { took = true }
    drainHaptics(swipe: true)
    return state & 7 == 1 || state & 7 == 2
  }

  override fileprivate func track(_ c: Contact, _ phase: UInt32) -> Bool {
    let drag = chain.first { cards[$0]?.pressOnly == false }
    guard let id = drag ?? chain.first, let host = sessionView, let scene = host.snapshot,
      let parent = host.views[id]?.superview
    else { return super.track(c, phase) }
    if phase == 0 {
      took = false
      for id in chain {
        timing(id, scene)
        exact_gesture_measure(raw, UInt64(id), Double(host.views[id]?.bounds.width ?? 0))
      }
    }
    let now = holds.time(c.last.timestamp)
    let point = parent.convert(c.last.locationInWindow, from: nil)
    if step(phase, point, now) { c.dragged = true }
    let keeps = cards[id]?.keepsPress == true && !c.panning
    if took || c.dragged && !keeps || phase == 2 {
      (c.button?.owner as? SceneControlView)?.setPressed(false)
    }
    guard phase == 2 else {
      if macosHasHolds { commit(host, c) }
      // A layout pan can win before the pointer leaves the hold's slop.
      let takesDrag = took || (drag != nil && c.target.node != id)
      if macosHasHolds && c.panning && !takesDrag && exact_gesture_next_deadline(raw) >= 0 {
        cancelGestures(c)
        return false
      }
      if macosHasHolds { holds.update(self) }
      settle()
      return takesDrag
    }
    holds.cancel()
    held = nil
    chain = []
    commit(host, c)
    // The release presses a button that was not dragged.
    if keeps, !took, c.button != nil { c.dragged = false }
    settle()
    return true
  }

  fileprivate func commit(_ host: SessionView, _ c: Contact) {
    for (node, kind, value) in gestureCommits() {
      guard let event = SceneNativeEvent(rawValue: kind),
        event == .swipeleft || event == .swiperight || event == .panrelease
          || (macosHasHolds && event == .longpress),
        let id = UInt32(exactly: node), let card = cards[id]
      else { continue }
      took = true
      if macosHasHolds && event == .longpress {
        c.dragged = true
        (c.button?.owner as? SceneControlView)?.setPressed(false)
      }
      send(host, (id, card.generation), event, value)
    }
  }

  override func cancel() {
    let contact = held
    super.cancel()
    cancelGestures(contact)
  }

  private func cancelGestures(_ contact: Contact?) {
    holds.cancel()
    if !chain.isEmpty {
      chain = []
      // The next press can be older than this moment, and the runtime refuses to go back.
      if let contact { _ = step(3, .zero, holds.time(contact.last.timestamp)) }
    }
    settle()
  }

  override func revalidate(_ host: SessionView) {
    // The distance is relative to this revision’s translation only after the cards settle.
    defer { refreshMacSwipes(host) }
    super.revalidate(host)
    guard !cards.isEmpty, let scene = host.snapshot else { return }
    var moved = false
    for (id, card) in cards {
      guard let row: ExactSceneGesture = scene.row(id, .gesture),
        scene.node(id)?.generation == card.generation
      else {
        forget(id)
        if macosHasHolds { holds.update(self) }
        place(id, host, scene)
        continue
      }
      if changesSwipeCues {
        let next = scene.sideText(id, .gesture)
        // Cues can change during a hold. Other changes take effect at the next press.
        if next != card.spec, retune(UInt64(id), from: card.spec, to: next) {
          cards[id]?.spec = next
        }
      }
      if timing(id, scene) { moved = true }
      let place = CGPoint(x: CGFloat(row.tx), y: CGFloat(row.ty))
      guard place != card.authored else { continue }
      // The spring takes the box from where it is to its new place.
      cards[id]?.authored = place
      host.views[id]?.layer?.removeAnimation(forKey: "exact.transform.translation.x")
      host.views[id]?.layer?.removeAnimation(forKey: "exact.transform.translation.y")
      moved = true
    }
    if moved { settle() }
  }

  override fileprivate func animate() -> Bool {
    let more = super.animate()
    return present() || more
  }

  private func settle() {
    if present(), let host = sessionView { schedule(host) }
  }

  /// Place each box and return whether one still moves by itself.
  private func present() -> Bool {
    guard !cards.isEmpty, let host = sessionView, !host.retired, let scene = host.snapshot else {
      return false
    }
    let now = CACurrentMediaTime()
    var settling = false
    for (id, card) in cards {
      if card.observed != card.authored && !chain.contains(id) {
        cards[id]?.observed = card.authored
        exact_gesture_observe_style(raw, UInt64(id), 0, card.authored.x, card.authored.y, now)
      }
      var pose = [Double](repeating: 0, count: 6)
      let active = exact_gesture_sample_transform(raw, UInt64(id), now, &pose)
      let distance = CGPoint(
        x: CGFloat(pose[0]) - card.authored.x, y: CGFloat(pose[1]) - card.authored.y)
      if distance != card.distance {
        cards[id]?.distance = distance
        place(id, host, scene)
        followMacSwipe(host, id, CGFloat(pose[0]))
      }
      if chain.contains(id) { continue }
      if active { settling = true } else if distance == .zero { forget(id) }
    }
    return settling
  }

  private func place(_ id: UInt32, _ host: SessionView, _ scene: Snapshot) {
    guard scene.node(id) != nil else { return }
    host.place(id, in: scene)
    if let box = host.views[id] as? SceneBoxView { applyAppBoxShadow(box, id, scene, host) }
  }

  private func forget(_ id: UInt32) {
    cards[id] = nil
    chain.removeAll { $0 == id }
    exact_gesture_detach_node(raw, UInt64(id))
  }
}

extension SessionView {
  func swiped(_ frame: CGRect, _ id: UInt32, _ snapshot: Snapshot) -> CGRect {
    let delta = pointerInput.distance(id, snapshot)
    return frame.offsetBy(dx: delta.x, dy: delta.y)
  }
}
