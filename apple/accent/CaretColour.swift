import UIKit

@MainActor func canInheritCaret(_: SessionView, _ view: UIView) -> Bool {
  view is UITextField || view is UITextView
}

/// Gives the fields at and below `roots` the `caret-color` of their nearest element that sets one.
/// UIKit draws the insertion point and the selection in the tint of the field.
@MainActor func refreshCarets(
  _ host: SessionView, _ roots: Set<UInt32>, _ accent: (ExactSceneColourScope?) -> UIColor?
) {
  guard let snapshot = host.snapshot else { return }
  for id in snapshot.subtree(Array(roots)) {
    guard snapshot.node(id)?.kind == SceneKind.field.rawValue, let field = host.views[id] else {
      continue
    }
    var caret: UIColor?
    var node: UInt32? = id
    while let current = node {
      if let scope: ExactSceneColourScope = snapshot.row(current, .colourscope),
        scope.caret != SceneScopeCaret.inherit.rawValue
      {
        if scope.caret == SceneScopeCaret.rgba.rawValue {
          caret = host.packedControlColour(scope.caret_light, scope.caret_dark)
        }
        break
      }
      node = UInt32(exactly: snapshot.parent(current))
    }
    field.tintColor = caret ?? accent(snapshot.row(id, .colourscope))
  }
}
