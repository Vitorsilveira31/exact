import AppKit
import ExactAppModules

@main @MainActor
struct CheckOutline {
  static func main() throws {
    _ = NSApplication.shared
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 320, height: 400), styleMask: [.titled],
      backing: .buffered, defer: false)
    window.isReleasedWhenClosed = false
    defer { window.close() }
    var toggles: [String] = []
    let events = ExactNativeEvents(
      emit: { _, text in
        let event = try! JSONSerialization.jsonObject(with: Data(text.utf8)) as! [String: Any]
        precondition(event["exact:event"] as? String == "toggled")
        toggles += event["args"] as! [String]
      }, onIntrinsicSize: { _ in })
    let items = #"""
      [{"id":"a","parent":"","name":"Study"},
       {"id":"b","parent":"a","name":"Japanese"},
       {"id":"c","parent":"b","name":"Verbs"}]
      """#
    let module = OutlineModule(context: ExactModuleContext())
    let outline = try OutlineModule.views["folder-outline"]!.create(
      module: module, props: ["items": items, "expanded": "[]"], events: events)
    window.contentView = outline.view
    let list = (outline.view as! NSScrollView).documentView as! NSOutlineView
    precondition(outline.keyView === list && window.makeFirstResponder(list))
    func show(_ expanded: String, _ selected: Int, _ rows: String = items) throws {
      try outline.setProps(["items": rows, "expanded": expanded])
      precondition(list.selectedRow == selected && window.firstResponder === list)
    }
    func arrow(left: Bool) {
      let key = left ? "\u{f702}" : "\u{f703}"
      let event = NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: [.numericPad, .function],
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: key, charactersIgnoringModifiers: key, isARepeat: false,
        keyCode: left ? 123 : 124)!
      list.keyDown(with: event)
    }
    precondition(list.numberOfRows == 1)
    list.selectRowIndexes([0], byExtendingSelection: false)
    arrow(left: false)
    try show(#"["a"]"#, 0)
    precondition(list.numberOfRows == 2)
    list.selectRowIndexes([1], byExtendingSelection: false)
    arrow(left: false)
    try show(#"["a","b"]"#, 1)
    list.selectRowIndexes([0], byExtendingSelection: false)
    arrow(left: true)
    try show(#"["b"]"#, 0)
    precondition(list.numberOfRows == 1)
    arrow(left: false)
    try show(#"["b","a"]"#, 0)
    precondition(list.numberOfRows == 3)
    for (i, name) in ["Study", "Japanese", "Verbs"].enumerated() {
      let label = list.view(atColumn: 0, row: i, makeIfNecessary: true) as! NSTextField
      precondition(label.stringValue == name && list.level(forRow: i) == i)
      precondition(list.isExpandable(list.item(atRow: i)) == (i < 2))
    }
    list.selectRowIndexes([2], byExtendingSelection: false)
    arrow(left: false)
    let shifted = items.replacingOccurrences(
      of: "[{", with: #"[{"id":"d","parent":"","name":"Home"},{"#)
    try show(#"["a","b"]"#, 3, shifted)
    try show(#"["b","a"]"#, 0, #"[{"id":"a","parent":"","name":"Study"}]"#)
    precondition(list.numberOfRows == 1)
    try show("[]", -1, "[]")
    precondition(list.numberOfRows == 0 && toggles == ["a", "b", "a", "a"])
    outline.destroy()
    precondition(list.dataSource == nil && list.delegate == nil)
  }
}
