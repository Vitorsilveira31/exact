import CoreText
import Foundation

/// The height that every line of `text` has. Where its lines can differ, `text` takes its strut and
/// `workerLineBox` gives the height of each. An editor's lines all have the height of its font.
func workerNormalLine(
  _: WorkerCoreTextMeasurer, _ text: inout CFAttributedString, _ strut: CTFont, field: Bool
) -> CGFloat? {
  let content = text as NSAttributedString
  if field {
    text = strutted(content, strut, field: true)
    return normalBox(strut).map { $0.above + $0.below }
  }
  if let line = normalLineHeight(content, strut) { return line }
  text = strutted(content, strut)
  return nil
}
func workerHasStrut(_: WorkerCoreTextMeasurer, _ text: CFAttributedString) -> Bool {
  CFAttributedStringGetLength(text) > 0
    && CFAttributedStringGetAttribute(text, 0, lineStrut as CFString, nil) != nil
}
func workerLineBox(
  _: WorkerCoreTextMeasurer, _ line: CTLine
) -> (above: CGFloat, below: CGFloat)? { normalBox(line) }
