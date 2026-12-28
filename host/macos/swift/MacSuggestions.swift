import AppKit

@MainActor func watchMacChoices(_ field: some MacSingleLine) {
  if let list = MacSuggestions.attached(to: field) {
    list.refresh()
  } else if let scene = field.host?.snapshot, !suggestion(scene, field.nodeId).isEmpty,
    let node = scene.node(field.nodeId)
  {
    MacSuggestions(field, node.generation).refresh()
  }
}

@MainActor func stopMacChoices(_ field: some MacSingleLine) {
  MacSuggestions.attached(to: field)?.stop()
}

@MainActor func handleMacChoice(_ field: some MacTextDraft, _ command: Selector) -> Bool {
  MacSuggestions.attached(to: field)?.handle(command) == true
}

// A nonactivating child keeps AppKit's shared field editor in the parent window.
final class MacSuggestions: NSTableView, NSTableViewDataSource, NSTableViewDelegate {
  private static let key = unsafeBitCast(MacSuggestions.self, to: UnsafeRawPointer.self)
  private weak var field: (any MacSingleLine)?
  private let generation: UInt32
  private(set) var observer: CFRunLoopObserver?
  private var panel: NSPanel?
  private var revision: UInt64?
  private var draft = ""
  private var dismissed: String?
  private(set) var rows = [FieldSuggestion]()
  private(set) var highlight: Int?

  static func attached(to field: AnyObject) -> MacSuggestions? {
    objc_getAssociatedObject(field, key) as? MacSuggestions
  }

