extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    let main = PaneChecks(window: window, host: host)
    let view = PaneMenu(window)
    view.front(main)
    expect(main.id("open") != nil, "no library")
    main.press("open")
    main.shows(library: true, "the article opens")

    // The menu has nothing to hide in the other tab, whatever the first tab shows.
    func notes(_ what: String, line: Int = #line) {
      main.press("tab-notes")
      expect(
        main.span("notes") == [0, host.bounds.width] && main.span("library") == nil
          && view.command() == "Hide Sidebar, disabled",
        "\(what): notes \(String(describing: main.span("notes"))), \(view.command())", line: line)
      main.shortcut()
      main.press("tab-library")
    }
    notes("beside a shown library")
    main.shows(library: true, "the shortcut left the library of the other tab alone")
    expect(view.command() == "Hide Sidebar", view.command())
    view.choose()
    main.shows(library: false, "the menu hides the library")
    notes("beside a hidden library")
    main.shows(library: false, "the library stays hidden")
    expect(view.command() == "Show Sidebar", view.command())
    main.shortcut()
    main.shows(library: true, "the shortcut shows it again")
    exit(0)
  }
}
