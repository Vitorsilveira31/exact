import AppKit
import ExactAppModules

final class ObservedBar: ImportIndicator {
  var running = false
  override func startAnimation(_ sender: Any?) {
    super.startAnimation(sender)
    running = true
  }
  override func stopAnimation(_ sender: Any?) {
    super.stopAnimation(sender)
    running = false
  }
}

@main
struct Probe {
  @MainActor static func main() throws {
    _ = NSApplication.shared
    let window = NSWindow(
      contentRect: NSRect(x: 0, y: 0, width: 480, height: 64),
      styleMask: [.titled], backing: .buffered, defer: false)
    let indicator = ObservedBar()
    let events = ExactNativeEvents(
      emit: { _, _ in preconditionFailure() }, onIntrinsicSize: { _ in })
    let bar = ImportBar(events: events, indicator: indicator)
    let status = NSTextField(labelWithString: "Status")
    let cancel = NSButton(title: "Cancel", target: nil, action: nil)
    let row = NSStackView(views: [status, bar.view, cancel])
    indicator.setContentHuggingPriority(.defaultLow, for: .horizontal)
    indicator.heightAnchor.constraint(equalToConstant: 32).isActive = true
    window.contentView = row
    window.orderFront(nil)
    defer { window.orderOut(nil) }
    var positions: [NSRect]?
    for value: Double? in [nil, 0.4, 0.8, nil] {
      try bar.setProps([
        "label": "Import", "known": String(value != nil), "fraction": String(value ?? 0.8),
      ])
      row.layoutSubtreeIfNeeded()
      let frames = [status.frame, cancel.frame]
      precondition(status.frame.width > 0 && cancel.frame.minX > status.frame.maxX)
      if let positions { precondition(positions == frames) }
      positions = frames
      precondition(bar.view === indicator && indicator.style == .bar)
      precondition(
        indicator.running == (value == nil) && indicator.isIndeterminate == (value == nil))
      precondition(indicator.accessibilityLabel() == "Import")
      if let value {
        precondition(indicator.accessibilityValue() as? Double == value)
      } else {
        precondition(indicator.accessibilityValue() == nil)
      }
    }
    for (input, expected) in [(-0.1, 0.0), (1.5, 1.0), (.infinity, 0.0), (.nan, 0.0)] {
      bar.update(.init(label: "Import", known: true, fraction: input))
      precondition(indicator.accessibilityValue()?.doubleValue == expected, "fraction \(input)")
    }
    bar.update(.init(label: "Import", known: false, fraction: 0))
    bar.destroy()
    precondition(!indicator.running)
    try checkDeck(window)
  }

  @MainActor static func checkDeck(_ window: NSWindow) throws {
    var picked: [String] = []
    let events = ExactNativeEvents(
      emit: { _, message in
        let object = try! JSONSerialization.jsonObject(with: Data(message.utf8)) as! [String: Any]
        precondition(object["exact:event"] as? String == "picked")
        picked += object["args"] as! [String]
      }, onIntrinsicSize: { _ in })
    let deck = DeckPopup(events: events)
    let button = deck.view as! NSPopUpButton
    button.frame = NSRect(x: 0, y: 0, width: 120, height: 28)
    window.contentView!.addSubview(button)
    let titles = ["Japanese › Travel", "French › Travel", "Archived"]
    let choices = [
      Choice(value: "ja", title: titles[0], short: "Travel", disabled: false),
      Choice(value: "fr", title: titles[1], short: "Travel", disabled: false),
      Choice(value: "old", title: titles[2], short: "Archive", disabled: true),
    ]
    func check(_ index: Int) {
      button.synchronizeTitleAndSelectedItem()
      precondition(button.itemTitles == titles && button.indexOfSelectedItem == index)
      precondition(button.itemArray.map { $0.accessibilityTitle() } == titles)
      precondition(button.itemArray.filter { $0.state == .on } == [button.itemArray[index]])
      precondition(button.accessibilityLabel() == "Deck")
      let element = NSAccessibility.unignoredDescendant(of: button) as? NSAccessibilityProtocol
      precondition(element?.accessibilityValue() as? String == titles[index], "spoken title")
      precondition(deck.face.stringValue == "Travel" && !deck.face.isHiddenOrHasHiddenAncestor)
      precondition(!button.itemArray[2].isEnabled)
    }
    func pick(_ index: Int) {
      button.menu!.performActionForItem(at: index)
    }
    deck.update(.init(label: "Deck", choices: choices, selection: "ja"))
    check(0)
    pick(2)
    check(0)
    precondition(picked.isEmpty)
    pick(1)
    check(0)
    precondition(picked == ["fr"])
    deck.update(.init(label: "Deck", choices: choices, selection: "fr"))
    check(1)
    pick(0)
    check(1)
    precondition(picked == ["fr", "ja"])
    precondition(deck.keyView === button && button.canBecomeKeyView)
    button.font = .systemFont(ofSize: 11)
    button.isEnabled = false
    button.userInterfaceLayoutDirection = .rightToLeft
    button.needsLayout = true
    button.layoutSubtreeIfNeeded()
    let inset = button.cell!.drawingRect(forBounds: button.bounds)
    precondition(deck.face.font == button.font && !deck.face.isEnabled)
    precondition(deck.face.alignment == .right && deck.face.frame.minX == inset.minX)
    deck.destroy()
    precondition(button.action == nil && button.target == nil)
  }
}
