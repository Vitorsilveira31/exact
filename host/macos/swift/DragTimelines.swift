/// Only mounted names participate. A display tick visits just the labels
/// bound to the card that moved.
@MainActor final class MacDragTimelines {
  private var rows: [UInt32: TimelineBinding] = [:]
  private var targets: [UInt32: [UInt32]] = [:]

  func remove(_ id: UInt32) {
    rows[id] = nil
    targets[id] = nil
  }

  func update(_ id: UInt32, _ timeline: MotionTimeline?, _ specs: [MotionAnimSpec]) -> Bool {
    rows[id] = timeline.map { TimelineBinding(timeline: $0, specs: specs) }
    return (timeline?.consumer ?? 0) != 0
  }

  func drives(_ id: UInt32) -> Bool { (rows[id]?.timeline.consumer ?? 0) != 0 }

  func sync(_ host: SessionView, _ scene: Snapshot) {
    targets.removeAll(keepingCapacity: true)
    guard !rows.isEmpty else { return }
    let resolve = timelineResolver(rows, scene)
    for (id, row) in rows where row.timeline.consumer != 0 {
      guard let source = resolve(id, row.timeline.consumer) else {
        host.fades.seek(id, nil)
        continue
      }
      targets[source, default: []].append(id)
    }
  }

  func refresh(_ host: SessionView) {
    guard let scene = host.snapshot else { return }
    for source in targets.keys {
      let gesture: ExactSceneGesture? = scene.row(source, .gesture)
      let x = gesture.map { CGFloat($0.tx) + host.swiped(.zero, source, scene).origin.x }
      follow(source, x ?? 0, host)
    }
  }

  func follow(_ source: UInt32, _ x: CGFloat, _ host: SessionView) {
    guard let consumers = targets[source] else { return }
    for id in consumers {
      host.fades.seek(id, rows[id]?.timeline.dragProgress(Double(x)))
    }
  }
}

extension MacFades {
  fileprivate func seek(_ id: UInt32, _ progress: Double?) {
    guard var state = states[id], let layer = state.layer else { return }
    guard let progress else {
      if state.clocks.isEmpty { return }
      state.clear()
      states[id]?.clocks = []
      return
    }
    if state.clocks.count == state.enter.count,
      state.enter.indices.allSatisfy({
        state.clocks[$0].pause == state.enter[$0].timelineTime(progress)
      })
    {
      return
    }
    state.clear()
    // Held tracks leave the layer's placement and opacity available as
    // the resting values for implicit stops and for the next revision.
    state.clocks = state.enter.map { (0, $0.timelineTime(progress)) }
    states[id] = state
    play(state.enter, layer, state.basis, 0, clocks: state.clocks, channels: state.channels)
  }
}

@MainActor func refreshMacSwipes(_ host: SessionView) {
  host.fades.timelines.refresh(host)
}

@MainActor func followMacSwipe(_ host: SessionView, _ id: UInt32, _ x: CGFloat) {
  host.fades.timelines.follow(id, x, host)
}
