import AppKit

func macColumns(
  _ text: NSAttributedString, _ font: CTFont, _ lineHeight: CGFloat?, _ length: CGFloat,
  wrap: UInt32 = 0
) -> VerticalText {
  let height = fixedLine(lineHeight) ?? normalBox(font).map { $0.above + $0.below }
  return VerticalText(text, font, height, lineRoom(lineHeight), length, wrap: wrap)
}

func verticalMetrics(
  _ paragraph: ExactSceneMeasureParagraph, _ text: NSAttributedString,
  _ font: @autoclosure () -> CTFont,
  _ height: CGFloat?, _ offer: Float
) -> ExactSceneMetrics? {
  guard paragraph.direction & 4 != 0 else { return nil }
  let layout = macColumns(text, font(), height, CGFloat(offer), wrap: paragraph.wrap)
  return ExactSceneMetrics(
    width: Float(layout.advance), height: Float(layout.extent),
    baseline: layout.lines.isEmpty ? 0 : Float(layout.pitch / 2))
}
