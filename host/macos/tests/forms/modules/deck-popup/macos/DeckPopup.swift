import AppKit
import ExactAppModules

final class DeckPopupModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [DeckPopup.tag: DeckPopup.factory { _, events in DeckPopup(events: events) }]
  }
}

private final class DeckButton: NSPopUpButton {
  let face: NSTextField = Face(labelWithString: "")
  override var canBecomeKeyView: Bool { isEnabled }

  override func layout() {
    super.layout()
    guard let cell else { return }
    let inset = cell.drawingRect(forBounds: bounds)
    face.font = font
    face.isEnabled = isEnabled
    face.alignment = userInterfaceLayoutDirection == .rightToLeft ? .right : .left
    let height = face.intrinsicContentSize.height
    face.frame = NSRect(
      x: inset.minX, y: inset.midY - height / 2, width: inset.width, height: height)
  }
}

private final class Face: NSTextField {
  override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

final class DeckPopup: LocalDeckPopup_DeckPopup {
  private let button = DeckButton(frame: .zero, pullsDown: false)
  var face: NSTextField { button.face }
  private var choices: [Choice] = []
  private var committed: Int?
  override var view: NSView { button }
  override var keyView: NSView? { button }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    (button.cell as! NSPopUpButtonCell).usesItemFromMenu = false
    button.autoenablesItems = false
    button.target = self
    button.action = #selector(pick)
    face.setAccessibilityElement(false)
    face.lineBreakMode = .byTruncatingTail
    button.addSubview(face)
  }

  override func update(_ props: Props) {
    button.setAccessibilityLabel(props.label)
    choices = props.choices
    button.removeAllItems()
    for choice in choices {
      let item = NSMenuItem(title: choice.title, action: nil, keyEquivalent: "")
      item.isEnabled = !choice.disabled
      button.menu?.addItem(item)
    }
    committed = choices.firstIndex { $0.value == props.selection }
    face.stringValue = committed.map { choices[$0].short } ?? ""
    restore()
  }

  private func restore() {
    button.selectItem(at: committed ?? -1)
    button.cell?.setAccessibilityValue(button.selectedItem?.title)
  }

  @objc private func pick() {
    let index = button.indexOfSelectedItem
    // A declined pick may leave the props unchanged, with no update to restore the checkmark.
    restore()
    guard choices.indices.contains(index), index != committed, !choices[index].disabled else {
      return
    }
    try? emitPicked(choices[index].value)
  }

  override func destroy() {
    button.target = nil
    button.action = nil
  }
}
