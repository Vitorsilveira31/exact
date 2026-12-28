import AppKit

// One Tab stop and arrow keys in a `role="toolbar"` and a `role="grid"`, by the rules of the web
// (LLP 1172.011 E6). Linked only with such a role.

/// A control in a group. The scene can give the number of a removed element to a new one.
private struct MacGroupStop: Hashable {
  let id: UInt32
  let generation: UInt32
}

@MainActor struct MacKeyGroups {
  static let enabled = true

  private struct Cell {
    /// The sides of a grid's cell in the window when the group was read.
    var sides: ClosedRange<CGFloat> = 0...0
    var stops: [MacGroupStop] = []
  }
  private struct Group {
    let id: UInt32, grid: Bool
    /// The cells of each row. A toolbar is one row, and each of its controls is a cell.
    var rows: [[Cell]] = []
    var stop: MacGroupStop?
    /// Whether a member has a `tabindex` that makes it a stop without Keyboard Navigation.
    var asked = false
    var stops: [MacGroupStop] { rows.flatMap { $0.flatMap(\.stops) } }

    /// The controls of the rows on one side of a cell, nearest first, in its column.
    private func column(_ rows: some Sequence<[Cell]>, _ cell: Cell, _ at: Int) -> [MacGroupStop] {
      let middle = (cell.sides.lowerBound + cell.sides.upperBound) / 2
      return rows.compactMap { row in
        let found = row.first { $0.sides.contains(middle) }?.stops
        return found.flatMap { $0.indices.contains(at) ? $0[at] : $0.first }
      }
    }

    typealias Around = (
      before: [MacGroupStop], after: [MacGroupStop], up: [MacGroupStop], down: [MacGroupStop]
    )

    /// The controls on the four sides of one, nearest first.
    func around(_ stop: MacGroupStop) -> Around? {
      for (index, row) in rows.enumerated() {
        guard let cell = row.first(where: { $0.stops.contains(stop) }) else { continue }
        let line = row.flatMap(\.stops)
        let (at, own) = (line.firstIndex(of: stop)!, cell.stops.firstIndex(of: stop)!)
        return (
          line[..<at].reversed(), Array(line[(at + 1)...]),
          grid ? column(rows[..<index].reversed(), cell, own) : [],
          grid ? column(rows[(index + 1)...], cell, own) : []
        )
      }
      return nil
    }

    /// The controls that can take the place of one that is gone, nearest first.
    func near(_ stop: MacGroupStop) -> [MacGroupStop] {
      guard let at = around(stop) else { return [] }
      return at.after + at.before + at.down + at.up + stops
    }
  }

  private var groups: [UInt32: Group] = [:]
  private var owners: [MacGroupStop: UInt32] = [:]

  private static func role(_ scene: Snapshot, _ id: UInt32) -> SceneRole? {
    scene.hasTable(.dialog) && (scene.row(id, .dialog) as ExactSceneDialog?) != nil
      ? .dialog : scene.role(id)
  }

  /// Whether an element is in a toolbar or a grid, before the groups are read.
  private static func grouped(_ scene: Snapshot, _ id: UInt32) -> Bool {
    var at: UInt32? = id
    while let next = at {
      switch role(scene, next) {
      case .toolbar, .grid: return true
      case .tablist, .radiogroup, .menu, .dialog: return false
      default: at = UInt32(exactly: scene.parent(next))
      }
    }
    return false
  }

  private static func stop(_ scene: Snapshot, _ id: UInt32) -> MacGroupStop? {
    scene.node(id).map { MacGroupStop(id: id, generation: $0.generation) }
  }

  /// The control that shows as selected, where Tab enters a grid.
  private static func selected(_ group: Group, _ scene: Snapshot) -> MacGroupStop? {
    guard group.grid else { return nil }
    return group.stops.first { stop in
      var at: UInt32? = stop.id
      while let id = at, id != group.id {
        let authored: ExactSceneAuthored? = scene.row(id, .authored)
        if let state = authored?.state, state & macGroupSelected != 0 { return true }
        at = UInt32(exactly: scene.parent(id))
      }
      return false
    }
  }

  /// Whether Tab would now stop at another control than in the last reading.
  func moved(_ host: SessionView, _ scene: Snapshot) -> Bool {
    guard !groups.isEmpty else { return false }
    let focus = host.activeFocusedMacNodeId().flatMap { Self.stop(scene, $0) }
    let owner = focus.flatMap { owners[$0] }
    if let focus, let owner, groups[owner]?.stop != focus { return true }
    return groups.values.contains { group in
      guard group.id != owner, let selected = Self.selected(group, scene) else { return false }
      return selected != group.stop
    }
  }

