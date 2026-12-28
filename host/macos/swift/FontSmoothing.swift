import AppKit

/// How a node's text draws, from the nearest `-webkit-font-smoothing` around it.
struct MacSmoothing: Hashable {
  private var antialiased = false

  init() {}

  init(_ snapshot: Snapshot, _ id: UInt32) {
    var current: UInt32? = id
    while let node = current {
      if let scope: ExactSceneColourScope = snapshot.row(node, .colourscope), scope.scheme > 3 {
        antialiased = scope.scheme >> 2 == 2
        return
      }
      current = UInt32(exactly: snapshot.parent(node))
    }
  }

  func apply(to context: CGContext?) {
    if antialiased { context?.setShouldSmoothFonts(false) }
  }

  /// AppKit draws an editor's text one layout fragment at a time.
  @MainActor func apply(to editor: NSTextView) {
    guard let layout = editor.textLayoutManager,
      (layout.delegate is MacSmoothLayout) != antialiased, !editor.hasMarkedText()
    else { return }
    layout.delegate = antialiased ? MacSmoothLayout.shared : nil
    // TextKit keeps the fragments of text it has laid out until their attributes change.
    guard let storage = editor.textStorage, storage.length > 0 else { return }
    storage.beginEditing()
    storage.edited(
      .editedAttributes, range: NSRange(location: 0, length: storage.length), changeInLength: 0)
    storage.endEditing()
  }
}

private final class MacSmoothLayout: NSObject, NSTextLayoutManagerDelegate {
  static let shared = MacSmoothLayout()

  func textLayoutManager(
    _ manager: NSTextLayoutManager, textLayoutFragmentFor location: NSTextLocation,
    in element: NSTextElement
  ) -> NSTextLayoutFragment {
    Fragment(textElement: element, range: element.elementRange)
  }

  private final class Fragment: NSTextLayoutFragment {
    override func draw(at point: CGPoint, in context: CGContext) {
      context.saveGState()
      context.setShouldSmoothFonts(false)
      super.draw(at: point, in: context)
      context.restoreGState()
    }
  }
}

/// A revision that changes a scope does not name the text inside it.
@MainActor func syncAppSmoothing(
  _ host: SessionView, _ snapshot: Snapshot, _ revision: Revision, mounted: [UInt32]
) {
  var roots = Set(revision.scopes.map(\.node))
  for row in revision.removals where row.table == SceneTable.colourscope.rawValue {
    roots.insert(UInt32(truncatingIfNeeded: row.key))
  }
  guard !roots.isEmpty else { return }
  roots.subtract(mounted)
  host.refreshAppearances(in: snapshot.subtree(roots.filter { snapshot.node($0) != nil }))
}
