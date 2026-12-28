import AppKit

// Vertical track endpoints use top and bottom. Horizontal endpoints use left and right.
struct MacScrollPolicy: Equatable {
  var manual, automaticIndicators: Bool
  var content, track: NSEdgeInsets

  // AppKit adds the content inset to each endpoint.
  func offsets(safe: NSEdgeInsets, inset: NSEdgeInsets) -> NSEdgeInsets {
    let base = automaticIndicators ? safe : NSEdgeInsets()
    return NSEdgeInsets(
      top: base.top + track.top - inset.top, left: base.left + track.left - inset.left,
      bottom: base.bottom + track.bottom - inset.bottom,
      right: base.right + track.right - inset.right)
  }

  static func == (a: Self, b: Self) -> Bool {
    a.manual == b.manual && a.automaticIndicators == b.automaticIndicators
      && NSEdgeInsetsEqual(a.content, b.content) && NSEdgeInsetsEqual(a.track, b.track)
  }
}

@MainActor protocol MacPull: AnyObject {
  func begin() -> Bool
  func update(_ event: NSEvent)
  func cancel()
  func remove()
}

struct MacWheelState {
  var unsentBegan: NSEvent?
  var dragging = false, held = false
  weak var parent: SceneScrollView?
  // A retired parent must not hand its remaining events to a different list.
  var parentIncarnation: UInt64?
}

extension SceneScrollView {
  func canConsumeWheel(dx: CGFloat, dy: CGFloat, coarse: Bool = false) -> Bool {
    let (m, vertical) = (contentView.scrollMetrics(), abs(dy) >= abs(dx))
    let position = coarse ? lineWheel?.target ?? m.position : m.position
    let (delta, origin, limit) =
      vertical ? (dy, position.y, m.range.height) : (dx, position.x, m.range.width)
    let tolerance = contentView.scrollPixel / 2
    return limit > tolerance && (delta > 0 ? origin : limit - origin) > tolerance
  }

  func wheelRoute(dx: CGFloat, dy: CGFloat, coarse: Bool = false) -> MacWheelState {
    if overscrollY != 0 && abs(dy) >= abs(dx) {
      // With no travel, even a local AppKit gesture could move the document elastically.
      return MacWheelState(held: contentView.scrollRange.height <= contentView.scrollPixel / 2)
    }
    let parent = canConsumeWheel(dx: dx, dy: dy, coarse: coarse) ? nil : macScrollOwner(self)
    return MacWheelState(parent: parent, parentIncarnation: parent?.incarnation)
  }
}

/// Sequence zero signals a gesture epoch. Sample the clip when sending the answer.
struct MacPlacementAnswer {
  weak var view: SceneScrollView?
  let node: UInt32
  let reply: AppliedPlacement.Answer
  /// The movement of the current epoch ended.
  let rests: Bool
  /// The reader's last step before this placement, unless a report carried it.
  var step: (offset: Double, maximum: Double)?
}

struct MacScrollReport {
  weak var view: SceneScrollView?
  let session: UInt64
  let publicationGeneration: UInt32
  let target: ExactSceneTarget
  let offset: Double, maximum: Double
  let across: Bool, interactive: Bool
  /// The reader moved the list since the last report.
  let moved: Bool
  var completed: Bool
}

final class MacScrollReports {
  var textImages: MacRowImages?
  var deferredDocuments: [ObjectIdentifier: FlippedDocumentView] = [:]

  var pending: [UInt32: MacScrollReport] = [:]
  var answers: [MacPlacementAnswer] = []
  var observer: CFRunLoopObserver?
  var needsFlushAfterDrain = false, flushingAfterDrain = false
  var quiet: [UInt32: (revision: UInt64, bounds: CGSize, lo: Double, hi: Double)] = [:]
  enum Settlement { case quiet, interactive }
  var due: [UInt32: Settlement] = [:]
  var quietHitCount = 0, postedCount = 0

  // Recheck the new geometry on every revision, even if only a label changed.
  @MainActor func revisitOrder(_ parents: inout [ObjectIdentifier: NSView]) {
    for (key, doc) in deferredDocuments {
      doc.pendingOrder = nil
      parents[key] = doc
    }
    deferredDocuments.removeAll(keepingCapacity: true)
  }

  func cancel() {
    textImages = nil
    if let obs = observer { CFRunLoopObserverInvalidate(obs) }
    observer = nil
    needsFlushAfterDrain = false
    pending.removeAll()
  }

