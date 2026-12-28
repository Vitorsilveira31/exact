extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("missing window or wrong owner")
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func settle(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("waiting for \(label)") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    func press(_ name: String) {
      guard host.performAccessiblePress(find(name)!) else { fatalError("no press on \(name)") }
    }
    settle("the page") { find("kept") != nil }
    // The app runs in the background, where it would show no alert.
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    if !window.isKeyWindow { window.becomeKey() }

    func open(_ name: String) -> NSAlert {
      press("ask-\(name)")
      func alert() -> NSAlert? {
        dialogs.openAlerts[find(name)!]?.alert
      }
      // AppKit gives a window that is not on the screen no `attachedSheet`.
      settle("the alert \(name)") { alert()?.window.sheetParent === window }
      return alert()!
    }
    func close(_ alert: NSAlert, _ button: Int, kept: Int) {
      alert.buttons[button].performClick(nil)
      settle("\(kept) answers") {
        dialogs.openAlerts.isEmpty && host.snapshot?.text(find("kept")!) == "\(kept)"
      }
    }
    let appIcon = NSAlert().icon!.tiffRepresentation!
    func showsApp(_ alert: NSAlert) -> Bool { alert.icon!.tiffRepresentation == appIcon }
    /// The view in which AppKit draws the icon.
    func slot(_ alert: NSAlert) -> NSImageView? {
      var views: [NSView] = [alert.window.contentView!]
      while let view = views.popLast() {
        if let slot = view as? NSImageView, slot.image === alert.icon { return slot }
        views += view.subviews
      }
      return nil
    }

    let replace = open("replace")
    settle("the cover") { !showsApp(replace) }
    guard let cover = replace.icon, cover.accessibilityDescription == "Second edition",
      cover.size == NSSize(width: 64, height: 32), let place = slot(replace),
      place.imageScaling != .scaleAxesIndependently || cover.size.width == cover.size.height
    else { fatalError("the cover is \(replace.icon!) in \(String(describing: slot(replace)))") }
    guard replace.buttons.map(\.title) == ["Replace", "Cancel"] else {
      fatalError("the buttons are \(replace.buttons.map(\.title))")
    }
    let keys = replace.buttons.map(\.keyEquivalent)
    // Its file is read after the alert opened, so no revision brings it.
    press("change")
    let front = replace.icon.tiffRepresentation
    settle("the back") { !showsApp(replace) && replace.icon.tiffRepresentation != front }
    press("change")
    settle("the cover again") { replace.icon.tiffRepresentation == front }
    close(replace, 0, kept: 1)

    let rename = open("rename")
    guard showsApp(rename) else { fatalError("the next alert kept the cover") }
    guard rename.buttons.map(\.keyEquivalent) == keys else { fatalError("the cover took a key") }
    close(rename, 1, kept: 1)

    // The picture follows the state while the alert is open.
    let erase = open("erase")
    guard !showsApp(erase), !erase.icon.isTemplate, slot(erase) != nil else {
      fatalError("no symbol in the alert")
    }
    let symbol = erase.icon
    press("keep")
    settle("the other state") { host.snapshot?.text(find("kept")!) == "2" }
    guard erase.icon === symbol else { fatalError("another state drew the symbol again") }
    press("change")
    settle("the app's icon") { showsApp(erase) }
    press("change")
    settle("the symbol") { !showsApp(erase) }
    close(erase, 0, kept: 3)
    close(open("replace"), 1, kept: 3)
  }
}
