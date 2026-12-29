import AppKit

extension MacToolbarHost.ItemSpec {
  var isCommand: Bool { identifier.hasPrefix("exact.command.") }
}

final class MacSavedToolbar: NSToolbar {
  var defaults: [NSToolbarItem.Identifier] = []
}

func macCommandDefaults(_ owner: MacToolbarHost, _ bar: NSToolbar) -> [NSToolbarItem.Identifier]? {
  if let saved = bar as? MacSavedToolbar { return saved.defaults }
  guard owner.toolbar.allowsUserCustomization else { return nil }
  return owner.items.filter(\.isCommand).map { NSToolbarItem.Identifier($0.identifier) }
}

@MainActor func macCommandItem(
  _ owner: MacToolbarHost, _ bar: NSToolbar, _ id: NSToolbarItem.Identifier
) -> NSToolbarItem? {
  guard id.rawValue.hasPrefix("exact.command.") else { return nil }
  let item = NSToolbarItem(itemIdentifier: id)
  if let spec = owner.items.first(where: { $0.identifier == id.rawValue }) {
    updateCommand(item, owner, spec)
  } else {
    // AppKit mirrors edits by index. Keep a hidden command's place in the
    // detached toolbar when another window moves it.
    guard let saved = bar as? MacSavedToolbar, saved.defaults.contains(id) else { return nil }
    item.isEnabled = false
  }
  return item
}

private func updateCommand(
  _ item: NSToolbarItem, _ owner: MacToolbarHost, _ spec: MacToolbarHost.ItemSpec
) {
  item.label = spec.title
  item.paletteLabel = spec.title
  item.toolTip = spec.toolTip ?? spec.title
  item.tag = Int(spec.nodeId)
  item.autovalidates = false
  item.isEnabled = spec.enabled
  if item.view != nil {
    item.view = nil
    item.menuFormRepresentation = nil
  }
  MainActor.assumeIsolated {
    macApplyPriority(item, spec.flags)
    owner.configureAction(item, spec, spoken: spec.detail)
  }
}

// Register the delegate only once the whole command set is available for restoration.
func macReconcileCommands(_ owner: MacToolbarHost, _ previous: [MacToolbarHost.ItemSpec]) -> Bool {
  let bar = owner.toolbar
  let commands = owner.items.filter(\.isCommand)
  guard bar.allowsUserCustomization || !commands.isEmpty else { return false }
  if let bar = bar as? MacSavedToolbar, bar.delegate == nil {
    if bar.defaults.isEmpty {
      bar.defaults = commands.map { NSToolbarItem.Identifier($0.identifier) }
    }
    bar.allowsUserCustomization = true
    bar.delegate = owner
    bar.autosavesConfiguration = true
  }
  let page = bar as? MacPageToolbar
  for item in bar.items + (page?.saved.items ?? []) {
    if let spec = commands.first(where: { $0.identifier == item.itemIdentifier.rawValue }),
      !previous.contains(spec)
    {
      updateCommand(item, owner, spec)
    }
  }
  return true
}

// AppKit mirrors insertions and removals by index across toolbars with one identifier.
// Keep that toolbar for the saved commands. A window with page controls presents its
// own toolbar so adding Back here cannot remove a command in another window.
private final class MacPageToolbar: NSToolbar {
  let saved: NSToolbar
  private var applying = false
  private var pending = false
  private var presented: [MacToolbarHost.ItemSpec] = []
  private var observations: [NSKeyValueObservation] = []

  init(_ owner: MacToolbarHost) {
    saved = owner.toolbar
    super.init(identifier: UUID().uuidString)
    allowsUserCustomization = true
    delegate = owner
    displayMode = saved.displayMode
  }