  /// The rank of a member in the Tab order, in place of its own `tabindex`.
  func rank(_ id: UInt32, _ scene: Snapshot) -> Int64? {
    guard let stop = Self.stop(scene, id), let owner = owners[stop] else { return nil }
    return groups[owner]?.stop == stop ? 0 : -1
  }

  /// Whether the group of a member is a Tab stop without Keyboard Navigation.
  func asked(_ id: UInt32, _ scene: Snapshot) -> Bool? {
    Self.stop(scene, id).flatMap { owners[$0] }.flatMap { groups[$0]?.asked }
  }

  /// Reads the groups of the scene and picks the Tab stop of each.
  mutating func read(_ host: SessionView, _ scene: Snapshot, _ shown: (UInt32) -> NSView?) {
    let last = groups
    (groups, owners) = ([:], [:])
    typealias Place = (group: UInt32?, row: UInt32?, cell: UInt32?)
    var places: [UInt32: Place] = [:]
    func place(_ id: UInt32) -> Place {
      if let known = places[id] { return known }
      var at: Place = UInt32(exactly: scene.parent(id)).map(place) ?? (nil, nil, nil)
      switch Self.role(scene, id) {
      case .toolbar, .grid: at = (id, nil, nil)
      case .tablist, .radiogroup, .menu, .dialog: at = (nil, nil, nil)
      case .row where at.group != nil: at = (at.group, id, nil)
      case .gridcell, .columnheader, .rowheader: if at.row != nil && at.cell == nil { at.cell = id }
      default: break
      }
      places[id] = at
      return at
    }
    // An action that hears the keys supplies them for the group.
    var supplied = Set<UInt32>()
    for id in host.keyListeners.order where scene.node(id)?.kind != SceneKind.field.rawValue {
      if let owner = place(id).group { supplied.insert(owner) }
    }
    var found: [UInt32: (group: Group, rows: [UInt32: Int], cells: [UInt32: Int])] = [:]
    for id in scene.order {
      let at = place(id)
      guard let owner = at.group, id != owner, !supplied.contains(owner),
        let node = scene.node(id), takes(node), !isAppToolbarChromeNode(scene, id),
        shown(id) != nil
      else { continue }
      let grid = scene.role(owner) == .grid
      if grid && at.cell == nil { continue }
      // A hidden member stays out of the Tab loop as well as the arrow order.
      let stop = MacGroupStop(id: id, generation: node.generation)
      owners[stop] = owner
      if scene.isAccessibilityHidden(id) { continue }
      var entry = found[owner] ?? (Group(id: owner, grid: grid), [:], [:])
      let (row, cell) = (grid ? at.row! : owner, grid ? at.cell! : id)
      let line = entry.rows[row] ?? entry.group.rows.count
      if line == entry.group.rows.count { entry.group.rows.append([]) }
      let index = entry.cells[cell] ?? entry.group.rows[line].count
      if index == entry.group.rows[line].count {
        var made = Cell()
        if grid {
          let frame: CGRect
          if let box = host.views[cell] {
            frame = box.convert(box.bounds, to: nil)
          } else {
            let (parent, rect, origin, grid) = host.placement(cell, in: scene)
            frame = parent.convert(grid.snapRect(rect, origin: origin, in: parent), to: nil)
          }
          made.sides = frame.minX...max(frame.minX, frame.maxX)
        }
        entry.group.rows[line].append(made)
      }
      (entry.rows[row], entry.cells[cell]) = (line, index)
      entry.group.rows[line][index].stops.append(stop)
      if let rank = macTabRank(scene, id), rank >= 0 { entry.group.asked = true }
      found[owner] = entry
    }
    let focus = host.activeFocusedMacNodeId().flatMap { Self.stop(scene, $0) }
    for (id, entry) in found {
      var group = entry.group
      let live = Set(group.stops)
      let old = last[id]
      let near = old.flatMap { old in old.stop.map { [$0] + old.near($0) } } ?? []
      group.stop =
        focus.flatMap { live.contains($0) ? $0 : nil } ?? Self.selected(group, scene)
        ?? near.first(where: live.contains) ?? group.stops.first
      groups[id] = group
    }
  }

