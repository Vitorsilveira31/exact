extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    // An optimized `precondition` stops without its message.
    func check(_ step: String, _ holds: Bool, _ found: Any) {
      if !holds { fatalError("\(step): \(found)") }
    }
    func until(_ step: String, _ ready: () -> Bool) {
      let limit = Date(timeIntervalSinceNow: 10)
      while !ready() {
        if Date() > limit { fatalError("waiting for \(step)") }
        _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.01))
      }
    }
    until("the window") { sessionView?.snapshot != nil && macEditsSettled(sessionView!) }
    guard let host = sessionView, let id = host.nodeByTestId("types"),
      let log = host.nodeByTestId("log"), let control = host.views[id] as? SceneSelectView
    else { fatalError("missing note types") }
    let popup = control.popup
    func press(_ name: String) {
      let scene = host.snapshot!
      let button = scene.order.first { scene.name($0) == name }!
      check("press \(name)", host.performAccessiblePress(button), button)
    }
    func choose(_ row: Int) {
      popup.selectItem(at: row)
      check("choose \(row)", popup.sendAction(popup.action, to: popup.target), popup.itemTitles)
    }
    func expect(_ step: String, _ titles: [String], _ selected: Int, _ state: String) {
      let wanted = "\(titles) \(selected) \(state)"
      func found() -> String {
        "\(popup.itemTitles) \(popup.indexOfSelectedItem) \(host.snapshot!.text(log))"
      }
      let limit = Date(timeIntervalSinceNow: 10)
      while found() != wanted, Date() < limit {
        _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.01))
      }
      check(step, found() == wanted, found())
    }

    let opened = ["Installed", "Basic", "Cloze", "", "Any", "Suggested", "Listening", "Listening"]
    expect("a value that matches nothing", opened, -1, "nothing 0")
    let title = popup.titleOfSelectedItem
    check("no heading in the closed control", title == nil, title ?? "")
    let items = popup.itemArray
    check("the separator", items[3].isSeparatorItem, items)
    if #available(macOS 14, *) {
      check("native headings", items[0].isSectionHeader && items[5].isSectionHeader, items)
    } else {
      check("headings nobody can choose", !items[0].isEnabled && !items[5].isEnabled, items)
    }
    if #available(macOS 14.4, *) {
      let lines = [items[1].subtitle, items[7].subtitle]
      check("the second lines", lines == [nil, "A transcript on the front"], lines)
    }
    let names = items[6...].map { $0.accessibilityLabel() ?? "" }
    check("spoken names", names[1] == "Listening, A transcript on the front", names)
    check("two spoken names", names[0] != names[1], names)

    choose(5)
    check("no choice of a heading", !host.selectPicks.contains(id), popup.itemTitles)
    choose(6)
    expect("the first option of the second group", opened, 6, "listening 1")
    check("the closed title", popup.titleOfSelectedItem == "Listening", popup.itemTitles)
    let widths = [control.frame.width, popup.intrinsicContentSize.width]
    check("the width of the first lines", abs(widths[0] - widths[1]) < 12, widths)
    choose(7)
    expect("an option with the same title", opened, 7, "reading 2")

    press("Add")
    let added = ["Yours", "Basic", "Cloze", "Image"] + opened[3...]
    expect("a new heading and option", added, 8, "reading 2")
    choose(3)
    expect("the new option", added, 3, "Image 3")
    press("Empty")
    expect("a group without options", Array(opened[4...]), -1, "Image 3")

    press("Turn")
    until("a disabled group") { !popup.itemArray[2].isEnabled }
    choose(2)
    check("no choice in a disabled group", !host.selectPicks.contains(id), popup.itemTitles)
    press("Turn")
    until("an enabled group") { popup.itemArray[2].isEnabled }
    choose(2)
    expect("its option", Array(opened[4...]), 2, "listening 4")
  }
}
