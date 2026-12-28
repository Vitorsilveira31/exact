import UIKit

@MainActor func scrollDragStartHook(_ view: SessionView, _ id: UInt32) {
  guard let scroll = view.views[id], let snapshot = view.snapshot,
    let row: ExactSceneScrollExtent = snapshot.row(id, .scrollextent),
    row.drag_start != 0, let target = snapshot.nativeTarget(id)
  else { return }
  // Posting the start can synchronously replace the scroller.
  setScrollDrag(scroll, id, target.target.generation)
  if !view.nativeInput(target, .scrolldragstart) { setScrollDrag(scroll, id, nil) }
}

private func setScrollDrag(_: some UIView, _: UInt32, _: UInt32?) {}
