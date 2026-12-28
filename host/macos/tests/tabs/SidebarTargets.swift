/// A drag over the window. The list and the page read these members of it alone.
@MainActor
private final class TabDrag: NSObject, NSDraggingInfo {
  let draggingDestinationWindow: NSWindow?
  var draggingLocation: NSPoint
  let draggingPasteboard = NSPasteboard.withUniqueName()
  let draggingSequenceNumber: Int
  let draggingSourceOperationMask: NSDragOperation = .copy
  let springLoadingHighlight: NSSpringLoadingHighlight = .none
  let draggingSource: Any?
  let draggedImageLocation = NSPoint.zero
  let draggedImage: NSImage? = nil
  var draggingFormation: NSDraggingFormation = .default
  var animatesToDestination = false
  var numberOfValidItemsForDrop = 1

  init(_ window: NSWindow, _ source: LinkSource, _ number: Int) {
    (draggingDestinationWindow, draggingSource) = (window, source)
    (draggingLocation, draggingSequenceNumber) = (.zero, number)
    super.init()
  }

  func resetSpringLoading() {}
  func slideDraggedImage(to screenPoint: NSPoint) {}
  func enumerateDraggingItems(
    options: NSDraggingItemEnumerationOptions = [], for view: NSView?,
    classes classArray: [AnyClass], searchOptions: [NSPasteboard.ReadingOptionKey: Any] = [:],
    using block: @escaping (NSDraggingItem, Int, UnsafeMutablePointer<ObjCBool>) -> Void
  ) {}
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView,
      let sidebar = window.contentViewController as? MacTabSidebar,
      let menus = host.menuHostStorage as? MacMenuHost
    else { fatalError("missing window, sidebar or menus") }
    let test = SidebarChecks(window: window, host: host, sidebar: sidebar)
    let list = sidebar.list
    // AppKit gives a click to the list of the key window on the screen alone.
    let key: @convention(block) (AnyObject) -> Bool = { _ in true }
    class_replaceMethod(
      ExactWindow.self, #selector(getter: NSWindow.isKeyWindow), imp_implementationWithBlock(key),
      "B@:")
    window.orderFrontRegardless()
    window.becomeKey()
    window.layoutIfNeeded()

    var heard = ""
    func hears(_ more: String, _ page: String, _ what: String, line: Int = #line) {
      heard += more
      expect(
        test.id("log").flatMap { host.snapshot?.text($0) } == heard && test.shows(page),
        "\(what): \(test.id("log").flatMap { host.snapshot?.text($0) } ?? "nothing") for \(heard)",
        line: line)
    }
    func center(_ row: Int) -> NSPoint {
      let box = list.convert(list.rect(ofRow: row), to: nil)
      return NSPoint(x: box.midX, y: box.midY)
    }
    expect(list.numberOfRows == 3 && test.shows("library"), "\(list.numberOfRows) rows")

    // A right click and a Control-click open the menu of a tab and leave the selection.
    for (type, flags) in [
      (NSEvent.EventType.rightMouseDown, NSEvent.ModifierFlags()), (.leftMouseDown, .control),
    ] {
      let event = NSEvent.mouseEvent(
        with: type, location: center(1), modifierFlags: flags,
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, eventNumber: 1, clickCount: 1, pressure: 1)!
      window.sendEvent(event)
      expect(menus.activeContextMenu?.items.map(\.title) == ["Settings"], "no menu for \(type)")
      expect(list.selectedRow == 0, "a menu selects row \(list.selectedRow)")
      menus.activeContextMenu!.performActionForItem(at: 0)
      hears(" aim-true settings", "library", "\(type)")
    }
    test.click(1)
    hears("", "review", "a click")
    test.click(0)
    hears("", "library", "a click back")

    let rain = test.view("rain")!
    let grip = rain.convert(NSPoint(x: rain.bounds.midX, y: rain.bounds.midY), to: nil)
    let lift = rain.gestureRecognizers.compactMap { $0 as? LinkDrag }.first!
    var number = 0
    func drag(over row: Int) -> (drag: TabDrag, taken: Bool) {
      number += 1
      let drag = TabDrag(window, lift.source(at: grip)!, number)
      drag.draggingLocation = center(row)
      return (drag, list.draggingEntered(drag) == .copy && list.draggingUpdated(drag) == .copy)
    }
    func drop(_ drag: TabDrag) -> Bool {
      list.prepareForDragOperation(drag) && list.performDragOperation(drag)
    }

