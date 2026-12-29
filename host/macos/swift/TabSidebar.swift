import AppKit

@inline(__always) private func macProjectSidebar<T>(_: T, _: NSWindow) -> Bool { false }

/// The tabs of the root `tablist` as the sidebar of a window. The app owns the selection: a click
/// or an arrow key presses the tab, and the list shows the tab that the app publishes.
@MainActor
final class MacTabSidebar: NSSplitViewController, NSOutlineViewDataSource,
  NSOutlineViewDelegate
{
  private struct Tab: Equatable {
    let node: UInt32
    let generation: UInt32
    let title: String
    /// The authored label where it is not the title.
    let spoken: String?
    let symbol: String
    let badge: String
    let flags: UInt32
    let identifier: String?
    var selected: Bool { flags & 1 != 0 }
    var disabled: Bool { flags & 2 != 0 }
    var inert: Bool { flags & 16 != 0 }
  }

  let list = MacTabList()
  private let side: NSSplitViewItem
  unowned let host: SessionView
  private var tabs: [Tab] = []
  /// Whether the sidebar was hidden when the last page with tabs went away.
  private var closed: Bool?
  /// Set once the window has shown a sidebar. A constraint then keeps the page under the toolbar.
  private var tall = false
  private let minimumHeight: CGFloat
  private let (below, behind): (NSLayoutConstraint, NSLayoutConstraint)
  /// The time of the event that proposed the last row.
  private var proposed: TimeInterval? = 0
  private var collapse: NSKeyValueObservation?

  func visibleOutlet(_ scene: Snapshot) -> UInt32? {
    guard !side.isCollapsed, let node = tabs.first?.node,
      let item: ExactSceneTabBarItem = scene.row(node, .tabbaritem),
      let bar: ExactSceneTabBar = scene.row(item.bar, .tabbar), bar.hidden == 0
    else { return nil }
    return bar.outlet
  }

  init(_ page: SessionView, minimumHeight: CGFloat) {
    self.minimumHeight = minimumHeight
    host = page
    let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 200, height: page.frame.height))
    scroll.drawsBackground = false
    scroll.hasVerticalScroller = true
    scroll.autohidesScrollers = true
    scroll.documentView = list
    let (edge, content) = (NSViewController(), NSViewController())
    let body = NSView(frame: page.frame)
    (edge.view, content.view) = (scroll, body)
    body.addSubview(page)
    page.translatesAutoresizingMaskIntoConstraints = false
    below = page.topAnchor.constraint(equalTo: body.safeAreaLayoutGuide.topAnchor)
    behind = page.topAnchor.constraint(equalTo: body.topAnchor)
    NSLayoutConstraint.activate([
      below, page.bottomAnchor.constraint(equalTo: body.bottomAnchor),
      page.leadingAnchor.constraint(equalTo: body.leadingAnchor),
      page.trailingAnchor.constraint(equalTo: body.trailingAnchor),
    ])
    side = NSSplitViewItem(sidebarWithViewController: edge)
    super.init(nibName: nil, bundle: nil)
    let column = NSTableColumn(identifier: .init("tab"))
    list.addTableColumn(column)
    list.outlineTableColumn = column
    list.headerView = nil
    list.style = .sourceList
    list.indentationPerLevel = 0
    (list.dataSource, list.delegate) = (self, self)
    (list.target, list.action) = (self, #selector(choose))
    (side.minimumThickness, side.maximumThickness) = (160, 320)
    side.isCollapsed = true
    addSplitViewItem(side)
    addSplitViewItem(NSSplitViewItem(viewController: content))
    // A hidden list is no stop of the Tab key.
    collapse = side.observe(\.isCollapsed) { [weak page] _, _ in
      MainActor.assumeIsolated {
        guard let page else { return }
        page.keyViewLoopDirty = true
        sampleTabPresentation(page)
      }
    }
  }

  required init?(coder: NSCoder) { nil }

  /// A page without tabs, such as a dialog that hides them, has no sidebar. The next page with
  /// tabs has it as the person left it.
  func sync(_ snapshot: Snapshot) {
    var next: [Tab] = []
    var label = ""
    for id in snapshot.all {
      guard let bar: ExactSceneTabBar = snapshot.row(id, .tabbar), bar.adaptive != 0,
        bar.hidden == 0
      else { continue }
      label = snapshot.name(id)
      let rows: [ExactSceneTabBarItem] = snapshot.children(id).compactMap {
        snapshot.row($0, .tabbaritem)
      }
      next = rows.sorted { $0.ordinal < $1.ordinal }.map { tab($0, snapshot) }
      break
    }
    let old = tabs
    tabs = next
    list.setAccessibilityLabel(label)
    list.inert = IndexSet(next.indices.filter { next[$0].inert })
    list.setAccessibilityElement(!next.allSatisfy(\.inert))
    if !list.isAccessibilityElement(), list.window?.firstResponder === list {
      list.window?.makeFirstResponder(nil)
    }
    host.keyViewLoopDirty = true
    if old.map(\.node) != next.map(\.node) {
      list.reloadData()
    } else {
      let changed = IndexSet(next.indices.filter { old[$0] != next[$0] })
      if !changed.isEmpty { list.reloadData(forRowIndexes: changed, columnIndexes: [0]) }
    }
    if old.isEmpty != next.isEmpty {
      showButton(!next.isEmpty)
      if next.isEmpty {
        closed = side.isCollapsed
        // AppKit saves what the person chose, and not that this page has no tabs.
        splitView.autosaveName = nil
        side.isCollapsed = true
      } else {
        reachTop()
        side.isCollapsed = false
        splitView.autosaveName = saved
        // The saved state can be older than what this window last showed.
        if let closed { side.isCollapsed = closed }
      }
    }
    let selected = next.firstIndex(where: \.selected)
    if selected != (list.selectedRow < 0 ? nil : list.selectedRow) {
      list.selectRowIndexes(selected.map { [$0] } ?? [], byExtendingSelection: false)
    }
  }

  /// The key of the saved width. AppKit brings a width past the limits back into them.
  private var saved: String? {
    if host.isPrimaryWindow { return "ExactSidebar.main" }
    let name = (host.window?.delegate as? MacWindowRegistry)?.windowName(host.sessionId) ?? ""
    return name.isEmpty ? nil : "ExactSidebar." + name
  }

  /// AppKit puts the items of the toolbar beside the divider only over full-size content.
  private func reachTop() {
    guard !tall, let window = host.window else { return }
    tall = true
    let frame = window.frame
    window.styleMask.insert(.fullSizeContentView)
    // An opening window loses the height of its title bar here. A page below it needs that height.
    if below.isActive { window.setContentSize(frame.size) }
    updateMinimum(window)
    window.keepTop(of: frame)
  }

  /// AppKit counts the toolbar as content once the sidebar reaches the title bar.
  private func updateMinimum(_ window: NSWindow) {
    guard tall else { return }
    let inset = below.isActive ? window.frame.height - window.contentLayoutRect.height : 0
    let height = minimumHeight + inset
    guard window.contentMinSize.height != height else { return }
    window.contentMinSize.height = height
    if window.frame.height < window.minSize.height {
      window.setFrame(minimumFrame(window, window.frame), display: false)
    }
  }

  private func minimumFrame(_ window: NSWindow, _ original: NSRect) -> NSRect {
    var frame = original
    frame.origin.y = frame.maxY - window.minSize.height
    frame.size.height = window.minSize.height
    return frame
  }

  override func viewDidLayout() {
    super.viewDidLayout()
    if let window = view.window { updateMinimum(window) }
  }

  /// Places the page, and answers whether the window keeps its full-size content.
  func fit(_ window: NSWindow, cover: Bool) -> Bool {
    (cover ? below : behind).isActive = false
    (cover ? behind : below).isActive = true
    if tall { window.titlebarAppearsTransparent = cover || window.reservesWindowButtons }
    updateMinimum(window)
    return tall
  }

  private static let items: [NSToolbarItem.Identifier] = [
    .toggleSidebar, .sidebarTrackingSeparator,
  ]
  var toolbarItems: [NSToolbarItem.Identifier]? { tabs.isEmpty ? nil : Self.items }

  private func showButton(_ shown: Bool) {
    guard let window = host.window else { return }
    let owner = MacToolbarHost.of(host)
    let projected = macProjectSidebar(owner, window)
    if !projected {
      for (index, item) in Self.items.enumerated() {
        if shown {
          owner.toolbar.insertItem(withItemIdentifier: item, at: index)
        } else {
          owner.toolbar.removeItem(at: 0)
        }
      }
    }
    let atMinimum = window.frame.height == window.minSize.height
    // An empty customized toolbar must still offer the palette.
    let visible = !owner.toolbar.items.isEmpty || (projected && !owner.items.isEmpty)
    showMacToolbar(window, owner.toolbar, visible) { before in
      updateMinimum(window)
      if atMinimum { before = minimumFrame(window, before) }
    }
  }

  private func icon(_ name: String) -> NSImage? {
    guard name.hasPrefix("assets/") else {
      return macTemplateIcon(name, 16)
        ?? NSImage(systemSymbolName: name, accessibilityDescription: nil)
    }
    guard
      let image = Bundle.main.resourceURL.flatMap({
        NSImage(contentsOf: $0.appendingPathComponent(name))
      }), image.size.width > 0, image.size.height > 0
    else { return nil }
    let fit = 16 / max(image.size.width, image.size.height)
    image.size = NSSize(width: image.size.width * fit, height: image.size.height * fit)
    image.isTemplate = true
    return image
  }

  private func tab(_ row: ExactSceneTabBarItem, _ snapshot: Snapshot) -> Tab {
    let (title, symbol, badge) = decodeLenPrefixed3(snapshot.sideText(row.node, .tabbaritem))
    let authored: ExactSceneLabel? = snapshot.row(row.node, .label)
    let label = authored == nil ? "" : snapshot.name(row.node)
    return Tab(
      node: row.node, generation: snapshot.node(row.node)?.generation ?? 0, title: title,
      spoken: label.isEmpty || label == title ? nil : label, symbol: symbol, badge: badge,
      flags: row.flags, identifier: host.testIds[row.node])
  }

  // A click on the shown tab proposes no row. It presses the tab here, which returns the tab to
  // its first screen. AppKit sends the action after any other click too.
  @objc private func choose() {
    if NSApp.currentEvent?.timestamp != proposed, tabs.indices.contains(list.clickedRow) {
      press(tabs[list.clickedRow])
    }
  }

  /// The tab under a point in the window, the frame of its row in the list, and the point in it.
  func target(at point: NSPoint) -> (
    node: UInt32, generation: UInt32, row: NSRect, offset: NSPoint
  )? {
    let place = list.convert(point, from: nil)
    let row = list.row(at: place)
    guard list.visibleRect.contains(place), tabs.indices.contains(row) else { return nil }
    let (tab, frame) = (tabs[row], list.rect(ofRow: row))
    return (
      tab.node, tab.generation, frame, NSPoint(x: place.x - frame.minX, y: place.y - frame.minY)
    )
  }

  private func press(_ tab: Tab) {
    guard !tab.disabled, host.snapshot?.node(tab.node)?.generation == tab.generation else { return }
    _ = host.performAccessiblePress(tab.node)
  }

  override func validateUserInterfaceItem(_ item: NSValidatedUserInterfaceItem) -> Bool {
    guard item.action == #selector(toggleSidebar) else {
      return super.validateUserInterfaceItem(item)
    }
    (item as? NSMenuItem)?.title = macMenuTitle(side.isCollapsed ? "Show Sidebar" : "Hide Sidebar")
    return !tabs.isEmpty
  }

  func outlineView(_ list: NSOutlineView, numberOfChildrenOfItem item: Any?) -> Int {
    item == nil ? tabs.count : 0
  }

  func outlineView(_ list: NSOutlineView, child index: Int, ofItem item: Any?) -> Any {
    NSNumber(value: tabs[index].node)
  }

  func outlineView(_ list: NSOutlineView, isItemExpandable item: Any) -> Bool { false }

  /// The press runs after AppKit has finished with the event, because it can change the rows. While
  /// the button is down the choice can still change, and `choose` presses at the end.
  func outlineView(
    _ list: NSOutlineView, selectionIndexesForProposedSelection rows: IndexSet
  ) -> IndexSet {
    let event = NSApp.currentEvent
    if event?.type != .leftMouseDown, event?.type != .leftMouseDragged, var row = rows.first,
      row != list.selectedRow
    {
      proposed = event?.timestamp
      let step = row > list.selectedRow ? 1 : -1
      // An arrow key passes a disabled tab and an inert one.
      while event?.type == .keyDown, tabs.indices.contains(row),
        tabs[row].disabled || tabs[row].inert
      { row += step }
      if tabs.indices.contains(row) {
        let tab = tabs[row]
        DispatchQueue.main.async { [weak self] in self?.press(tab) }
      }
    }
    return list.selectedRowIndexes
  }

  func outlineView(_ list: NSOutlineView, viewFor column: NSTableColumn?, item: Any) -> NSView? {
    guard let tab = tabs.first(where: { $0.node == (item as? NSNumber)?.uint32Value })
    else { return nil }
    let cell = NSTableCellView()
    let (title, badge) = (
      NSTextField(labelWithString: tab.title), NSTextField(labelWithString: tab.badge)
    )
    title.lineBreakMode = .byTruncatingTail
    title.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
    badge.textColor = .secondaryLabelColor
    let image = icon(tab.symbol).map { NSImageView(image: $0) }
    let row = NSStackView(views: (image.map { [$0] } ?? []) + [title, badge])
    row.setHuggingPriority(.defaultLow, for: .horizontal)
    title.setContentHuggingPriority(.defaultLow, for: .horizontal)
    (row.spacing, badge.isHidden) = (6, tab.badge.isEmpty)
    row.frame = cell.bounds
    row.autoresizingMask = [.width, .height]
    cell.addSubview(row)
    (cell.textField, cell.imageView) = (title, image)
    // The symbol stands beside its name.
    image?.cell?.setAccessibilityElement(false)
    if tab.disabled {
      title.textColor = .disabledControlTextColor
      image?.contentTintColor = .disabledControlTextColor
    }
    if let spoken = tab.spoken {
      cell.setAccessibilityLabel(spoken)
      title.cell?.setAccessibilityElement(false)
    }
    cell.setAccessibilityIdentifier(tab.identifier)
    return cell
  }
}