  init(_ field: any MacSingleLine, _ generation: UInt32) {
    self.field = field
    self.generation = generation
    super.init(frame: .zero)
    objc_setAssociatedObject(field, Self.key, self, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    style = .plain
    headerView = nil
    backgroundColor = .clear
    rowHeight = 40
    intercellSpacing = .zero
    addTableColumn(NSTableColumn(identifier: .init("option")))
    delegate = self
    dataSource = self
    // Toolbar expansion, marked text and a new snapshot can all arrive without an edit.
    observer = CFRunLoopObserverCreateWithHandler(
      nil, CFRunLoopActivity.beforeWaiting.rawValue,
      true, 0
    ) { [weak self] observer, _ in
      guard let self else { return CFRunLoopObserverInvalidate(observer) }
      self.refresh()
    }
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
  }

  required init?(coder: NSCoder) { fatalError() }
  override var acceptsFirstResponder: Bool { false }
  override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

  isolated deinit { observer.map(CFRunLoopObserverInvalidate) }

  func stop() {
    observer.map(CFRunLoopObserverInvalidate)
    observer = nil
    hideList()
    if let field {
      objc_setAssociatedObject(field, Self.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  private func hideList() {
    if let panel {
      panel.parent?.removeChildWindow(panel)
      panel.orderOut(nil)
      panel.contentView = nil
      self.panel = nil
    }
    rows = []
    highlight = nil
    revision = nil
  }

  func refresh() {
    guard let field, let parent = field.window, let editor = field.activeEditor,
      let host = field.host, host.mounts(field), let scene = host.snapshot,
      scene.node(field.nodeId)?.generation == generation, field.isEditable, field.isEnabled
    else { return stop() }
    guard !editor.hasMarkedText(), dismissed != editor.string else {
      if panel != nil { hideList() }
      return
    }
    dismissed = nil
    if revision != scene.header.revision || editor.string != draft {
      let old = draft == editor.string ? highlight.map { rows[$0] } : nil
      draft = editor.string
      revision = scene.header.revision
      let next = scene.choices(for: field.nodeId, draft: draft, includingDisabled: true)
      if next != rows || old == nil && highlight != nil {
        rows = next
        highlight = old.flatMap { next.firstIndex(of: $0) }
        reloadData()
        showHighlight()
        switch rows.count {
        case 0: announce("No suggestions")
        case 1: announce("1 suggestion")
        default: announce("\(rows.count) suggestions")
        }
      }
    }
    guard !rows.isEmpty else {
      if panel != nil { hideList() }
      return
    }
    let rect = parent.convertToScreen(field.convert(field.bounds, to: nil))
    let bounds = parent.screen?.visibleFrame ?? parent.frame
    let width = min(bounds.width, max(220, rect.width))
    let height = CGFloat(min(6, rows.count)) * rowHeight + 8
    let x = max(bounds.minX, min(rect.minX, bounds.maxX - width))
    let y = rect.minY - height - 3
    let frame = NSRect(x: x, y: y < bounds.minY ? rect.maxY + 3 : y, width: width, height: height)
    if panel == nil {
      let child = NSPanel(
        contentRect: frame, styleMask: [.borderless, .nonactivatingPanel],
        backing: .buffered, defer: false)
      child.isOpaque = false
      child.backgroundColor = .clear
      child.hasShadow = true
      let effect = NSVisualEffectView(frame: NSRect(origin: .zero, size: frame.size))
      effect.material = .menu
      effect.state = .active
      effect.wantsLayer = true
      effect.layer?.cornerRadius = 10
      effect.layer?.masksToBounds = true
      let scroll = NSScrollView(frame: effect.bounds.insetBy(dx: 4, dy: 4))
      scroll.autoresizingMask = [.width, .height]
      scroll.drawsBackground = false
      scroll.documentView = self
      effect.addSubview(scroll)
      child.contentView = effect
      panel = child
      parent.addChildWindow(child, ordered: .above)
    }
    if panel?.appearance !== field.effectiveAppearance {
      panel?.appearance = field.effectiveAppearance
    }
    if panel?.frame != frame { panel?.setFrame(frame, display: true) }
    if tableColumns[0].width != width - 8 { tableColumns[0].width = width - 8 }
  }

  func handle(_ command: Selector) -> Bool {
    guard field?.activeEditor?.hasMarkedText() == false, !rows.isEmpty else { return false }
    switch command {
    case #selector(NSResponder.cancelOperation(_:)):
      dismissed = draft
      hideList()
    case #selector(NSResponder.insertNewline(_:)):
      guard let highlight else { return false }
      guard complete(highlight) else {
        dismissed = draft
        hideList()
        return false
      }
    case #selector(NSResponder.moveDown(_:)), #selector(NSResponder.moveUp(_:)):
      let step = command == #selector(NSResponder.moveDown(_:)) ? 1 : -1
      var index = (highlight ?? (step == 1 ? -1 : rows.count)) + step
      while rows.indices.contains(index), rows[index].disabled { index += step }
      if rows.indices.contains(index) {
        highlight = index
        showHighlight()
        let item = rows[index]
        announce(item.subtitle.isEmpty ? item.label : "\(item.label) \(item.subtitle)")
      }
    default: return false
    }
    return true
  }

  private func announce(_ message: String) {
    guard let window = field?.window else { return }
    NSAccessibility.post(
      element: window, notification: .announcementRequested,
      userInfo: [
        .announcement: message, .priority: NSAccessibilityPriorityLevel.high.rawValue,
      ])
  }

  private func showHighlight() {
    guard let highlight else { return deselectAll(nil) }
    selectRowIndexes(IndexSet(integer: highlight), byExtendingSelection: false)
    scrollRowToVisible(highlight)
  }

  override func mouseDown(with event: NSEvent) {
    complete(row(at: convert(event.locationInWindow, from: nil)))
  }

  @discardableResult private func complete(_ index: Int) -> Bool {
    guard rows.indices.contains(index), !rows[index].disabled, let field,
      let editor = field.activeEditor, !editor.hasMarkedText(), editor.string == draft,
      field.isEditable, field.isEnabled, let host = field.host, host.mounts(field),
      let scene = host.snapshot, scene.node(field.nodeId)?.generation == generation,
      scene.choices(for: field.nodeId, draft: draft).contains(rows[index])
    else { return false }
    let value = rows[index].value
    dismissed = value
    hideList()
    insertAppText(editor, value, NSRange(location: 0, length: draft.utf16.count))
    return true
  }

  func numberOfRows(in tableView: NSTableView) -> Int { rows.count }

  private final class OptionRow: NSTableRowView {
    override var interiorBackgroundStyle: NSView.BackgroundStyle {
      isSelected ? .emphasized : .normal
    }
    override func drawSelection(in dirtyRect: NSRect) {
      NSColor.selectedContentBackgroundColor.setFill()
      NSBezierPath(roundedRect: bounds, xRadius: 6, yRadius: 6).fill()
    }
  }

  func tableView(_ tableView: NSTableView, rowViewForRow row: Int) -> NSTableRowView? {
    OptionRow()
  }

  func tableView(_ tableView: NSTableView, viewFor column: NSTableColumn?, row: Int) -> NSView? {
    let item = rows[row]
    func line(_ text: String) -> NSTextField {
      let label = NSTextField(labelWithString: text)
      label.maximumNumberOfLines = 1
      label.lineBreakMode = .byTruncatingTail
      return label
    }
    let label = line(item.label)
    label.textColor = item.disabled ? .disabledControlTextColor : .labelColor
    let stack = NSStackView(views: [label])
    stack.orientation = .vertical
    stack.alignment = .leading
    stack.spacing = 1
    if !item.subtitle.isEmpty {
      let detail = line(item.subtitle)
      detail.font = .systemFont(ofSize: NSFont.smallSystemFontSize)
      detail.textColor = item.disabled ? .disabledControlTextColor : .secondaryLabelColor
      stack.addArrangedSubview(detail)
    }
    let cell = NSTableCellView()
    cell.addSubview(stack)
    stack.translatesAutoresizingMaskIntoConstraints = false
    NSLayoutConstraint.activate([
      stack.leadingAnchor.constraint(equalTo: cell.leadingAnchor, constant: 8),
      stack.trailingAnchor.constraint(lessThanOrEqualTo: cell.trailingAnchor, constant: -8),
      stack.centerYAnchor.constraint(equalTo: cell.centerYAnchor),
    ])
    return cell
  }
}
