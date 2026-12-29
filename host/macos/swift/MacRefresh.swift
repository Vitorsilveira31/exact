import AppKit

/// Runs the refresh action of a scroll view and shows its progress.
@MainActor class MacRefreshControl: NSObject, MacPull {
  fileprivate weak var scroll: SceneScrollView?
  private let generation: UInt32
  fileprivate private(set) var busy = false

  static func sync(_ scroll: SceneScrollView, _ id: UInt32, _ scene: Snapshot) {
    guard let row: ExactSceneRefresh = scene.row(id, .refresh), let node = scene.node(id),
      row.flags & 3 != 0
    else {
      scroll.pull?.remove()
      scroll.pull = nil
      return
    }
    if (scroll.pull as? MacRefreshControl)?.generation != node.generation {
      scroll.pull?.remove()
      scroll.pull = make(scroll, node.generation)
    }
    guard let control = scroll.pull as? MacRefreshControl else { return }
    control.busy = row.flags & 1 != 0
    control.render()
  }

  private static func make(_ scroll: SceneScrollView, _ generation: UInt32) -> MacRefreshControl {
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) { return MacSystemRefresh(scroll, generation) }
    #endif
    return MacDrawnRefresh(scroll, generation)
  }

  fileprivate init(_ scroll: SceneScrollView, _ generation: UInt32) {
    self.scroll = scroll
    self.generation = generation
  }

  fileprivate func render() {}

  fileprivate var atTop: Bool {
    guard let clip = scroll?.contentView else { return false }
    return clip.scrollPosition.y <= clip.scrollPixel / 2
  }

  fileprivate func target() -> (SessionView, Snapshot)? {
    guard let scroll, let host = scroll.host, !host.retired, scroll.window != nil,
      host.views[scroll.nodeId] === scroll, let scene = host.snapshot,
      let node = scene.node(scroll.nodeId), node.generation == generation,
      node.flags & SceneFlag.disabled == 0, !scene.inert(scroll.nodeId),
      let row: ExactSceneRefresh = scene.row(scroll.nodeId, .refresh), row.flags & 3 == 2
    else { return nil }
    return (host, scene)
  }

  fileprivate func post() -> Bool {
    guard let scroll, let (host, scene) = target(), let session = host.session else { return false }
    let eventTarget = ExactSceneTarget(
      revision: scene.header.revision, node: scroll.nodeId, generation: generation)
    let delivered = postAppNativeEvent(
      session, eventTarget, SceneNativeEvent.refresh.rawValue, "", scene)
    if delivered || !macCoreOffMain { host.take() }
    return delivered
  }

  func begin() -> Bool { atTop && target() != nil }

  func update(_ event: NSEvent) {}

  func cancel() {}

  func remove() {}
}

#if canImport(AppKit, _version: 2700)
  @available(macOS 27, *)
  private final class MacSystemRefresh: MacRefreshControl {
    private let control: NSRefreshController
    private var pulling = false

    override init(_ scroll: SceneScrollView, _ generation: UInt32) {
      control = scroll.refreshController ?? NSRefreshController()
      super.init(scroll, generation)
      control.target = self
      control.action = #selector(pulled)
      scroll.refreshController = control
      NotificationCenter.default.addObserver(
        self, selector: #selector(settled), name: NSScrollView.didEndLiveScrollNotification,
        object: scroll)
    }

    override func render() {
      if busy { pulling = false }
      guard let clip = scroll?.contentView, !pulling, busy != control.isRefreshing else { return }
      guard busy else { return control.endRefreshing() }
      let shows = atTop
      control.beginRefreshing()
      // AppKit makes room above the rows. A list at its top moves down to show the indicator.
      if shows { clip.scrollToPosition(CGPoint(x: clip.scrollPosition.x, y: 0)) }
    }

    @objc private func pulled() {
      pulling = true
      if !post() { pulling = false }
      render()
    }

    // An action that never sets `refreshing` ends with the pull.
    @objc private func settled(_: Notification) {
      pulling = false
      render()
    }

    // A list that hides or leaves its window gets no end of the scroll.
    override func cancel() {
      guard let scroll, scroll.window == nil || scroll.isHiddenOrHasHiddenAncestor else { return }
      pulling = false
      render()
    }

    override func remove() {
      NotificationCenter.default.removeObserver(self)
      control.target = nil
      if control.isRefreshing { control.endRefreshing() }
      detach()
    }

    // AppKit keeps the controller until the room above the rows has closed. A new owner of
    // the scroll view can take it over meanwhile.
    private func detach() {
      guard let scroll, scroll.refreshController === control, control.target == nil else { return }
      scroll.refreshController = nil
      guard scroll.refreshController != nil else { return }
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.1) { self.detach() }
    }
  }
#endif

private final class MacDrawnRefresh: MacRefreshControl {
  private let indicator = NSProgressIndicator()
  private var distance: CGFloat?

  override init(_ scroll: SceneScrollView, _ generation: UInt32) {
    super.init(scroll, generation)
    indicator.style = .spinning
    indicator.controlSize = .small
    indicator.sizeToFit()
    indicator.frame.origin = NSPoint(
      x: (scroll.bounds.width - indicator.frame.width) / 2,
      y: scroll.isFlipped ? 6 : scroll.bounds.height - indicator.frame.height - 6)
    indicator.autoresizingMask = [
      .minXMargin, .maxXMargin, scroll.isFlipped ? .maxYMargin : .minYMargin,
    ]
    indicator.setAccessibilityLabel("Refresh")
    scroll.addSubview(indicator)
  }

  override func render() {
    if busy { distance = nil }
    indicator.isHidden = !busy && distance == nil
    indicator.isIndeterminate = busy
    if busy {
      indicator.startAnimation(nil)
    } else {
      indicator.stopAnimation(nil)
      indicator.doubleValue = min(100, Double(distance ?? 0) * 100 / 64)
    }
  }

  override func begin() -> Bool {
    guard super.begin() else { return false }
    distance = 0
    return true
  }

  override func update(_ event: NSEvent) {
    guard let value = distance else { return }
    if event.phase == .began || event.phase == .changed {
      let next = value + event.scrollingDeltaY
      guard next > 0 else { return cancel() }
      distance = next
      render()
      return
    }
    cancel()
    if event.phase == .ended, value >= 64 { _ = post() }
  }

  override func cancel() {
    guard distance != nil else { return }
    distance = nil
    render()
  }

  override func remove() {
    indicator.stopAnimation(nil)
    indicator.removeFromSuperview()
  }
}