final class MacTabList: NSOutlineView {
  /// The rows that accessibility leaves out. AppKit has no such setting for a row.
  var inert = IndexSet()

  // AppKit reads rows through the attributes, and children through both interfaces.
  override func accessibilityAttributeValue(_ name: NSAccessibility.Attribute) -> Any? {
    let value = super.accessibilityAttributeValue(name)
    guard !inert.isEmpty, [.children, .rows, .visibleRows, .selectedRows].contains(name),
      let elements = value as? NSArray,
      let rows = super.accessibilityAttributeValue(.rows) as? NSArray
    else { return value }
    if inert.count == numberOfRows { return [] }
    let hidden = NSSet(array: inert.filter { $0 < rows.count }.map { rows[$0] })
    return elements.filter { !hidden.contains($0) }
  }

  override func accessibilityChildren() -> [Any]? {
    inert.isEmpty
      ? super.accessibilityChildren() : accessibilityAttributeValue(.children) as? [Any]
  }

  /// An outline view passes the Tab key on, and nothing behind it moves the focus.
  override func keyDown(with event: NSEvent) {
    guard event.keyCode == 48,
      event.modifierFlags.isDisjoint(with: [.command, .control, .option])
    else { return super.keyDown(with: event) }
    if event.modifierFlags.contains(.shift) {
      window?.selectKeyView(preceding: self)
    } else {
      window?.selectKeyView(following: self)
    }
  }
}

