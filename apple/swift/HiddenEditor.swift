import UIKit

/// UIKit leaves the keyboard with an editor whose section closes, and people would type into
/// text that they cannot see.
@MainActor func resignHiddenEditor(
  _ host: SessionView, _ snapshot: Snapshot, _ touched: Set<UInt32>
) {
  guard touched.contains(where: { snapshot.displayNone($0) }),
    let (editor, input) = host.views.first(where: { $0.value.isFirstResponder })
  else { return }
  var node: UInt32? = editor
  while let id = node, !snapshot.displayNone(id) { node = UInt32(exactly: snapshot.parent(id)) }
  if node != nil { input.resignFirstResponder() }
}
