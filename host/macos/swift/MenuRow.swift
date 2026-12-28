struct MacMenuRow {
  let title: String
  var subtitle: String?
  var label: String?
  var image: NSImage?
  var informative = false
  let nodeId: UInt32
  let enabled, destructive, checked: Bool

  func applyLabel(_ item: NSMenuItem) {
    var shown = title
    if #available(macOS 14.4, *) {
      if item.subtitle != subtitle { item.subtitle = subtitle }
    } else if let subtitle {
      shown += " " + subtitle
    }
    if item.title != shown { item.title = shown }
    item.setAccessibilityLabel(label)
    if item.image != nil || image != nil {
      item.image = image
      preferMenuImage(item, informative: informative)
    }
  }

  func item(_ action: Selector) -> NSMenuItem {
    let item = NSMenuItem(title: title, action: action, keyEquivalent: "")
    applyLabel(item)
    item.isEnabled = enabled
    if checked { item.state = .on }
    return item
  }
}