@MainActor func placeMacPage(_ window: ExactWindow, _ page: SessionView) {
  let frame = window.frame
  let sidebar = MacTabSidebar(page, minimumHeight: window.contentMinSize.height)
  sidebar.view.frame = page.frame
  window.contentViewController = sidebar
  // A new content controller gives the window its own size.
  window.setFrame(frame, display: false)
}

@MainActor func pageBesideSidebar(_ window: NSWindow) -> SessionView? {
  (window.contentViewController as? MacTabSidebar)?.host
}

/// Whether a window with a sidebar keeps its full-size content when the page leaves the title bar.
@MainActor func keepsMacTitleBar(_ window: NSWindow, _ cover: Bool) -> Bool {
  (window.contentViewController as? MacTabSidebar)?.fit(window, cover: cover) ?? false
}

@MainActor func macPageBeside(_ window: NSWindow) -> NSView? { pageBesideSidebar(window) }

/// The toolbar items before those of the page, which begin at the divider of the sidebar.
func macSidebarItems(_ owner: MacToolbarHost) -> [NSToolbarItem.Identifier]? {
  MainActor.assumeIsolated {
    guard let host = owner.host, host.toolbarHostStorage === owner else { return nil }
    return (host.window?.contentViewController as? MacTabSidebar)?.toolbarItems
  }
}

