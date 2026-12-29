// A worker frame can supersede a queued report. Start each revision with
// what the engine actually saw and sample after AppKit has tiled the clip.
@MainActor final class MacScrollGeometry {
  let scrollerStyle = macScrollerLaunch(CommandLine.arguments)

  private struct Reading: Equatable {
    var gutters: SIMD2<UInt8>
    let insets, frame, content: SIMD4<Float>

    init(_ sample: ExactScrollMeasurement) {
      gutters = SIMD2(sample.gutters.0, sample.gutters.1)
      let (e, f, c) = (sample.adjusted, sample.frame, sample.content)
      insets = SIMD4(e.top, e.right, e.bottom, e.left)
      frame = SIMD4(f.x, f.y, f.width, f.height)
      content = SIMD4(c.x, c.y, c.width, c.height)
    }
  }

  // A change in wrapping can bring back a bar that just disappeared. After
  // four tilings at one size reserve the union until the document changes.
  struct Tiling {
    let generation: UInt32
    let size: CGSize
    var passes = 0
    var largest = SIMD2<UInt8>.zero
    var settled: CGSize?

    mutating func resolve(_ actual: SIMD2<UInt8>, previous: SIMD2<UInt8>, document: CGSize)
      -> SIMD2<UInt8>
    {
      if let settled, document != settled {
        self = Tiling(generation: generation, size: size)
      }
      if passes >= 4 {
        if previous == largest { settled = document }
        return largest
      }
      if actual == previous {
        passes = 0
        largest = .zero
      } else {
        passes += 1
        largest = pointwiseMax(largest, actual)
      }
      return actual
    }
  }
  private var tilings: [UInt32: Tiling] = [:]

  private var pending = false
  private var dirty: Set<UInt32> = []
  private var revision: UInt64?
  private typealias Reader = (id: ExactContentOwnerId, fields: UInt8, reported: Reading?)
  private var readers: [UInt32: Reader] = [:]

  func schedule(_ host: SessionView, node: UInt32? = nil, fields: UInt8 = .max) {
    if let node {
      if fields == .max {
        guard
          readers[node] != nil || tilings[node] != nil
            || (host.views[node] as? SceneScrollView)?.scrollerStyle == .legacy
        else { return }
      } else {
        guard let reader = readers[node], reader.fields & fields != 0 else { return }
      }
      // The queued callback already carries the first clip.
      if pending { dirty.insert(node) }
    }
    guard !pending else { return }
    pending = true
    DispatchQueue.main.async { [weak host] in
      self.pending = false
      guard let host, !host.retired else { return }
      self.sample(host, node)
    }
  }

  func retry(_ host: SessionView) {
    if !dirty.isEmpty { schedule(host) }
  }

  private func sample(_ host: SessionView, _ first: UInt32?) {
    guard let session = host.session, let snapshot = host.snapshot else { return }
    let current = snapshot.header.revision
    var changed = false
    func read(_ reader: Reader) {
      let (id, fields, prior) = reader
      var reported = prior
      guard let port = host.views[id.node] as? SceneScrollView,
        host.snapshot?.node(id.node)?.generation == id.generation
      else { return }
      // The published clip acknowledges even a worker report overtaken by another frame.
      let legacy = port.scrollerStyle == .legacy
      let tracking = legacy || tilings[id.node] != nil
      let applied = tracking ? snapshot.appliedGutters(id.node) : .zero
      let clear = applied == nil && tilings[id.node]?.generation == id.generation
      reported?.gutters = applied ?? .zero
      let mounted = port.window != nil
      var sample = ExactScrollMeasurement()
      if mounted {
        if legacy, let applied {
          var tiling = tilings[id.node] ?? Tiling(generation: id.generation, size: port.bounds.size)
          if tiling.generation != id.generation || tiling.size != port.bounds.size {
            tiling = Tiling(generation: id.generation, size: port.bounds.size)
          }
          let gutters = tiling.resolve(
            port.tiledGutters, previous: applied,
            document: port.documentView?.frame.size ?? .zero)
          tilings[id.node] = tiling
          sample.gutters = (gutters.x, gutters.y)
        } else if applied == .zero {
          tilings[id.node] = nil
        }
        func rect(_ r: CGRect, axes: UInt8) -> ExactSegmentRect {
          ExactSegmentRect(
            x: axes & 1 == 0 ? 0 : Float(r.origin.x), y: axes & 2 == 0 ? 0 : Float(r.origin.y),
            width: Float(r.width),
            height: Float(r.height))
        }
        if fields & 1 != 0 {
          let e = port.contentView.contentInsets
          sample.adjusted = ExactSafeAreaInsets(
            top: Float(e.top), right: Float(e.right), bottom: Float(e.bottom), left: Float(e.left))
        }
        if fields & 2 != 0 {
          sample.frame = rect(port.bounds, axes: fields >> 3)
        }
        if fields & 4 != 0 {
          var content = port.documentView?.frame ?? .zero
          // During a gesture this is how far a placement has moved the document.
          if port.isLiveScrolling { content.origin.y = 0 }
          sample.content = rect(content, axes: fields >> 5)
        }
      }
      let reading = mounted ? Reading(sample) : nil
      guard clear || reading != reported else { return }
      let status =
        mounted
        ? exact_session_update_scroll_geometry(session, current, id, &sample)
        : exact_session_update_scroll_geometry(session, current, id, nil)
      if status >= 0 {
        readers[id.node]?.reported = reading
        if clear { tilings[id.node] = nil }
      }
      if status == -2 { dirty.insert(id.node) }
      if status > 0 { changed = true }
    }

    var nodes = dirty
    dirty = []
    if let first { nodes.insert(first) }
    if current != revision {
      revision = current
      readers.removeAll(keepingCapacity: true)
      nodes.formUnion(tilings.keys)
      var cursor = 0
      var id = ExactContentOwnerId()
      var fields: UInt8 = 0
      var prior = ExactScrollMeasurement()
      while true {
        let target = nextMacScrollGeometry(session, &cursor, &id, &fields, &prior)
        guard target != 0 else { break }
        let reader: Reader = (id, fields, target == 2 ? Reading(prior) : nil)
        readers[id.node] = reader
        nodes.remove(id.node)
        read(reader)
      }
    }
    for node in nodes {
      if let reader = readers[node] {
        read(reader)
      } else if let generation = snapshot.node(node)?.generation,
        let port = host.views[node] as? SceneScrollView,
        port.scrollerStyle == .legacy || tilings[node] != nil
      {
        let id = ExactContentOwnerId(node: node, generation: generation)
        read((id, 0, Reading(ExactScrollMeasurement())))
      } else {
        tilings[node] = nil
      }
    }
    if changed && !macCoreOffMain { host.take() }
  }
}
