import UIKit

class SurfaceBase: UIView { var handle: OpaquePointer? }
final class SurfaceView: SurfaceBase { let reader = SurfaceReader() }

@MainActor func rowsAreRead() -> Bool {
  let view = SurfaceView(frame: CGRect(x: 0, y: 0, width: 100, height: 20))
  view.accessibilityLabel = "Shell"
  func rows() -> [UIAccessibilityElement] {
    view.accessibilityElements as? [UIAccessibilityElement] ?? []
  }
  /// The rows that VoiceOver stops at, with a star on each marked one.
  func read(_ text: String, _ selected: Int, _ length: Int) -> [String] {
    view.describe(
      text, ExactWorldRows(top: -5, height: 10, selected: selected, selected_len: length))
    return rows().map {
      $0.accessibilityLabel! + ($0.accessibilityTraits.contains(.selected) ? "*" : "")
    }
  }
  guard view.isAccessibilityElement, view.isSpoken else { return false }
  guard read("a\n\nb", -1, 0) == ["a", "b"], !view.isAccessibilityElement, view.isSpoken,
    rows().map(\.accessibilityFrameInContainerSpace) == [
      CGRect(x: 0, y: 0, width: 100, height: 5), CGRect(x: 0, y: 15, width: 100, height: 5),
    ]
  else { return false }
  let first = rows()[0]
  // The cursor is in the empty row, then at the end of the first.
  guard read("📁\n\nd", 3, 0) == ["📁", "*", "d"], rows()[0] === first,
    read("📁\n\nd", 2, 0) == ["📁*", "d"],
    // The first row with its line feed, then the line feeds and the last row.
    read("📁\n\nd", 0, 3) == ["📁*", "d"], read("📁\n\nd", 3, 2) == ["📁", "*", "d*"]
  else { return false }
  view.describe("", ExactWorldRows())
  return view.isAccessibilityElement && rows().isEmpty
}
