// A picture that loads above the reader leaves the rows on screen in place, also when
// the gesture has passed it since the last report (LLP 1172.002.001).
extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, let host = sessionView else { fatalError("missing window") }
    func check(_ ok: Bool, _ message: @autoclosure () -> String) {
      if !ok { fatalError(message()) }
    }
    check(macCoreOffMain == expectsWorker, "wrong delivery path")
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func wait(_ message: @autoclosure () -> String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while true {
        window.layoutIfNeeded()
        if ready() { return }
        if Date() >= deadline { fatalError(message()) }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    var step = 0
    func settle() {
      host.flushMacScrollReports()
      step += 1
      guard let id = find("advance"), host.performAccessiblePress(id) else {
        fatalError("missing advance")
      }
      wait("Core did not reach step \(step)") {
        find("step").flatMap { host.snapshot?.text($0) } == "Step \(step)"
      }
    }
    // A worker publishes the first scene after the window opens.
    wait("missing list") { find("list").flatMap { host.views[$0] } != nil }
    guard let list = find("list"), let scroll = host.views[list] as? SceneScrollView else {
      fatalError("missing list")
    }
    let clip = scroll.contentView
    func move(by step: CGFloat) {
      clip.scroll(to: CGPoint(x: 0, y: clip.bounds.minY + step))
      scroll.reflectScrolledClipView(clip)
    }
    /// Where a row stands below the top of the clip.
    func top(_ row: Int) -> CGFloat? {
      guard let id = find("row-\(row)"), let view = host.views[id] else { return nil }
      return view.convert(view.bounds, to: clip).minY - clip.bounds.minY
    }
    func load(_ row: Int) {
      guard let id = find("picture-\(row)"), let snapshot = host.snapshot,
        let node = snapshot.node(id)
      else { fatalError("row \(row) is not mounted") }
      let size = ExactSceneNaturalImageSize(
        session: snapshot.header.session, revision: snapshot.header.revision, node: id,
        generation: node.generation, width: 60, height: 100, source_offset: 0, source_count: 0)
      macWindowImages(host).report(
        size, source: snapshot.sideText(id, .imagesource), to: host)
      wait("the picture of row \(row) kept its size") { host.snapshot?.node(id)?.height == 100 }
    }
    func post(_ name: Notification.Name) {
      NotificationCenter.default.post(name: name, object: scroll)
    }
    settle()
    post(NSScrollView.willStartLiveScrollNotification)
    move(by: 400)
    settle()
    // Row 10 is the first on screen after the first picture. The next step hides it
    // and stays inside the interval in which the host sends no position.
    for (step, picture) in [(CGFloat(0), 8), (60, 10)] {
      move(by: step)
      check(
        step == 0 || host.scrollReports.due[list] == .quiet, "the host reported a step of \(step)")
      let before = top(15)
      load(picture)
      settle()
      check(
        before != nil && top(15) == before,
        "picture \(picture) moved row 15 from \(before ?? .nan) to \(top(15) ?? .nan)")
    }
    post(NSScrollView.didEndLiveScrollNotification)
    settle()
  }
}