  @MainActor func trimForIdle() {
    textImages = nil
    compactMacDict(&deferredDocuments, floor: 16)
    compactMacDict(&pending, floor: 16)
    compactMacDict(&quiet, floor: 16)
    compactMacDict(&due, floor: 16)
    compactMacArray(&answers, floor: 16)
  }
}

@MainActor func trimMacScrollReports(_ host: SessionView) -> Bool {
  let reports = (host.scrollReportsStorage as? MacScrollState)?.reports
  // A held knob can have no pending report until the next clip movement.
  guard reports?.pending.isEmpty != false, reports?.due.isEmpty != false,
    reports?.textImages?.active != true,
    !host.views.values.contains(where: { ($0 as? SceneScrollView)?.isLiveScrolling == true })
  else { return false }
  reports?.trimForIdle()
  return true
}

@discardableResult
func flushAppScrollReports(_ host: SessionView, beforeDrop: Bool = false) -> Bool {
  guard let reports = (host.scrollReportsStorage as? MacScrollState)?.reports else { return true }
  guard !reports.flushingAfterDrain else { return false }
  let needsFlush = beforeDrop ? !reports.pending.isEmpty : reports.needsFlushAfterDrain
  guard needsFlush || !reports.answers.isEmpty else { return true }
  reports.flushingAfterDrain = true
  defer { reports.flushingAfterDrain = false }
  host.flushMacScrollReports()
  return reports.pending.isEmpty && reports.answers.isEmpty
}

extension SessionView {
  var scrollReports: MacScrollReports { scrollState.reports }
  var scrollState: MacScrollState {
    if let existing = scrollReportsStorage as? MacScrollState { return existing }
    let created = MacScrollState()
    scrollReportsStorage = created
    return created
  }

  func clearMacScrollReports(for id: UInt32) {
    guard let reports = (scrollReportsStorage as? MacScrollState)?.reports else { return }
    reports.pending.removeValue(forKey: id)
    reports.answers.removeAll { $0.node == id }
    reports.quiet.removeValue(forKey: id)
    reports.due.removeValue(forKey: id)
  }

  func armMacScrollFlush() {
    guard scrollReports.observer == nil else { return }
    // A busy loop may skip sleep. Give the worker the latest clip before the next input.
    let activities: CFRunLoopActivity =
      macCoreOffMain ? [.beforeSources, .beforeWaiting] : .beforeWaiting
    let obs = CFRunLoopObserverCreateWithHandler(nil, activities.rawValue, false, 1_000_000) {
      [weak self] _, _ in
      self?.flushMacScrollReports()
    }
    scrollReports.observer = obs
    CFRunLoopAddObserver(CFRunLoopGetMain(), obs, .commonModes)
  }

  func flushMacScrollSettled(_ scroll: SceneScrollView) {
    if scrollReports.due[scroll.nodeId] != nil || scroll.movedGeneration != nil {
      enqueueMacScroll(scroll, allowQuiet: false, interactive: false)
      flushMacScrollReports(finishedOnly: true)
    }
    // The pointer can stay still as the row beneath it changes.
    refreshPointerTarget()
  }

  /// Whether the reader moved the list since its last report.
  func owesMovement(_ scroll: SceneScrollView) -> Bool {
    let held = scrollReports.pending[scroll.nodeId]
    return scroll.movementNoticed
      || (scroll.isLiveScrolling && scrollReports.due[scroll.nodeId] == .quiet)
      || (held?.moved == true && held?.target.generation == scroll.nodeGeneration)
  }

  /// Send placement answers in order with the offset a report of each list carries,
  /// so core recognises its echo (LLP 1172.002.001 D2). A full worker queue keeps the rest.
  func flushMacListPlacements() -> Bool {
    guard let session, let snapshot, !scrollReports.answers.isEmpty else { return false }
    let h = snapshot.header
    var sent = false
    var consumed = 0
    for pending in scrollReports.answers {
      let answer = pending.reply
      // Core reads the last step before the end of its movement.
      if pending.rests, scrollReports.pending[pending.node]?.moved == true { break }
      if let view = pending.view, views[pending.node] === view, view.nodeId == pending.node,
        snapshot.node(pending.node)?.generation == answer.generation
      {
        var target = ExactSceneTarget(
          revision: h.revision, node: pending.node, generation: answer.generation)
        var placed = true
        if let step = pending.step {
          setAppScrollInteractive(session, true)
          placed = postAppScrolled(
            session, h.session, h.generation, &target, step.offset, step.maximum, false)
          setAppScrollInteractive(session, false)
          if placed { scrollReports.answers[consumed].step = nil }
        }
        placed =
          placed
          && appListPlaced(
            session, h.session, h.generation, &target, answer.sequence, answer.epoch, answer.run,
            answer.applied, view.mainAxis().offset, answer.cancelled)
        // A direct session records its refusal for the next take.
        guard placed || !macCoreOffMain else { break }
        sent = sent || placed
      }
      consumed += 1
    }
    scrollReports.answers.removeFirst(consumed)
    return sent
  }
}

