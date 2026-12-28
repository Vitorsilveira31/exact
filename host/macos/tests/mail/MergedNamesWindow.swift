extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func find(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    /// The elements an assistive client reaches from the scene, in its order.
    func elements(_ parent: Any) -> [NSView] {
      ((parent as? NSView)?.accessibilityChildren() ?? []).flatMap { child -> [NSView] in
        guard let view = child as? NSView else { return [] }
        return view.isAccessibilityElement() ? [view] + elements(view) : elements(view)
      }
    }
    func item(_ name: String) -> NSView? {
      let found = elements(host).filter { $0.accessibilityLabel() == name }
      precondition(found.count < 2, "\(name) is read \(found.count) times")
      return found.first
    }
    func wait(_ name: String) -> NSView {
      let deadline = Date().addingTimeInterval(8)
      while item(name) == nil {
        if Date() > deadline {
          fatalError("no \(name) in \(elements(host).map { $0.accessibilityLabel() ?? "-" })")
        }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      return item(name)!
    }
    func press(_ name: String) {
      precondition(host.performAccessiblePress(find(name)), "press \(name)")
    }

    let today = wait("Today, 2 tasks, due")
    let tomorrow = wait("Tomorrow, 2 errands, Open")
    precondition(today.accessibilityRole() == .group && tomorrow.accessibilityRole() == .group)
    precondition(item("Open")?.isDescendant(of: tomorrow) == true, "the button left its group")
    precondition(host.views[find("layout")] == nil, "a box without a name got a view")

    let revision = host.snapshot!.header.revision
    press("strip")
    let deadline = Date().addingTimeInterval(8)
    while host.snapshot!.header.revision == revision {
      precondition(Date() < deadline, "the background was not removed")
      _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
    }
    precondition(item("Today, 2 tasks, due") === today, "the summary went with its background")

    press("add")
    precondition(wait("Today, 3 tasks, due") === today, "Add replaced the summary")
    precondition(wait("Tomorrow, 3 errands, Open") === tomorrow, "Add replaced the group")
    window.orderOut(nil)
  }
}
