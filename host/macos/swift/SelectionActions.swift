extension SceneTextField {
  // AppKit asks the delegate of the shared editor for its menu.
  @objc(textView:menu:forEvent:atIndex:) func textView(
    _ view: NSTextView, menu: NSMenu, for event: NSEvent, at index: Int
  ) -> NSMenu? {
    MacSelectionOffer(host, nodeId, view) { [weak self] in self?.activeEditor === $0 }?.add(
      to: menu)
    return menu
  }
}

extension SceneTextAreaView {
  // The delegate of a Markdown editor adds its formats inside this call.
  override func menu(for event: NSEvent) -> NSMenu? {
    let menu = super.menu(for: event)
    if let menu {
      MacSelectionOffer(host, nodeId, self) { [weak self] _ in
        self.map { $0.host?.mounts($0) == true } ?? false
      }?.add(to: menu)
    }
    return menu
  }
}

/// The app's actions for the selection that one contextual menu opened on.
@MainActor private final class MacSelectionOffer: NSObject, NSMenuItemValidation {
  private weak var host: SessionView?
  private weak var editor: NSTextView?
  private let id, generation: UInt32
  private let ranges: [NSValue]
  private let source: String
  private let edits: (NSTextView) -> Bool

  /// The app hears one range, so a selection split between text directions offers no action.
  init?(
    _ host: SessionView?, _ id: UInt32, _ editor: NSTextView,
    _ edits: @escaping (NSTextView) -> Bool
  ) {
    guard let host, let node = host.snapshot?.node(id), editor.selectedRanges.count == 1,
      editor.selectedRange().length > 0
    else { return nil }
    (self.host, self.editor, self.id, generation) = (host, editor, id, node.generation)
    (ranges, source, self.edits) = (editor.selectedRanges, editor.string, edits)
  }

  /// Another field can take the shared editor, and the text can change, while the menu is open.
  private var current: Snapshot? {
    guard let host, !host.retired, let editor, edits(editor), !editor.hasMarkedText(),
      editor.window?.firstResponder === editor, editor.selectedRanges == ranges,
      macSameUTF8(editor.string, source), let scene = host.snapshot,
      let node = scene.node(id), node.generation == generation,
      host.acceptsMacEditor(node, scene)
    else { return nil }
    return scene
  }

  func add(to menu: NSMenu) {
    guard let scene = current else { return }
    let actions = scene.selectionActions(after: id)
    if !actions.isEmpty { menu.addItem(.separator()) }
    for (button, flags) in actions {
      let item = menu.addItem(
        withTitle: scene.name(button.node), action: #selector(choose(_:)), keyEquivalent: "")
      item.target = self
      item.state = flags & 2 != 0 ? .on : .off
      // An item holds its target weakly.
      item.representedObject = (self, button)
    }
  }

  private func button(_ item: NSMenuItem) -> ExactSceneNode? {
    guard let (_, button) = item.representedObject as? (MacSelectionOffer, ExactSceneNode),
      current?.runs(button) == true
    else { return nil }
    return button
  }

  func validateMenuItem(_ item: NSMenuItem) -> Bool { button(item) != nil }

  @objc private func choose(_ item: NSMenuItem) {
    guard let button = button(item), host?.commitActiveFieldDraft() == true else { return }
    press(button)
  }

  /// The app's `change` handler can answer the committed draft with another text or selection. With
  /// the engine on a worker, that answer arrives later.
  private func press(_ button: ExactSceneNode) {
    guard let host, current?.runs(button) == true else { return }
    guard macEditsSettled(host, includingModules: false) else {
      guard host.sessionError().isEmpty else { return }
      DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(2)) { self.press(button) }
      return
    }
    _ = host.performAccessiblePress(button.node) { current?.runs(button) == true }
  }
}