    let (first, taken) = drag(over: 1)
    expect(taken, "a tab refuses a card")
    hears(" enter", "library", "a card over a tab")
    expect(drop(first), "a tab does not take a card")
    hears(" got-c1-true", "library", "a drop")
    expect(!drop(first), "a card drops twice")
    expect(!drag(over: 0).taken, "a tab without a drop takes a card")

    // Leaving and cancelling drop nothing.
    let away = drag(over: 1).drag
    hears(" enter", "library", "a card over a tab again")
    list.draggingExited(away)
    hears(" leave", "library", "a card that leaves")
    (away.draggingSource as! LinkSource).localTransfer?.end()?.finish()
    expect(!drop(away), "a cancelled drag drops")

    // The next tab takes the place of one that goes away, and takes no card before the drag leaves
    // that place.
    let resting = drag(over: 1).drag
    hears(" enter", "library", "a card that rests")
    test.press("remove")
    expect(list.numberOfRows == 2, "the tab is still there")
    // AppKit asks again and again while a drag rests.
    for _ in 0..<5 {
      RunLoop.main.run(until: Date().addingTimeInterval(0.05))
      expect(list.draggingUpdated(resting).isEmpty, "the next tab takes a card at rest")
    }
    resting.draggingLocation.x += 4
    expect(list.draggingUpdated(resting).isEmpty, "the next tab takes a card in the same place")
    let row = list.rect(ofRow: 1)
    let blank = NSPoint(x: row.midX, y: row.maxY + 20)
    expect(list.bounds.contains(blank) && list.row(at: blank) == -1, "no blank space below Stats")
    resting.draggingLocation = list.convert(blank, to: nil)
    expect(list.draggingUpdated(resting).isEmpty, "a blank space accepts a card")
    resting.draggingLocation = center(1)
    expect(list.draggingUpdated(resting) == .copy, "returning to Stats found no target")
    expect(drop(resting), "Stats refused a card after the pointer returned")
    hears(" got-c1-true", "library", "a drop after leaving the old row")
    let moving = drag(over: 1).drag
    test.press("remove")
    expect(list.numberOfRows == 3, "the tab is not back")
    expect(!drop(moving), "a tab takes a card that was over another")
    // The pointer crosses a row boundary between AppKit's last proposal and release.
    let crossing = drag(over: 1).drag
    hears(" enter", "library", "a card near the edge")
    crossing.draggingLocation = center(2)
    let redirected = drop(crossing)
    expect(!redirected, "a release changes the proposed tab")
    hears(" leave", "library", "a release over an unproposed tab")
    let last = drag(over: 1).drag
    hears(" enter", "library", "a card over the new tab")
    last.draggingLocation = center(2)
    expect(list.draggingUpdated(last) == .copy, "a card that moves on finds no tab")
    hears(" leave", "library", "a card over the next tab")
    expect(drop(last), "the next tab does not take a card that moved")
    hears(" got-c1-true", "library", "a drop on the next tab")

    let manager = FileManager.default
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try! manager.createDirectory(at: folder, withIntermediateDirectories: false)
    defer { try? manager.removeItem(at: folder) }
    let csv = folder.appendingPathComponent("rows.csv")
    try! Data("rows".utf8).write(to: csv)
    let files = FileDrag()
    files.draggingDestinationWindow = window
    files.draggingLocation = center(0)
    defer { files.draggingPasteboard.releaseGlobally() }
    func imports(_ url: URL, _ result: String) {
      files.offer([url])
      expect(list.draggingEntered(files) == .copy, "a tab refuses a file")
      expect(
        list.prepareForDragOperation(files) && list.performDragOperation(files),
        "a tab does not take a file")
      list.draggingEnded(files)
      let limit = Date().addingTimeInterval(5)
      while test.id("log").flatMap({ host.snapshot?.text($0) }) == heard, Date() < limit {
        RunLoop.main.run(until: Date().addingTimeInterval(0.02))
      }
      hears(result, "library", "an import on a tab")
    }
    imports(folder.appendingPathComponent("gone.csv"), " copy-failed")
    imports(csv, " files-1")
    // The end of a drag drops the files that the host read. A reused number shows whether it did.
    files.offer([csv])
    expect(list.draggingEntered(files) == .copy, "a tab refuses a file")
    list.draggingEnded(files)
    let ended = files.draggingSequenceNumber
    files.offer([folder])
    files.draggingSequenceNumber = ended
    expect(list.draggingEntered(files).isEmpty, "the tab list kept the files of an ended drag")
    window.close()
    exit(0)
  }
}