/// AppKit makes the button by itself, but asks for the separator when it is inserted.
func macSidebarDivider(_ owner: MacToolbarHost, _ id: NSToolbarItem.Identifier) -> NSToolbarItem? {
  MainActor.assumeIsolated {
    guard id == .sidebarTrackingSeparator,
      let sidebar = owner.host?.window?.contentViewController as? MacTabSidebar
    else { return nil }
    return NSTrackingSeparatorToolbarItem(
      identifier: id, splitView: sidebar.splitView, dividerIndex: 0)
  }
}

@inline(__always) private func sampleTabPresentation<T: NSView>(_: T) {}

@MainActor func updateMacSidebar(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision) {
  sampleTabPresentation(host)
  let (bar, label) = (SceneTable.tabbar.rawValue, SceneTable.label.rawValue)
  let isTab = { (id: UInt32) in
    (snapshot.row(id, .tabbaritem) as ExactSceneTabBarItem?) != nil
  }
  guard
    revision.header.whole != 0 || !revision.tab_bars.isEmpty || !revision.tab_bar_items.isEmpty
      || revision.labels.contains(where: { isTab($0.node) })
      || revision.removals.contains(where: {
        $0.table == bar || $0.table == label && isTab(UInt32(truncatingIfNeeded: $0.key))
      })
  else { return }
  (host.window?.contentViewController as? MacTabSidebar)?.sync(snapshot)
}

/// Whether the sidebar shows this tab. Its row in the page is covered and has no size.
func macSidebarTab(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  guard let tab: ExactSceneTabBarItem = snapshot.row(id, .tabbaritem),
    let bar: ExactSceneTabBar = snapshot.row(tab.bar, .tabbar)
  else { return false }
  return bar.adaptive != 0 && bar.hidden == 0
}

@MainActor func appendMacSidebar(_ host: SessionView, _ stops: inout [NSView], in window: NSWindow)
{
  guard let sidebar = window.contentViewController as? MacTabSidebar,
    !sidebar.splitViewItems[0].isCollapsed, sidebar.list.isAccessibilityElement()
  else { return }
  stops.append(sidebar.list)
}
