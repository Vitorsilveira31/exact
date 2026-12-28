extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    typealias Element = any NSAccessibilityProtocol
    func view(_ name: String) -> NSView {
      guard
        let view = host.testIds.first(where: { $0.value == name }).flatMap({ host.views[$0.key] })
      else { fatalError("no \(name)") }
      return view
    }
    func say(_ element: Element) -> String {
      let value = element.accessibilityValue()
      return [
        element.accessibilityRole()?.rawValue, element.accessibilityTitle(),
        value.map { "\($0 is NSNumber ? "" : "text ")\($0)" }, element.accessibilityLabel(),
      ].map { $0.map { $0.isEmpty ? "-" : $0 } ?? "-" }.joined(separator: "|")
    }
    /// What an assistive app gets below `element`, in order.
    func tree(_ element: Element) -> [String] {
      NSAccessibility.unignoredChildren(from: element.accessibilityChildren() ?? []).flatMap {
        child -> [String] in
        guard let child = child as? Element else { return [] }
        return [say(child)] + tree(child)
      }
    }
    var wrong: [String] = []
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { return wrong.append("no \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func check(_ name: String, _ expected: String, below: [String] = []) {
      let view = view(name)
      guard view.isAccessibilityElement(), say(view) == expected, tree(view) == below else {
        return wrong.append("\(name): \(say(view)), below it \(tree(view))")
      }
      guard tree(host).filter({ $0 == expected }).count == 1 else {
        return wrong.append("\(name) is not once in the window")
      }
    }
    func help(_ name: String) -> String? {
      let target = macFocusTargetView(view(name))
      let element = NSAccessibility.unignoredDescendant(of: target) as? Element
      return element?.accessibilityHelp()
    }
    func check(_ name: String, tip: String?, help text: String?) {
      if view(name).toolTip != tip || help(name) != text {
        wrong.append("\(name): tip \(view(name).toolTip ?? "-"), help \(help(name) ?? "-")")
      }
    }
    func press(_ name: String) {
      if !view(name).accessibilityPerformPress() { fatalError("press \(name)") }
    }

    until("the headings") { host.testIds.values.contains("flatten") }
    let more = "AXButton|-|-|More"
    check("line", "AXHeading|Inbox|2|-")
    check("was", "AXHeading|Inbox|1|-")
    check("named", expectsWorker ? "AXHeading|9 h|2|-" : "AXHeading|Nine hours|2|-")
    check("selectable", "AXHeading|Inbox|4|-")
    check("box", "AXHeading|Inbox today More|2|-", below: [more])
    // A row with a colour of its own, a selectable text with a link, and a heading inside.
    let stops = ["AXButton|-|-|All", "AXLink|-|-|guide", "AXHeading|Part|3|-"]
    check("mixed", "AXHeading|Read All the guide Part|2|-", below: stops)
    check("link", "AXHeading|Inbox|5|-")
    check("plain", "AXStaticText|-|text Plain|Plain")

    check("send", tip: "Send now", help: "Sent daily Stop at any time")
    check("keep", tip: "Keep it", help: "Keep it")
    check("to", tip: nil, help: "Sent daily")
    check("copy", tip: nil, help: "Sent daily")
    check("old", tip: nil, help: "Old text")

    press("change")
    until("the change") { say(view("line")) == "AXHeading|Archive|3|-" }
    check("box", "AXHeading|Archive today More|3|-", below: [more])
    check("selectable", "AXHeading|Archive|4|-")
    check("mixed", "AXHeading|Read All the guide later Part|2|-", below: stops)
    until("the new description") { help("to") == "Sent weekly" }

    press("flatten")
    until("the plain text") { view("was").accessibilityRole() == .staticText }
    check("was", "AXStaticText|-|text Archive|Archive")
    until("the description of its own") { help("to") == "One name" }
    check("send", tip: "Send now", help: "Stop at any time")
    check("copy", tip: nil, help: nil)
    check("new", tip: nil, help: nil)
    if !wrong.isEmpty { fatalError(wrong.joined(separator: "; ")) }
    window.orderOut(nil)
  }
}
