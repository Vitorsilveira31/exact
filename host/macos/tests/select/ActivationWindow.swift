extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, !window.isVisible, let host = sessionView else {
      fatalError("missing window")
    }
    func labels() -> [String] {
      guard let scene = host.snapshot else { return [] }
      return scene.subtree(Array(host.views.keys)).map { scene.text($0) }
    }
    func control<T>(_ name: String) -> T {
      for (id, view) in host.views where host.snapshot?.name(id) == name {
        if let view = view as? T { return view }
      }
      fatalError("missing \(name)")
    }
    func hears(_ expected: String, after act: () -> Void) {
      act()
      let limit = Date(timeIntervalSinceNow: 10)
      while !labels().contains(expected) {
        guard Date() < limit else { fatalError("expected \(expected), got \(labels())") }
        _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
      }
    }
    let toggle: SceneSwitchView = control("Switch")
    let level: SceneRangeView = control("Level")
    let drag: SceneRangeView = control("Drag")
    hears("none") {}
    hears("switch") { toggle.toggle.performClick(nil) }
    hears("dialog") {
      let open = host.views.keys.first { host.snapshot?.name($0) == "Open" }
      _ = open.map { host.performAccessiblePress($0) }
    }
    hears("level") { _ = level.slider.cell?.accessibilityPerformIncrement() }
    // A slider that is still dragged sends its value without a commit.
    hears("refused") { drag.send("5", commit: false) }
  }
}