extension SessionView {
  func enqueueMacScroll(_ scroll: SceneScrollView, allowQuiet: Bool, interactive: Bool) {
    let id = scroll.nodeId
    guard views[id] === scroll, let snapshot, var node = snapshot.node(id) else { return }
    if interactive { editorIdle.activity() }
    var header = snapshot.header
    let axis = scroll.mainAxis()
    guard axis.valid else { return }
    let offset = axis.offset
    let previous = scroll.lastClipOffset
    // Leave a moving row before reuse. A range change alone can leave it in place.
    if interactive || axis.position != previous {
      leaveHover { hovered in
        let path = Swift.sequence(first: hovered) { UInt32(exactly: snapshot.parent($0)) }
        return path.dropFirst().contains(id)
      }
    }
    // A larger clip can bring the end closer without any scroll motion.
    let delta = offset - min(axis.maximum, Double(axis.across ? previous.x : previous.y))
    scroll.lastClipOffset = axis.position
    // Clip scaling can leave subpixel roundoff at the constrained edge.
    func snapMoved() -> Bool {
      guard axis.position != previous, snapsAlong(snapshot, id, !axis.across) else { return false }
      let range = scroll.contentView.scrollRange
      let change =
        axis.across
        ? axis.position.y - min(range.height, previous.y)
        : axis.position.x - min(range.width, previous.x)
      return abs(change) > 1e-7
    }
    if !scroll.adjustingGeometry && scroll.movedGeneration == nil
      && (abs(delta) > 1e-7 || snapMoved())
    {
      scroll.movedGeneration = node.generation
      MacSwipe.pageMoved(scroll)
      // Relative commands can move the clip outside a live gesture.
      if axis.across {
        scroll.stripReader.cancel()
      } else {
        scroll.inspectorReader.moved(scroll.contentView)
      }
    }
    if interactive && abs(delta) > 1e-7 && MacScrollDrag.moved(scroll) {
      // A start action can replace the page before its first offset is posted.
      guard views[id] === scroll, let current = self.snapshot, let next = current.node(id),
        next.generation == node.generation
      else { return }
      node = next
      header = current.header
    }
    // Keep pending motion live across repeated changes of geometry during a drag.
    let reports = scrollReports
    let prior = interactive || reports.pending.isEmpty ? nil : reports.pending[id]
    let same =
      prior?.view === scroll && prior?.session == header.session
      && prior?.publicationGeneration == header.generation
      && prior?.target.generation == node.generation
    let live = interactive || (scroll.isLiveScrolling && same && prior?.interactive == true)
    // One report can cover a step of the reader and a change of layout.
    let moved = interactive || owesMovement(scroll)
    var completed = false
    if !interactive && !scroll.isLiveScrolling && !scroll.swipe.moving {
      let listEnd = scroll.listRowCount > 0 && axis.maximum > 0 && offset == axis.maximum
      if node.flags & SceneFlag.scrollCompletion != 0 || listEnd {
        completed =
          scroll.movedGeneration == node.generation
          || (same && prior?.target.revision == header.revision && prior?.completed == true)
      }
      scroll.movedGeneration = nil
    }
    if allowQuiet && !completed, let session {
      var q = reports.quiet[id]
      if q?.revision != header.revision || q?.bounds != scroll.bounds.size {
        var lo = 0.0
        var hi = 0.0
        let ok = queryAppScrollQuiet(session, id, &lo, &hi)
        q = (header.revision, scroll.bounds.size, ok ? lo : 1, ok ? hi : -1)
        reports.quiet[id] = q
      }
      if let q, offset >= q.lo && offset <= q.hi {
        // A jump widens the quiet interval. Anticipate its edge only inside the document.
        let last = scroll.lastReportedOffset
        let next = min(axis.maximum, max(0, offset + delta))
        // Refill before the projected step needs views beyond the mounted edge.
        let leavingEdge =
          (q.lo <= 0 && next > q.hi) || (q.hi >= axis.maximum && next < q.lo)
        let refill =
          macCoreOffMain && interactive && !axis.across
          && (leavingEdge || abs(next - last) >= 0.45 * scroll.contentView.bounds.height)
          && ((delta > 0 && offset >= last && q.hi < axis.maximum)
            || (delta < 0 && offset <= last && q.lo > 0))
        if !refill && (reports.pending.isEmpty || reports.pending[id] == nil) {
          reports.due[id] = .quiet
          reports.quietHitCount += 1
          return
        }
      }
    }
    reports.due[id] = live ? .interactive : nil
    reports.pending[id] = MacScrollReport(
      view: scroll, session: header.session, publicationGeneration: header.generation,
      target: ExactSceneTarget(revision: header.revision, node: id, generation: node.generation),
      offset: offset, maximum: axis.maximum, across: axis.across, interactive: live,
      moved: moved, completed: completed)
    armMacScrollFlush()
  }

