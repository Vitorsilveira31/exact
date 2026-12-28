extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, let bar = NSApp.mainMenu else {
      fatalError("missing app")
    }
    window.becomeKey()
    let arguments = UserDefaults.standard
    let shown = arguments.string(forKey: "Shown")!
    let (title, copy, mark) = shown == "ja" ? ("編集", "コピー", "既読") : ("Edit", "Copy", "Mark")
    func node(_ name: String) -> UInt32 { host.testIds.first { $0.value == name }!.key }
    guard host.snapshot!.text(node("shown")) == mark else {
      fatalError("the page is not in \(shown): \(host.snapshot!.text(node("shown")))")
    }
    let menus = bar.items.compactMap(\.submenu)
    let edits = menus.filter { menu in
      menu.items.contains { $0.action == #selector(NSText.copy(_:)) }
    }
    guard edits.count == 1, let edit = edits.first, edit.title == title,
      edit.items.contains(where: { $0.title == copy }),
      menus.count == 3, let item = edit.item(withTitle: mark)
    else { fatalError("menus in \(shown): \(menus.map { [$0.title] + $0.items.map(\.title) })") }
    precondition(NSApp.sendAction(item.action!, to: item.target, from: item))
    guard Bundle.main.localizations.sorted() == ["en", "ja"] else {
      fatalError("the bundle declares \(Bundle.main.localizations)")
    }
    let step = arguments.string(forKey: "Step")!
    if step.isEmpty { return }
    if step == "malformed" {
      arguments.set(#""en--GB""#, forKey: "exact.app.org.example.languages.state.#locale")
      CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication)
      return
    }
    precondition(host.performAccessiblePress(node(step)))
    guard host.snapshot!.text(node("shown")) == "Mark", edit.title == title else {
      fatalError("a choice changed the menus of an open app")
    }
    CFPreferencesAppSynchronize(kCFPreferencesCurrentApplication)
  }
}
