extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, !window.isVisible, let host = sessionView else {
      fatalError("missing window")
    }
    // Core on a worker sends the first frame later.
    let limit = Date(timeIntervalSinceNow: 10)
    while host.nodeByTestId("menu-text") == nil, Date() < limit {
      _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
    }
    window.layoutIfNeeded()
    func view(_ name: String) -> NSView {
      guard let id = host.nodeByTestId(name), let view = host.views[id] else {
        fatalError("missing \(name)")
      }
      return view
    }
    func frame(_ view: NSView) -> NSRect { view.convert(view.bounds, to: host) }
    var failures: [String] = []
    for name in ["switch", "rtl", "checkbox", "slider", "date", "time", "both", "menu"] {
      let box = view(name)
      let control = (box as? MacFormView)?.control ?? (box as! NSControl)
      let (drawn, text) = (frame(control), frame(view("\(name)-text")))
      let need = control.intrinsicContentSize
      let gap = name == "rtl" ? drawn.minX - text.maxX : text.minX - drawn.maxX
      print(name, "box", frame(box), "drawn", drawn, "needs", need, "gap", gap)
      if drawn.width < need.width || drawn.height < need.height || abs(gap - 8) > 0.5
        || !frame(box).insetBy(dx: -0.01, dy: -0.01).contains(drawn)
      {
        failures.append("\(name): \(drawn) in \(frame(box)), needs \(need), \(gap) from its text")
      }
    }
    // A box that the author made narrower keeps the switch in its middle.
    let narrow = view("narrow") as! SceneSwitchView
    let (box, drawn) = (frame(narrow), frame(narrow.toggle))
    if box.width != 44 || abs(drawn.midX - box.midX) > 0.5
      || drawn.maxX > frame(view("narrow-text")).minX
    {
      failures.append("narrow: \(drawn) in \(box)")
    }
    guard failures.isEmpty else {
      FileHandle.standardError.write(Data(failures.joined(separator: "\n").utf8))
      exit(1)
    }
  }
}