  func flushMacScrollReports(finishedOnly: Bool = false) {
    var sent = flushMacListPlacements()
    defer { if sent { take() } }
    let reports = scrollReports
    // Live reports can coalesce. A refused answer holds the matching position.
    var pending = reports.pending
    if finishedOnly && pending.count > 1 && pending.values.contains(where: { $0.interactive }) {
      pending = pending.filter { !$0.value.interactive }
      for id in pending.keys { reports.pending[id] = nil }
    } else {
      reports.cancel()
    }
    var first: Set<UInt32> = []
    for answer in reports.answers where first.insert(answer.node).inserted && !answer.rests {
      if let held = pending.removeValue(forKey: answer.node) { reports.pending[answer.node] = held }
    }
    guard let session, !pending.isEmpty else { return }
    func send(_ id: UInt32, _ report: MacScrollReport) {
      guard let scroll = report.view, views[id] === scroll, let snapshot,
        snapshot.header.session == report.session,
        snapshot.header.generation == report.publicationGeneration,
        snapshot.node(id)?.generation == report.target.generation
      else { return }
      var (offset, maximum, across) = (report.offset, report.maximum, report.across)
      let revised = snapshot.header.revision != report.target.revision
      let rangeChanged = scroll.reportedRange.map { $0 != (across, maximum) } ?? false
      let owesPosition = rangeChanged || scroll.movementNoticed
      var target = ExactSceneTarget(
        revision: snapshot.header.revision, node: id, generation: report.target.generation)
      // Several resizes can share one revision without moving the clip.
      if revised || rangeChanged || !report.interactive {
        let axis = scroll.mainAxis()
        guard axis.valid else { return }
        // A new scene can arrive before a relative scroll is reported. Keep a
        // still-current movement, but never carry its completion across revisions.
        if revised && !report.interactive && !owesPosition
          && (axis.across != across || axis.offset != offset || offset == scroll.lastReportedOffset)
        {
          return
        }
        (offset, maximum, across) = (axis.offset, axis.maximum, axis.across)
      }
      setAppScrollInteractive(session, report.moved)
      if report.completed && !revised { reportSnapChange(self, target) }
      if postAppScrolled(
        session, report.session, report.publicationGeneration, &target, offset, maximum,
        report.completed && !revised)
      {
        sent = true
        if scroll.movementNoticed { scroll.endMovement() }
        scroll.lastReportedOffset = offset
        scroll.reportedRange = (across, maximum)
        reports.postedCount += 1
      } else if macCoreOffMain && (!report.completed || owesPosition || revised) {
        // A refused jump may still owe the worker its new range.
        var retry = report
        retry.completed = false
        reports.pending[id] = retry
        reports.needsFlushAfterDrain = true
      }
    }
    if pending.count == 1, let one = pending.first {
      send(one.key, one.value)
    } else {
      let placed = pending.map { (snapshot?.place($0.key) ?? Int.max, $0.key, $0.value) }
      for (_, id, report) in placed.sorted(by: { $0.0 < $1.0 }) { send(id, report) }
    }
    setAppScrollInteractive(session, false)
    if flushMacListPlacements() { sent = true }
  }
}

@inline(__always) private func reportSnapChange<T>(_: T, _: ExactSceneTarget) {}

@inline(__always) private func snapsAlong<T>(_: T, _: UInt32, _: Bool) -> Bool { false }
