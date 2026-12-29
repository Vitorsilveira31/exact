import UIKit

// The person can hide the first column of a split. The engine holds the choice, so the app and
// UIKit's button and gestures change the same value.

@MainActor func paneColumnFrames(_ view: SessionView, _ activeCols: [UInt32], _ height: CGFloat)
  -> [CGRect]
{
  let frames = FoldHost.columnFrames(
    session: view.session, activeCols: activeCols, height: height)
  guard frames.isEmpty, let session = view.session else { return frames }
  var rows = [ExactColumnRect](repeating: ExactColumnRect(), count: 4)
  let count = rows.withUnsafeMutableBufferPointer {
    exact_session_column_rects(session, $0.baseAddress, $0.count)
  }
  guard count >= activeCols.count, let pane = rows.first, !pane.visible, pane.width_px > 0
  else { return frames }
  return rows.prefix(count).filter { activeCols.contains($0.column) }.map { row in
    let width = CGFloat(row.width_px)
    var x = CGFloat(row.x_px)
    // The hidden column waits beyond the leading edge at its own width.
    if !row.visible { x += x > 0 ? width : -width }
    return CGRect(x: x, y: 0, width: width, height: height)
  }
}

@available(iOS 26.0, *)
@MainActor func splitFrame(_ split: DetailSplit, _ frames: [CGRect]) -> CGRect {
  let frame = frames[0].union(frames[1])
  return split.host.map { frame.intersection($0.bounds) } ?? frame
}

/// Keep both columns in view wherever they fit, in portrait too.
@available(iOS 26.0, *)
@MainActor func tilePane(_ split: DetailSplit, _ frames: [CGRect]) {
  // With just the middle column left, UIKit can only reopen the sidebar as an overlay.
  // Once the engine restores its width the columns fit side by side again.
  let hidden = split.host.map { !frames[0].intersects($0.bounds) } ?? false
  split.preferredSplitBehavior =
    hidden && frames[1].width < frames[0].width + 240 ? .overlay : .tile
}

@available(iOS 26.0, *)
@MainActor func settlePane(_ split: DetailSplit, _ frames: [CGRect], placed: Bool) {
  guard !split.isCollapsed, let host = split.host else { return }
  let hidden = !frames[0].intersects(host.bounds)
  guard hidden != (split.displayMode == .secondaryOnly) else { return }
  if hidden {
    split.hide(.primary)
  } else if placed || split.splitBehavior == .tile {
    split.show(.primary)
  } else {
    // Without room for both, UIKit starts with the detail and lays the column over it on request.
    split.reportPane(hidden: true)
  }
}

@available(iOS 26.0, *)
extension DetailSplit {
  @objc(splitViewController:willChangeToDisplayMode:)
  func splitViewController(
    _ svc: UISplitViewController, willChangeTo mode: UISplitViewController.DisplayMode
  ) {
    // A collapse or an expansion moves the columns without a choice of the person's.
    if !isCollapsed, traitCollection.horizontalSizeClass == .regular, view.window != nil {
      reportPane(hidden: mode == .secondaryOnly)
      if mode == .oneOverSecondary, splitBehavior == .tile {
        transitionCoordinator?.animate(alongsideTransition: nil) { [weak self] _ in
          self?.joinOverlay()
        }
      }
    }
  }

  /// A swipe lays the column over the detail, also where both fit. The engine has placed them side
  /// by side, so the column joins the detail once the swipe has ended.
  private func joinOverlay() {
    guard displayMode == .oneOverSecondary, !isCollapsed else { return }
    UIView.animate(withDuration: 0.3) {
      self.preferredDisplayMode = .oneBesideSecondary
      self.view.layoutIfNeeded()
    }
  }

  func reportPane(hidden: Bool) {
    guard let host, let session = host.session,
      let primary = viewController(for: .primary) as? UINavigationController,
      let node = primary.topViewController?.viewIfLoaded?.tag,
      let route = host.entryByNode[UInt32(clamping: node)]?.route,
      exact_session_set_split_width(session, route, hidden ? 0 : .max) > 0
    else { return }
    // UIKit has the new mode once this callback returns.
    DispatchQueue.main.async { host.take() }
  }
}
