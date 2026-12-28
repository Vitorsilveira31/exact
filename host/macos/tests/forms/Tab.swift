extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("Missing form") }
    window.layoutIfNeeded()
    _ = window.makeFirstResponder(host)
    guard host.traverseContent(from: host, forward: true),
      let deck = window.firstResponder as? NSPopUpButton
    else { fatalError("Tab skipped the deck picker") }
    precondition(deck.selectedItem?.title == "Japanese › Travel")
  }
}
