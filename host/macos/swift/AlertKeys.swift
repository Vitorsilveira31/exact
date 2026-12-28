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

  func syncButtons(in snapshot: Snapshot) {
    guard let alert, actions.contains(where: \.preferred) else { return }
    for (index, button) in zip(actions.indices, alert.buttons) {
      let action = actions[index]
      let enabled =
        snapshot.node(action.node).map {
          $0.generation == action.generation && $0.flags & SceneFlag.disabled == 0
            && !snapshot.inert(action.node)
        } == true
      if action.enabled != enabled {
        actions[index].enabled = enabled
        button.isEnabled = enabled
      }
    }
  }
}
