import UIKit

// Inline controls stay in their label. Give that label its own selection
// interaction instead of joining its text to the other paragraphs.
@MainActor func articleSelection(_ host: SessionView, _ id: UInt32, _ view: UIView) -> Bool? {
  guard let scene = host.snapshot else { return nil }
  guard view is UILabel, scene.node(id)?.kind == SceneKind.text.rawValue,
    scene.readingArticle(id) != nil
  else { return nil }
  return true
}

@MainActor private func exposed(
  _ host: SessionView, _ scene: Snapshot, _ id: UInt32, _ view: UIView
)
  -> Bool
{
  #if ACCESSIBILITY
    guard host.accessReachable(id, in: scene, covered: coveredControllerRoots(host)) else {
      return false
    }
  #endif
  return view.window != nil
    && !sequence(first: view, next: \.superview).contains {
      $0.isHidden || $0.accessibilityElementsHidden || $0.alpha <= 0.01
    }
}

@MainActor func articleNeighbour(_ host: SessionView?, _ view: UIView, _ offset: Int) -> UIView? {
  guard let host, let scene = host.snapshot, let id = UInt32(exactly: view.tag),
    host.views[id] === view, exposed(host, scene, id, view), let article = scene.readingArticle(id)
  else { return nil }
  var neighbour: UIView?
  scene.visitParagraphs(article, from: id, backwards: offset < 0) { node in
    guard let reader = host.views[node], reader.isAccessibilityElement,
      exposed(host, scene, node, reader)
    else { return false }
    neighbour = reader
    return true
  }
  return neighbour
}

@available(iOS 18, *)
extension SelectableParagraph {
  override var accessibilityPreviousTextNavigationElement: Any? {
    get { articleNeighbour(readingHost, self, -1) }
    set { super.accessibilityPreviousTextNavigationElement = newValue }
  }
  override var accessibilityNextTextNavigationElement: Any? {
    get { articleNeighbour(readingHost, self, 1) }
    set { super.accessibilityNextTextNavigationElement = newValue }
  }
}

#if TYPOGRAPHY
  private func selectionHost(_: some UIView) -> SessionView? { nil }

  @available(iOS 18, *)
  extension PlainTypographyLabel {
    override var accessibilityPreviousTextNavigationElement: Any? {
      get { articleNeighbour(selectionHost(self), self, -1) }
      set { super.accessibilityPreviousTextNavigationElement = newValue }
    }
    override var accessibilityNextTextNavigationElement: Any? {
      get { articleNeighbour(selectionHost(self), self, 1) }
      set { super.accessibilityNextTextNavigationElement = newValue }
    }
  }
#endif