  func connect() {
    for bar in [saved, self] {
      observations.append(
        bar.observe(\.displayMode) { [weak self] source, _ in
          guard let self else { return }
          let destination = source === self ? self.saved : self
          if destination.displayMode != source.displayMode {
            destination.displayMode = source.displayMode
          }
        })
      for name in [NSToolbar.willAddItemNotification, NSToolbar.didRemoveItemNotification] {
        NotificationCenter.default.addObserver(
          self, selector: #selector(changed(_:)), name: name, object: bar)
      }
    }
  }

  @objc private func changed(_ note: Notification) {
    guard !applying, !pending, let from = note.object as? NSToolbar else { return }
    pending = true
    // willAdd precedes insertion. Read the completed drag, including both halves of a move.
    DispatchQueue.main.async { [weak self] in
      guard let self, let owner = self.delegate as? MacToolbarHost else { return }
      self.pending = false
      if from === self { self.saveEdit() }
      self.project(owner)
      if let host = owner.host, let window = host.window, window.toolbar === self,
        let scene = host.snapshot
      {
        installHeaderDefault(window, self, scene)
      }
    }
  }

  // A page can temporarily hide a command. An edit only rearranges the
  // commands offered when the person made it.
  private func saveEdit() {
    applying = true
    defer { applying = false }
    var ids = items.map(\.itemIdentifier).filter { $0.rawValue.hasPrefix("exact.command.") }
    for (index, item) in saved.items.enumerated()
    where !presented.contains(where: { $0.identifier == item.itemIdentifier.rawValue }) {
      ids.insert(item.itemIdentifier, at: min(index, ids.count))
    }
    reconcile(saved, ids)
  }

  func project(_ owner: MacToolbarHost) {
    // The queued edit calls this again with the latest page and command state.
    guard !applying, !pending else { return }
    applying = true
    defer { applying = false }
    for spec in owner.items where !spec.isCommand && !presented.contains(spec) {
      if let index = items.firstIndex(where: { $0.itemIdentifier.rawValue == spec.identifier }) {
        removeItem(at: index)
      }
    }
    presented = owner.items
    let start = macSidebarItems(owner) ?? []
    let back = owner.showBackButton ? [MacToolbarHost.backId] : []
    let commands = saved.items.map(\.itemIdentifier).filter { id in
      presented.contains { $0.isCommand && $0.identifier == id.rawValue }
    }
    let page = owner.identifiers.filter { !$0.rawValue.hasPrefix("exact.command.") }
    reconcile(self, start + back + commands + page)
    centeredItemIdentifiers = Set(owner.segments.map(\.itemIdentifier))
  }

  private func reconcile(_ target: NSToolbar, _ ids: [NSToolbarItem.Identifier]) {
    for (index, item) in target.items.enumerated().reversed()
    where !ids.contains(item.itemIdentifier) {
      target.removeItem(at: index)
    }
    for (index, id) in ids.enumerated() {
      if let old = target.items.firstIndex(where: { $0.itemIdentifier == id }) {
        if old == index { continue }
        target.removeItem(at: old)
      }
      target.insertItem(withItemIdentifier: id, at: index)
    }
  }
}

extension MacToolbarHost {
  func toolbarImmovableItemIdentifiers(_ toolbar: NSToolbar) -> Set<NSToolbarItem.Identifier> {
    Set(toolbar.items.map(\.itemIdentifier).filter { !$0.rawValue.hasPrefix("exact.command.") })
  }

  var savedToolbar: NSToolbar { (toolbar as? MacPageToolbar)?.saved ?? toolbar }

  @MainActor func projectPage(_ window: NSWindow) {
    guard toolbar.allowsUserCustomization else { return }
    if let page = toolbar as? MacPageToolbar {
      page.project(self)
    } else if showBackButton || searchItem != nil || !segments.isEmpty
      || macSidebarItems(self) != nil
      || items.contains(where: { !$0.isCommand })
      || (toolbar as? MacSavedToolbar)?.defaults.count != items.count
    {
      let page = MacPageToolbar(self)
      toolbar = page
      if window.toolbar === page.saved { showMacToolbar(window, page, true) }
      page.project(self)
      page.connect()
    }
  }
}

@MainActor func macProjectSidebar(_ owner: MacToolbarHost, _ window: NSWindow) -> Bool {
  guard owner.toolbar.allowsUserCustomization else { return false }
  // A tracking separator needs a window when AppKit registers it.
  if window.toolbar == nil && macSidebarItems(owner) != nil {
    showMacToolbar(window, owner.toolbar, true)
  }
  owner.projectPage(window)
  return true
}
