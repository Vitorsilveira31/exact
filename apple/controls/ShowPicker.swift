import UIKit

@inline(__always) private func isSystemPicker(_: some UIView, _: UIView) -> Bool { false }

@MainActor private func openFilePicker<T>(_: T) -> UIViewController? { nil }

func hiddenPicker(_ scene: Snapshot, _ id: UInt32) -> Bool {
  scene.node(id)?.kind == SceneKind.file.rawValue && pickerHidden(scene, id)
}

private func pickerHidden(_ scene: Snapshot, _ id: UInt32) -> Bool {
  var current: UInt32? = id
  while let key = current {
    if scene.displayNone(key) { return true }
    current = UInt32(exactly: scene.parent(key))
  }
  return false
}

extension SessionView {
  func showPicker(_ batch: ArraySlice<(UInt32, UInt32)>) {
    guard batch.count == 3 else { return }
    let id = batch[batch.startIndex].1
    guard let button = views[id] as? UIButton, button.window != nil, button.isEnabled,
      let snapshot, let node = snapshot.node(id), !snapshot.inert(id),
      snapshot.acceptsTarget(id, generation: node.generation),
      isSystemPicker(self, button) || node.kind == SceneKind.select.rawValue
    else { return }
    // A select needs a rendered menu anchor. Inputs can use a separate button.
    if node.kind == SceneKind.select.rawValue {
      guard !button.isHidden, !pickerHidden(snapshot, id) else { return }
    }
    if node.kind == SceneKind.file.rawValue {
      guard let picker = openFilePicker(button) else { return }
      var opener = (batch[batch.startIndex + 1].1, batch[batch.startIndex + 2].1)
      if let menu = objc_getAssociatedObject(self, PickerMenu.key) as? PickerMenu,
        menu.item == opener
      {
        opener = menu.button
      }
      let focus = PickerFocus()
      focus.restore = { [weak self] in self?.restorePickerFocus(opener.0, opener.1) }
      picker.view.addSubview(focus)
      return
    }
    if #available(iOS 17.4, *) {
      button.performPrimaryAction()
    } else if button.showsMenuAsPrimaryAction {
      _ = button.accessibilityActivate()
    } else {
      button.sendActions(for: .primaryActionTriggered)
    }
  }

  private func restorePickerFocus(_ id: UInt32, _ generation: UInt32) {
    guard let snapshot, !snapshot.inert(id), !pickerHidden(snapshot, id),
      snapshot.acceptsTarget(id, generation: generation),
      let button = views[id], button.window != nil, (button as? UIControl)?.isEnabled != false,
      sequence(first: button, next: \.superview).allSatisfy({
        !$0.isHidden && $0.isUserInteractionEnabled
      })
    else { return }
    if button.canBecomeFocused, let system = UIFocusSystem.focusSystem(for: button) {
      system.requestFocusUpdate(to: button)
      system.updateFocusIfNeeded()
    }
    UIAccessibility.post(notification: .layoutChanged, argument: button)
  }
}

// A menu item has no view. Keep the button that presented this particular menu.
@MainActor private struct PickerMenu {
  static let key = unsafeBitCast(PickerFocus.self, to: UnsafeRawPointer.self)
  let item: (UInt32, UInt32)
  let button: (UInt32, UInt32)
}

@MainActor func rememberPickerMenu(_ host: SessionView, _ item: UInt32, _ button: UInt32) {
  guard let scene = host.snapshot, let choice = scene.node(item), let opener = scene.node(button)
  else { return }
  let menu = PickerMenu(item: (item, choice.generation), button: (button, opener.generation))
  objc_setAssociatedObject(host, PickerMenu.key, menu, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

// Files can call its delegate before dismissal starts, or leave without a callback.
private final class PickerFocus: UIView {
  var restore: (() -> Void)?

  override func didMoveToWindow() {
    super.didMoveToWindow()
    guard window == nil else { return }
    DispatchQueue.main.async { [self] in
      guard window == nil else { return }
      restore?()
      restore = nil
    }
  }
}
