extension ExactMacAppDelegate {
  /// The first launch leaves a width in each window. The next one finds them.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView,
      let sidebar = window.contentViewController as? MacTabSidebar,
      let windows = windowRegistryStorage as? MacWindowRegistry
    else { fatalError("missing window or sidebar") }
    func placement(_ test: SidebarChecks) -> String? {
      test.id("placement-library").flatMap { test.host.snapshot?.text($0) }
    }
    let again = CommandLine.arguments.contains("again")
    let main = SidebarChecks(window: window, host: host, sidebar: sidebar)
    window.orderFrontRegardless()

    func notes(_ name: String = "notes") -> SidebarChecks {
      main.press("\(name)-library")
      let find = { windows.findWindow(sessionId: 0, targetId: "exact:window:\(name)") }
      expect(find()?.sessionView?.testIds.isEmpty == false, "no second window")
      let window = find()!
      let sidebar = window.contentViewController as! MacTabSidebar
      window.orderFrontRegardless()
      let page = window.sessionView!
      let second = SidebarChecks(window: window, host: page, sidebar: sidebar)
      let commands = [NSToolbarItem.Identifier("exact.command.add")]
      if name == "later" {
        expect(second.items == commands, "unexpected starting items \(second.items)")
        second.press("show-library")
        expect(
          second.items == [.toggleSidebar, .sidebarTrackingSeparator],
          "the sidebar lost its toolbar when the page hid Add")
        second.press("show-library")
      }
      expect(sidebar.list.numberOfRows == 2, "the second window has no tabs")
      expect(
        second.items == [.toggleSidebar, .sidebarTrackingSeparator] + commands,
        "missing sidebar items")
      for view in [host, page] {
        let saved = MacToolbarHost.of(view).savedToolbar
        expect(
          saved.items.map(\.itemIdentifier) == commands,
          "sidebar leaked into window commands \(saved.items)")
      }
      expect(
        page.bounds.height == host.bounds.height,
        "the second page opens at \(page.bounds.height) of \(host.bounds.height)")
      expect(
        window.frame.width == self.window?.frame.width,
        "the second window is \(window.frame.width) wide")
      return second
    }
    /// AppKit saves the sidebar a moment after it has moved.
    func saving(line: Int = #line, _ change: () -> Void) {
      var saved = false
      let observer = NotificationCenter.default.addObserver(
        forName: UserDefaults.didChangeNotification, object: nil, queue: nil
      ) { _ in saved = true }
      change()
      expect(saved, "nothing was saved", line: line)
      NotificationCenter.default.removeObserver(observer)
    }
    func move(_ test: SidebarChecks, _ width: CGFloat, line: Int = #line) {
      saving(line: line) { test.sidebar.splitView.setPosition(width, ofDividerAt: 0) }
      expect(test.edge == width, "the divider is at \(test.edge)", line: line)
    }
    func finish() {
      let defaults = UserDefaults.standard
      if again { defaults.removePersistentDomain(forName: Bundle.main.bundleIdentifier!) }
      defaults.synchronize()
      exit(0)
    }

    if again {
      expect(main.edge == 280, "the main window came back at \(main.edge)")
      let second = notes()
      expect(second.edge == 320, "a saved width past the limit gave \(second.edge)")
      finish()
    }
    expect(main.edge >= 160 && main.edge != 280, "the page starts at \(main.edge)")
    let title = main.id("title-library").flatMap { host.snapshot?.node($0)?.height } ?? -1
    expect(title == 0, "the title bar covers \(title) points of a page below it")
    expect(placement(main) == "sidebar flat", "expected a sidebar without groups")
    move(main, 280)
    main.toggle()
    expect(main.edge == 0, "the page starts at \(main.edge)")
    expect(placement(main) == "none absent", "collapsed sidebar kept its readings")
    main.toggle()
    expect(main.edge == 280, "the sidebar came back at \(main.edge)")
    expect(placement(main) == "sidebar flat", "sidebar readings did not return")

    // The items of the page are beside the sidebar, and Back is the first of them.
    let bar: [NSToolbarItem.Identifier] = [.toggleSidebar, .sidebarTrackingSeparator]
    func beside(_ count: Int, line: Int = #line) {
      expect(
        main.items.starts(with: bar) && main.items.count == bar.count + count,
        "\(main.items)", line: line)
      func placed() -> Bool {
        let places = main.buttons().map(\.x)
        return places.count == count + 1 && places[0] < main.edge
          && places.dropFirst().allSatisfy { $0 >= main.edge }
      }
      expect(
        placed(), "buttons at \(main.buttons().map(\.x)) beside \(main.edge)", line: line)
    }
    beside(1)
    let toolbar = window.toolbar!
    let owner = MacToolbarHost.of(host)
    let add = NSToolbarItem.Identifier("exact.command.add")
    toolbar.removeItem(at: main.items.firstIndex(of: add)!)
    expect(owner.savedToolbar.items.isEmpty, "Add was not removed")
    main.press("show-library")
    expect(placement(main) == "none absent" && main.items.isEmpty, "the sidebar stayed visible")
    expect(window.toolbar === toolbar, "the empty toolbar cannot be customized")
    toolbar.insertItem(withItemIdentifier: add, at: 0)
    expect(owner.savedToolbar.items.map(\.itemIdentifier) == [add], "Add was not restored")
    main.press("show-library")
    beside(1)
    let button = window.toolbar!.items[0]
    main.press("card-library")
    expect(main.shows("card"), "no card")
    beside(2)
    expect(window.toolbar!.items[0] === button, "the page replaced the button of the sidebar")
    expect(main.items[2].rawValue == "exact.nav.back", "\(main.items)")
    _ = main.buttons()[1].view.accessibilityPerformPress()
    expect(main.shows("library"), "Back does nothing")
    beside(1)

    // A page without tabs keeps its own items, and the width waits.
    main.press("focus-library")
    expect(placement(main) == "none absent", "hidden owner kept its placement")
    expect(main.shows("focus") && main.edge == 0, "the page starts at \(main.edge)")
    expect(
      main.items.count == 2 && main.items[0].rawValue == "exact.nav.back", "\(main.items)")
    _ = host.performNavigationBack()
    expect(main.shows("library") && main.edge == 280, "the page starts at \(main.edge)")
    beside(1)

    // Another window has a width of its own, also when it closes with a hidden sidebar.
    notes("later").window.close()
    var second = notes()
    expect(second.edge != 280, "the second window took the width of the first")
    move(second, 240)
    saving { second.toggle() }
    expect(
      placement(second) == "none absent" && placement(main) == "sidebar flat",
      "windows shared a placement")
    second.window.close()
    second = notes()
    expect(second.edge == 0, "the hidden sidebar came back at \(second.edge)")
    saving { second.toggle() }
    expect(second.edge == 240, "the second window came back at \(second.edge)")
    second.sidebar.splitViewItems[0].maximumThickness = 500
    move(second, 450)
    second.window.close()

    // The app quits on the page without tabs. The next launch shows the sidebar all the same.
    main.press("focus-library")
    expect(main.shows("focus") && main.edge == 0, "the page starts at \(main.edge)")
    finish()
  }
}
