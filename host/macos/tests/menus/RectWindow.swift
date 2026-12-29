private final class FlippedPage: NSView {
  override var isFlipped: Bool { true }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    let window = window!
    let host = sessionView!
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        guard Date() < deadline else { fatalError(label) }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    let background = ProcessInfo.processInfo.arguments.contains("--exact-background")
    until("first frame") { host.firstFrameTime != nil && (background || window.isVisible) }
    let dialogs = host.dialogHostStorage as! MacDialogHost
    func id(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    func press(_ name: String) { precondition(host.performAccessiblePress(id(name))) }
    let page = id("page")
    let target = id("definition")
    let image = host.views[page]!
    let surface = window.contentView!
    func panel() -> NSPopover? { dialogs.nativePopovers.panel(target) }
    func check(_ view: NSView, x: CGFloat, width: CGFloat = 64, dialog: UInt32? = nil) {
      let y = view.isFlipped ? 32 : view.bounds.height - 50
      let expected = view.convert(CGRect(x: x, y: y, width: width, height: 18), to: surface)
      func actual() -> CGRect? { dialogs.nativePopovers.panel(dialog ?? target)?.positioningRect }
      until("expected \(expected), got \(String(describing: actual()))") {
        actual() == expected
      }
      print("Word in window", surface.convert(expected, to: nil))
    }
    func send(_ rect: CGRect, from source: UInt32, to dialog: UInt32? = nil) {
      let destination = dialog ?? target
      let snapshot = host.snapshot!
      dialogs.applyDialogCommands([
        MacDialogCommand(
          target: destination, action: 4, generation: snapshot.node(destination)!.generation,
          source: source, sourceGeneration: snapshot.node(source)!.generation, sourceRect: rect)
      ])
    }
    let word = CGRect(x: 20, y: 32, width: 64, height: 18)
    let middle = word.offsetBy(dx: 240, dy: 100)
    window.center()
    send(middle, from: page)
    let content = host.views[target]!
    func inWindow(_ view: NSView, _ rect: CGRect) -> CGRect {
      view.window!.convertToScreen(view.convert(rect, to: nil))
    }
    let anchor = inWindow(image, middle)
    until("right edge") { inWindow(content, content.bounds).minX >= anchor.maxX }
    press("flip")
    until("left edge") { inWindow(content, content.bounds).maxX <= anchor.minX }
    dialogs.dismissDialog(target, notifyClose: true)
    if background { return }
    for x in [CGFloat.nan, 610] {
      send(CGRect(x: x, y: 32, width: 64, height: 18), from: page)
    }
    send(.zero, from: page)
    precondition(panel() == nil)
    press("open")
    check(image, x: 20)
    let first = panel()!
    let presentations = dialogs.presentedCount
    let draft = NSTextField(string: "draft")
    first.contentViewController!.view.addSubview(draft)
    let start = image.frame.minX
    press("resize")
    until("sidebar") { image.frame.minX == start + 60 }
    check(image, x: 20)
    let editorWindow = draft.window!
    precondition(editorWindow.makeFirstResponder(draft))
    let editor = draft.currentEditor()!
    press("next")
    check(image, x: 120)
    precondition(
      panel() === first && dialogs.presentedCount == presentations && draft.window != nil
        && draft.stringValue == "draft" && editorWindow.firstResponder === editor
        && draft.currentEditor() === editor)
    let sidebar = id("sidebar")
    let place = host.placement(sidebar, in: host.snapshot!)
    precondition(host.views[sidebar] == nil && place.parent.isFlipped)
    send(word, from: sidebar)
    let box = word.offsetBy(dx: place.frame.minX, dy: place.frame.minY)
    until("layout-only source") {
      panel()?.positioningRect == place.parent.convert(box, to: surface)
    }
    precondition(dialogs.statusPopover(target, from: Int(sidebar)) != nil)
    precondition(dialogs.statusPopover(target, from: Int(page)) == nil)
    let row = id("line")
    let original = host.views[row]
    let holder = FlippedPage(frame: CGRect(x: 38, y: 88, width: 600, height: 250))
    host.addSubview(holder)
    host.views[row] = holder
    followAppNamedBoxes(host, host.snapshot!)
    holder.frame.origin.x += 10
    precondition(panel() === first && first.positioningRect == holder.convert(word, to: surface))
    host.views[row] = original
    holder.removeFromSuperview()
    // The clipboard completion can dismiss only the opening that requested the hide.
    let pending = dialogs.stack.last!
    pending.hiding = true
    send(word, from: page)
    precondition(dialogs.stack.last !== pending && dialogs.stack.last?.hiding == false)
    check(image, x: 20)
    press("toggle")
    until("toggle closed") { panel() == nil }
    let clip = NSClipView(frame: CGRect(x: 120, y: 100, width: 300, height: 180))
    host.addSubview(clip)
    for view in [FlippedPage(), NSView()] {
      view.frame = CGRect(x: 0, y: 0, width: 600, height: 180)
      clip.documentView = view
      clip.scroll(to: .zero)
      clip.postsFrameChangedNotifications = false
      clip.postsBoundsChangedNotifications = false
      host.views[page] = view
      press("toggle")
      check(view, x: 20)
      let other = id("second")
      send(word, from: page, to: other)
      precondition(dialogs.nativePopovers.panel(other) != nil)
      dialogs.dismissDialog(target, notifyClose: true)
      clip.frame.origin.x += 10
      check(view, x: 20, dialog: other)
      clip.scroll(to: CGPoint(x: 52, y: 0))
      check(view, x: 52, width: 32, dialog: other)
      dialogs.dismissDialog(other, notifyClose: true)
      precondition(!clip.postsFrameChangedNotifications && !clip.postsBoundsChangedNotifications)
      clip.scroll(to: .zero)
      send(word, from: page)
      check(view, x: 20)
      clip.scroll(to: CGPoint(x: 52, y: 0))
      check(view, x: 52, width: 32)
      press("toggle")
      until("closed") { panel() == nil }
      precondition(!clip.postsFrameChangedNotifications && !clip.postsBoundsChangedNotifications)
    }
    host.views[page] = image
    press("open")
    check(image, x: 20)
    host.views[page] = nil
    followAppNamedBoxes(host, host.snapshot!)
    until("source removed") { panel() == nil }
    host.views[page] = image
    send(word, from: page)
    check(image, x: 20)
    press("block")
    until("inert source retired") { host.snapshot!.inert(page) && panel() == nil }
  }
}
