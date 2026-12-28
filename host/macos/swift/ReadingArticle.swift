import AppKit

struct MacReadingOrder {
  weak var host: SessionView?
  var id: UInt32 = 0
}

extension MacParagraph {
  override func accessibilitySharedTextUIElements() -> [Any]? {
    guard let host = reading.host, let scene = host.snapshot,
      host.views[reading.id] === superview, let article = scene.readingArticle(reading.id)
    else { return nil }
    var readers: [MacParagraph] = []
    scene.visitParagraphs(article) { id in
      guard let view = host.views[id] as? SceneTextView, !view.axHidden,
        !view.isHiddenOrHasHiddenAncestor, view.window != nil,
        let text = MacParagraph.reader(view), text.isSelectable, text.isAccessibilityElement()
      else { return false }
      readers.append(text)
      return false
    }
    return readers.contains(self) ? readers : nil
  }
}
