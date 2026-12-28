extension Snapshot {
  enum EditorAction { case menu, keyboard, scan }

  /// The compiler puts all the actions of an editor immediately after it (LLP 1253.001 D1).
  func selectionActions(after editor: UInt32, in place: EditorAction = .menu)
    -> [(button: ExactSceneNode, flags: UInt32)]
  {
    guard let parent = UInt32(exactly: parent(editor)) else { return [] }
    var actions = [(button: ExactSceneNode, flags: UInt32)]()
    for id in children(parent).drop(while: { $0 != editor }).dropFirst() {
      guard let row: ExactSceneMenuCommand = row(id, .menucommand),
        let action = editorAction(id)
      else { break }
      // A hidden Scan Text button still needs its editor’s enabled state when it reappears.
      guard action == place, let button = node(id),
        place == .scan || button.width > 0 || button.height > 0 || isMenuOnly(id)
      else { continue }
      actions.append((button, row.flags))
    }
    return actions
  }

  /// The menu item takes the place of a button with `only`, which has no box in the page. A part of
  /// the page that is hidden still hides its actions.
  func isMenuOnly(_ button: UInt32) -> Bool {
    guard placement(button).hasPrefix("14:selection only"),
      let parent = UInt32(exactly: parent(button)).flatMap({ node($0) })
    else { return false }
    return parent.width > 0 || parent.height > 0
  }

  /// The side text starts with the length of the placement.
  private func placement(_ button: UInt32) -> String {
    stringBytes {
      exact_snapshot_side_text(raw, SceneTable.menucommand.rawValue, UInt64(button), $0)
    }
  }

  func editorAction(_ id: UInt32) -> EditorAction? {
    guard row(id, .menucommand) as ExactSceneMenuCommand? != nil else { return nil }
    let value = placement(id)
    if value.hasPrefix("24:capture-text-from-camera") { return .scan }
    if value.hasPrefix("8:keyboard") { return .keyboard }
    if value.hasPrefix("9:selection") || value.hasPrefix("14:selection only") { return .menu }
    return nil
  }

  func selectionEditor(before button: UInt32) -> UInt32? {
    guard editorAction(button) != nil, let parent = UInt32(exactly: parent(button))
    else { return nil }
    let siblings = children(parent)
    guard let index = siblings.firstIndex(of: button) else { return nil }
    return siblings[..<index].last { editorAction($0) == nil }
  }

  func runs(_ button: ExactSceneNode) -> Bool {
    acceptsTarget(button.node, generation: button.generation)
      && (node(button.node)?.flags ?? SceneFlag.disabled) & SceneFlag.disabled == 0
  }
}