  private func takes(_ node: ExactSceneNode) -> Bool {
    if node.kind == SceneKind.checkbox.rawValue || node.kind == SceneKind.switch.rawValue {
      return true
    }
    return node.flags & SceneFlag.pressable != 0 && !isFormControlSceneKind(node.kind)
  }

  private static func focus(
    _ stop: MacGroupStop, _ host: SessionView, reveal: Bool = true
  ) -> Bool {
    guard let scene = host.snapshot, scene.node(stop.id)?.generation == stop.generation,
      let owner = macInputWindow(host),
      let view = host.keyView(stop.id, in: scene, owner: owner), owner.makeFirstResponder(view)
    else { return false }
    if reveal { revealMacKeyView(host) }
    return true
  }

  /// Moves the focus within its group. False leaves the key to the focused control.
  static func move(
    _ event: NSEvent, _ session: @autoclosure () -> SessionView?, in window: NSWindow?
  ) -> Bool {
    let keys: [NSEvent.SpecialKey] = [.upArrow, .downArrow, .leftArrow, .rightArrow, .home, .end]
    guard event.type == .keyDown, let key = event.specialKey, keys.contains(key),
      let host = session(), macInputWindow(host) === window,
      let scene = host.snapshot, let id = host.activeFocusedMacNodeId(), grouped(scene, id)
    else { return false }
    let ends = key == .home || key == .end
    let modifiers = event.modifierFlags.intersection([.shift, .control, .option, .command])
    host.rebuildKeyViewLoopIfNeeded()
    guard let stop = stop(scene, id), let owner = host.keyGroups.owners[stop],
      let group = host.keyGroups.groups[owner], let at = group.around(stop),
      modifiers.isEmpty || modifiers == .control && ends && group.grid
    else { return false }
    let across = key == .leftArrow || key == .rightArrow
    if !group.grid && !ends && across == macVerticalToolbar(scene, owner) { return false }
    let leftward = scene.node(owner).map { $0.flags & SceneFlag.layoutRtl != 0 } ?? false
    let line = modifiers.isEmpty ? at.before.reversed() + [stop] + at.after : group.stops
    let targets: [MacGroupStop]
    switch key {
    case .home: targets = line
    case .end: targets = line.reversed()
    case .upArrow where group.grid: targets = at.up
    case .downArrow where group.grid: targets = at.down
    default:
      let forward = across ? (key == .rightArrow) != leftward : key == .downArrow
      let (ahead, behind) = forward ? (at.after, at.before) : (at.before, at.after)
      targets = group.grid ? ahead : ahead + behind.reversed()
    }
    _ = targets.first { $0 == stop || focus($0, host) }
    // An action around the group hears the key after the focus has moved.
    _ = host.dispatchMacKeyEvent(event, toWorld: false)
    return true
  }

  /// The focused control before a revision that can take it away.
  struct Held {
    fileprivate let stop: MacGroupStop, near: [MacGroupStop]
    weak var view: NSView?
    /// A virtualized grid also removes the rows that scroll away. Their focus must not scroll back.
    let shown: Bool
  }

  static func hold(_ host: SessionView) -> Held? {
    guard let scene = host.snapshot, let id = host.activeFocusedMacNodeId(), grouped(scene, id)
    else { return nil }
    host.rebuildKeyViewLoopIfNeeded()
    guard let stop = stop(scene, id), let owner = host.keyGroups.owners[stop],
      let group = host.keyGroups.groups[owner]
    else { return nil }
    let view = macInputWindow(host)?.firstResponder as? NSView
    // The visible part of a view that does not clip can lie outside its bounds.
    let shown = view.map { $0.visibleRect.intersects($0.bounds) } ?? false
    return Held(stop: stop, near: group.near(stop), view: view, shown: shown)
  }

  /// Gives the focus to the nearest control that is left, unless something else took it.
  static func recover(_ held: Held?, _ host: SessionView) {
    guard let held, let scene = host.snapshot, let owner = macInputWindow(host) else { return }
    let same = scene.node(held.stop.id)?.generation == held.stop.generation
    if same, host.keyView(held.stop.id, in: scene, owner: owner) != nil { return }
    let responder = owner.firstResponder
    guard
      responder === owner || responder === host || responder === owner.contentView
        || responder === held.view
    else { return }
    _ = held.near.first { $0 != held.stop && focus($0, host, reveal: held.shown) }
  }
}
