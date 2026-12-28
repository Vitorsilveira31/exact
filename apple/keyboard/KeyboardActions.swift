import UIKit

/// One focus lifetime. UIKit can keep an action after its group leaves the bar.
@MainActor private final class KeyboardActions {
  static let key = unsafeBitCast(KeyboardActions.self, to: UnsafeRawPointer.self)
  struct Item: Equatable {
    let id, generation: UInt32
    let title: String
    let enabled: Bool
  }
  weak var input: TextInputView?
  let id, generation: UInt32
  var items = [Item]()
  var group: UIBarButtonItemGroup?

  init(_ input: TextInputView, _ node: ExactSceneNode) {
    self.input = input
    (id, generation) = (node.node, node.generation)
  }

  func remove() {
    guard let group, let bar = input?.inputAssistantItem else { return }
    bar.trailingBarButtonGroups.removeAll { $0 === group }
    self.group = nil
  }

  func refresh(_ host: SessionView, _ scene: Snapshot) {
    guard let input, host.views[id] === input, scene.node(id)?.generation == generation,
      host.textInputPermitsEdit(input)
    else {
      items.removeAll()
      return remove()
    }
    let next = scene.selectionActions(after: id, in: .keyboard).map { button, _ in
      Item(
        id: button.node, generation: button.generation, title: scene.name(button.node),
        enabled: scene.runs(button))
    }
    guard items != next else { return }
    items = next
    remove()
    guard !items.isEmpty else { return }
    let buttons = items.map { item in
      let action = UIAction(title: item.title, attributes: item.enabled ? [] : .disabled) {
        [weak self, weak host] _ in
        guard let self, let host, let input = self.input, input.isFirstResponder,
          host.views[self.id] === input, input.markedTextRange == nil, !input.textInputIsSecure,
          let scene = host.snapshot, let editor = scene.node(self.id),
          editor.generation == self.generation, scene.runs(editor),
          self.items.contains(item), item.enabled, let button = scene.node(item.id),
          button.generation == item.generation, scene.runs(button),
          scene.selectionEditor(before: item.id) == self.id
        else { return }
        if #available(iOS 26.0, *), let area = input as? UITextView, area.selectedRanges.count > 1 {
          return
        }
        host.dispatchPress(item.id, generation: item.generation, snapshot: scene)
      }
      return UIBarButtonItem(primaryAction: action)
    }
    let group = UIBarButtonItemGroup(barButtonItems: buttons, representativeItem: nil)
    self.group = group
    input.inputAssistantItem.trailingBarButtonGroups.append(group)
  }
}

extension SessionView {
  private var keyboardActions: KeyboardActions? {
    get { objc_getAssociatedObject(self, KeyboardActions.key) as? KeyboardActions }
    set {
      objc_setAssociatedObject(
        self, KeyboardActions.key, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }

  func watchKeyboardActions(_ field: UITextField) {
    field.addTarget(self, action: #selector(beginKeyboardActions(_:)), for: .editingDidBegin)
    field.addTarget(self, action: #selector(endEditorActions(_:)), for: .editingDidEnd)
  }

  @objc func beginKeyboardActions(_ view: UIView) {
    guard view.traitCollection.userInterfaceIdiom == .pad, let input = view as? TextInputView,
      let scene = snapshot, let editor = scene.node(view.tag)
    else { return }
    keyboardActions?.remove()
    keyboardActions = KeyboardActions(input, editor)
    refreshKeyboardActions()
  }

  func refreshKeyboardActions() {
    if let snapshot { keyboardActions?.refresh(self, snapshot) }
  }

  @objc func endEditorActions(_ view: UIView) {
    if keyboardActions?.input === view {
      keyboardActions?.remove()
      keyboardActions = nil
    }
  }
}
