// The scene retains document order even when the host flattens a container.
// Never descend into a paragraph. Its runs can have text views of their own.
extension Snapshot {
  private enum ReadingPart {
    case article, container, paragraph
  }

  private func readingPart(_ id: UInt32) -> ReadingPart? {
    guard let node = node(id), !inert(id),
      node.flags & (SceneFlag.disabled | SceneFlag.pressable | SceneFlag.editable) == 0
    else { return nil }
    let selection: ExactSceneTextSelection? = row(id, .textselection)
    if selection?.enabled == 0 { return nil }
    if node.kind == SceneKind.text.rawValue { return .paragraph }
    if selection?.enabled == 2 { return .article }
    return selection == nil ? .container : nil
  }

  func readingArticle(_ paragraph: UInt32) -> UInt32? {
    guard readingPart(paragraph) == .paragraph else { return nil }
    var current = paragraph
    while let parent = UInt32(exactly: parent(current)) {
      switch readingPart(parent) {
      case .article: return parent
      case .container: current = parent
      default: return nil
      }
    }
    return nil
  }

  // AppKit requests the entire group. UIKit needs only the first reader
  // beyond the current paragraph, in the requested direction.
  func visitParagraphs(
    _ article: UInt32, from start: UInt32? = nil, backwards: Bool = false,
    _ visit: (UInt32) -> Bool
  ) {
    var stack = [UInt32]()
    func push(_ siblings: ArraySlice<UInt32>) {
      if backwards {
        stack.append(contentsOf: siblings)
      } else {
        stack.append(contentsOf: siblings.reversed())
      }
    }
    if let start {
      var branch = [(UInt32, UInt32)]()
      var child = start
      while child != article {
        guard let parent = UInt32(exactly: parent(child)) else { return }
        branch.append((parent, child))
        child = parent
      }
      for (parent, child) in branch.reversed() {
        let siblings = children(parent)
        guard let i = siblings.firstIndex(of: child) else { return }
        push(backwards ? siblings[..<i] : siblings[(i + 1)...])
      }
    } else {
      push(children(article)[...])
    }
    while let id = stack.popLast() {
      switch readingPart(id) {
      case .paragraph:
        if visit(id) { return }
      case .container: push(children(id)[...])
      default: continue
      }
    }
  }
}
