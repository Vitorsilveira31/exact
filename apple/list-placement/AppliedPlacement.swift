/// One list generation owns its input epoch and the total it has already
/// applied in each displacement run (LLP 1172.002.001 D2, D3).
@MainActor class AppliedPlacement {
  let generation: UInt32
  private(set) var epoch: UInt32 = 0
  private(set) var sequence: UInt32 = 0
  private var run: UInt32 = 0
  private var total = 0.0
  var gesture = false

  init(_ generation: UInt32) { self.generation = generation }

  /// A placement or a gesture can be queued behind a newer edit. Freeze its
  /// identity and cumulative total now. Sample the clip at delivery.
  struct Answer {
    let generation, epoch, sequence, run: UInt32
    let applied: Double
    let cancelled: Bool
  }

  var gestureAnswer: Answer {
    Answer(generation: generation, epoch: epoch, sequence: 0, run: 0, applied: 0, cancelled: false)
  }

  /// Whether the request goes to the end. A gesture begun since keeps the
  /// rows on screen if the request says how far they moved.
  func placesEnd(_ row: ListPlacementRow) -> Bool {
    row.kind == 0 && (row.run == 0 || row.input_epoch >= epoch)
  }

  func asksRows(_ row: ListPlacementRow) -> Bool {
    !placesEnd(row) && (row.kind != 2 || gesture)
  }

  func remainder(_ row: ListPlacementRow) -> Double {
    Double(row.total) - (run == row.run ? total : 0)
  }

  func beginGesture(live: Bool = true) {
    epoch &+= 1
    gesture = live
  }

  /// Wait for core to process the final position before applying a live
  /// displacement. The edit can predate delivery by several scroll samples.
  func take(
    _ row: ListPlacementRow?, live: @autoclosure () -> Bool, leavingEnd: Bool = false,
    superseded: Bool = false
  ) -> (shift: Double, end: Bool, answer: Answer)? {
    guard let row, row.sequence > sequence else { return nil }
    let toEnd = placesEnd(row)
    let stale = toEnd && row.input_epoch < epoch
    if !stale && live() { return nil }
    let cancelled = superseded || stale || (toEnd && leavingEnd)
    sequence = row.sequence
    var shift = 0.0
    if !cancelled && row.run != 0 {
      if !toEnd { shift = remainder(row) }
      (run, total) = (row.run, Double(row.total))
    }
    let answer = Answer(
      generation: generation, epoch: epoch, sequence: sequence, run: run,
      applied: total, cancelled: cancelled)
    return (shift, !cancelled && toEnd, answer)
  }
}

/// The rows on screen before a revision. A publication can cross several steps of
/// the reader's movement, so the rows shown at delivery decide how far to move.
struct ShownRows {
  private var rows: [(id: UInt32, generation: UInt32, top: Float)] = []

  mutating func clear() { rows.removeAll(keepingCapacity: true) }

  private var depth = 0

  /// Grouped lists add three levels above the row wrappers (slot, section, card).
  /// Only visible wrappers with children vote. Spacers are empty and nested content moves with its row.
  mutating func capture(
    _ snapshot: Snapshot, _ list: UInt32, from start: Float, to end: Float, origin: Float = 0,
    inside: Bool = false
  ) {
    clear()
    depth = inside ? 3 : 0
    func visit(_ parent: UInt32, _ y: Float, _ levels: Int) {
      for child in snapshot.children(parent) {
        guard let node = snapshot.node(child), node.height > 0, y + node.y < end,
          y + node.y + node.height > start, !snapshot.children(child).isEmpty
        else { continue }
        if levels > 0 {
          visit(child, y + node.y, levels - 1)
        } else {
          rows.append((child, node.generation, y + node.y - origin))
        }
      }
    }
    visit(list, 0, depth)
  }

  /// How far the majority of the surviving rows moved, or the first without one.
  func movement(_ snapshot: Snapshot, origin: Float = 0) -> Double? {
    guard !rows.isEmpty else { return nil }
    var votes = [Float: Int]()
    var first: Float?
    var count = 0
    vote: for old in rows {
      guard let node = snapshot.node(old.id), node.generation == old.generation else { continue }
      var (top, id) = (node.y, old.id)
      for _ in 0..<depth {
        guard let parent = UInt32(exactly: snapshot.parent(id)), let box = snapshot.node(parent)
        else { continue vote }
        top += box.y
        id = parent
      }
      let shift = ((top - origin - old.top) * 64).rounded() / 64
      first = first ?? shift
      votes[shift, default: 0] += 1
      count += 1
    }
    return Double(votes.first { $0.value > count / 2 }?.key ?? first ?? 0)
  }
}

/// Whether the row of `list` that holds a picture starts above the offset `top`.
func rowStartsAbove(_ snapshot: Snapshot, _ picture: UInt32, in list: UInt32, top: Float) -> Bool {
  var id = picture
  while let node = snapshot.node(id), let parent = UInt32(exactly: snapshot.parent(id)) {
    if parent == list { return node.y < top }
    id = parent
  }
  return false
}
