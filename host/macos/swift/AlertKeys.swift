import AppKit

extension MacAlertPresentation {
  func installKeys(on alert: NSAlert) {
    guard let index = actions.firstIndex(where: \.preferred) else { return }
    // NSAlert assigns equivalents during presentation, including by localized title.
    for button in alert.buttons { button.keyEquivalent = "" }
    let button = alert.buttons[index]
    button.keyEquivalent = "\r"
    alert.window.defaultButtonCell = button.cell as? NSButtonCell
  }
}
