import AppKit

// AppKit can track a gesture itself after the first event reaches the scroll view.
@MainActor func monitorMacScrollDrag(_ host: SessionView, _ event: NSEvent) -> Bool {
  guard event.type == .scrollWheel else { return false }
  if let view = (host.scrollReportsStorage as? MacScrollDrag)?.owner,
    event.window === view.window,
    event.phase == .ended || event.phase == .cancelled || !event.momentumPhase.isEmpty
  {
    MacScrollDrag.wheel(view, event)
  }
  return true
}

typealias MacScrollState = MacScrollDrag

/// One scroll view owns the direct input. AppKit keeps live scrolling through momentum.
final class MacScrollDrag {
  let reports = MacScrollReports()
  private(set) weak var owner: SceneScrollView?
  private var generation: UInt32?
  private var lift: NSEvent?
}

@MainActor extension MacScrollDrag {
  static func interrupt(_ view: SceneScrollView) {
    if let previous = (view.host?.scrollReportsStorage as? MacScrollDrag)?.owner {
      finish(previous)
    }
  }

  static func wheel(_ view: SceneScrollView, _ event: NSEvent) {
    guard let drag = view.host?.scrollState else { return }
    if !event.momentumPhase.isEmpty {
      finish(view, momentum: true)
    } else if event.phase == .cancelled {
      finish(view)
    } else if event.phase == .ended {
      guard drag.owner === view, drag.lift == nil else { return }
      // A separate momentum event can follow the lift. A new gesture invalidates this turn.
      drag.lift = event
      DispatchQueue.main.async { [weak view, weak drag] in
        guard let view, let drag, drag.owner === view, drag.lift === event else { return }
        view.settleLiveScroll()
      }
    } else if event.phase != .mayBegin {
      if drag.lift != nil { interrupt(view) }
      arm(view)
    }
  }

  static func live(_ view: SceneScrollView, _ event: NSEvent?) {
    if let event, event.type == .scrollWheel {
      guard event.momentumPhase.isEmpty, event.phase == .began || event.phase == .changed else {
        return
      }
    }
    arm(view)
  }

  static func arm(_ view: SceneScrollView) {
    guard let host = view.host, !host.retired else { return }
    let drag = host.scrollState
    if drag.owner === view { return }
    if let previous = drag.owner { finish(previous) }
    guard host.views[view.nodeId] === view, let scene = host.snapshot,
      let row: ExactSceneScrollExtent = scene.row(view.nodeId, .scrollextent),
      row.scroll_events & 1 != 0
    else { return }
    drag.owner = view
    drag.lift = nil
    drag.generation = nil
  }

  @discardableResult static func moved(_ view: SceneScrollView) -> Bool {
    guard let host = view.host, !host.retired, let session = host.session,
      let scene = host.snapshot,
      let generation = view.nodeGeneration, host.views[view.nodeId] === view
    else { return false }
    let drag = host.scrollState
    guard drag.owner === view, drag.generation == nil else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: view.nodeId, generation: generation)
    drag.generation = generation
    if postAppNativeEvent(session, target, SceneNativeEvent.scrolldragstart.rawValue, "", scene) {
      host.take()
      return true
    }
    discard(view)
    if !macCoreOffMain { host.take() }
    return false
  }

  static func discard(_ view: SceneScrollView) {
    guard let drag = view.host?.scrollReportsStorage as? MacScrollDrag, drag.owner === view else {
      return
    }
    drag.owner = nil
    drag.lift = nil
  }

  static func finish(_ view: SceneScrollView, momentum: Bool = false, gliding: Bool = false) {
    guard let host = view.host, let drag = host.scrollReportsStorage as? MacScrollDrag,
      drag.owner === view
    else { return }
    discard(view)
    let id = view.nodeId
    guard let generation = drag.generation, generation == view.nodeGeneration,
      host.views[id] === view, !host.retired
    else { return }
    let stop = (gliding ? view.lineWheel?.target : nil) ?? view.contentView.boundedScrollPosition
    // A single wheel tick can begin and end before the run loop posts its offset.
    if drag.reports.due[id] == .quiet {
      host.enqueueMacScroll(view, allowQuiet: false, interactive: view.isLiveScrolling)
    }
    if drag.reports.pending[id] != nil { host.flushMacScrollReports() }
    guard !host.retired, let session = host.session, let scene = host.snapshot,
      host.views[id] === view, view.nodeGeneration == generation
    else { return }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: id, generation: generation)
    let value = "0,0,\(stop.x),\(stop.y),\(momentum || gliding ? 1 : 0)"
    if postAppNativeEvent(session, target, SceneNativeEvent.scrolldragend.rawValue, value, scene)
      || !macCoreOffMain
    {
      host.take()
    }
  }
}
