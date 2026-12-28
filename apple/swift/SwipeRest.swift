import UIKit

/// A revision can close an open row: the app writes the offset, or the row's actions change.
/// UIKit announces no end for such a move, so report where the row rests once it is applied.
@MainActor func reportSwipeWrite(
  _ host: SessionView, _ id: UInt32, _ generation: UInt32, _ scroll: UIScrollView
) {
  guard let site: ExactSceneSite = host.snapshot?.row(id, .site),
    site.grouped_edges & (256 | 512) != 0
  else { return }
  host.reports.moved[id] = generation
  DispatchQueue.main.async { [weak host, weak scroll] in
    // The end of a drag or an animation that runs meanwhile reports the row.
    guard let host, let scroll, !scroll.isDragging, !scroll.isDecelerating,
      (scroll as? CompletionScroll)?.animatingOffset != true
    else { return }
    host.enqueueAutoScroll(scroll, interactive: false)
  }
}
