extension Snapshot {
  /// The `-exact-menu="selection"` buttons of an editor, each with its state flags. The compiler
  /// admits them only directly after the editor that they name (LLP 1253.001 D1).
  func selectionActions(after editor: UInt32) -> [(button: ExactSceneNode, flags: UInt32)] {
    guard let parent = UInt32(exactly: parent(editor)) else { return [] }
    var actions = [(button: ExactSceneNode, flags: UInt32)]()
    for id in children(parent).drop(while: { $0 != editor }).dropFirst() {
      let only = isMenuOnly(id)
      guard let row: ExactSceneMenuCommand = row(id, .menucommand),
        only || placement(id).hasPrefix("9:selection")
      else { break }
      // An ordinary button that is hidden is not offered.
      guard let button = node(id), only || button.width > 0 || button.height > 0 else { continue }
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

  func selectionEditor(before button: UInt32) -> UInt32? {
    guard row(button, .menucommand) as ExactSceneMenuCommand? != nil,
      let parent = UInt32(exactly: parent(button))
    else { return nil }
    return children(parent).first { sibling in
      selectionActions(after: sibling).contains { $0.button.node == button }
    }
  }

  func runs(_ button: ExactSceneNode) -> Bool {
    acceptsTarget(button.node, generation: button.generation)
      && (node(button.node)?.flags ?? SceneFlag.disabled) & SceneFlag.disabled == 0
  }
}
