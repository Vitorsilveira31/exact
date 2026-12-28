// Labels and editors draw each line on the box that CSS gives its fonts. Arial has a line gap.
struct MacInlineRuns: Hashable {
  struct Run: Hashable {
    let text: String
    let font: NSFont
  }
  var runs: [Run] = []
  var joined: String? { runs.isEmpty ? nil : runs.map(\.text).joined() }
  var hasPills: Bool { false }
  func attributed(_ style: NSMutableParagraphStyle, _ color: Any, _ dark: Bool)
    -> NSAttributedString?
  {
    let text = NSMutableAttributedString()
    for run in runs {
      text.append(
        NSAttributedString(
          string: run.text,
          attributes: [.font: run.font, .paragraphStyle: style, .foregroundColor: color]))
    }
    return text
  }
}

private func face(_ family: UInt32, _ size: CGFloat) -> NSFont {
  family == 8 ? NSFont(name: "ArialMT", size: size)! : .systemFont(ofSize: size)
}

func resolveMacCustomFont(
  _ host: SessionView?, _ family: UInt32, _ size: CGFloat, _ weight: UInt32, _ slant: UInt32,
  _ numeric: UInt32
) -> NSFont? { family == 8 ? face(family, size) : nil }

private func box(_ fonts: [NSFont]) -> (above: CGFloat, below: CGFloat) {
  let sides = fonts.map { font in
    let gap = font.leading.rounded()
    return (font.ascender.rounded() + floor(gap / 2), (-font.descender).rounded() + ceil(gap / 2))
  }
  return (sides.map(\.0).max()!, sides.map(\.1).max()!)
}

@MainActor func checkMixedLines() {
  let (small, large, system) = (face(8, 32), face(8, 64), face(0, 64))
  let emoji = NSFont(name: "AppleColorEmoji", size: 32)!
  typealias Run = (text: String, family: UInt32, size: CGFloat)
  let cases: [([Run], CGFloat?, [[NSFont]])] = [
    ([("H", 8, 32)], nil, [[small]]),
    ([("H\nH\nH", 8, 32)], nil, [[small], [small], [small]]),
    ([("H ", 8, 32), ("H", 8, 64)], nil, [[small, large]]),
    ([("H\nH ", 8, 32), ("H", 8, 64), ("\nH", 8, 32)], nil, [[small], [small, large], [small]]),
    ([("H\nH ", 0, 32), ("H", 0, 64)], nil, []),
    ([("H ", 8, 32), ("H", 0, 64)], nil, [[small, system]]),
    ([("🧩", 8, 32)], nil, [[small, emoji]]),
    ([("H\n🧩\nH", 8, 32)], nil, [[small], [small, emoji], [small]]),
    ([("H\nH ", 8, 32), ("H", 8, 64)], 4, [[small], [small, large]]),
  ]
  for (runs, room, fonts) in cases where !fonts.isEmpty {
    let name = runs.map { "\($0.text.debugDescription) \($0.size)" }.joined(separator: ", ")
    let boxes = fonts.map(box)
    let lineHeight = room.map { CGFloat(-Float(bitPattern: UInt32($0 * 64))) }
    var bytes: [UInt8] = []
    let records = runs.map { run in
      defer { bytes += Array(run.text.utf8) }
      var record = ExactSceneMeasureRun()
      (record.style.size, record.style.family) = (Float(run.size), run.family)
      record.text_offset = UInt32(bytes.count)
      record.text_count = UInt32(run.text.utf8.count)
      return record
    }
    let view = SceneTextView(frame: NSRect(x: 0, y: 0, width: 200, height: 400))
    view.wantsLayer = true
    view.configure(
      text: runs[0].text, font: face(runs[0].family, runs[0].size), lightInk: 0, darkInk: 0,
      hasInk: false, alignment: .left, decoration: 0, spacing: 0, lineHeight: lineHeight,
      clamp: 0, ellipsis: false, whitespace: 3,
      runs: runs.count == 1
        ? MacInlineRuns()
        : MacInlineRuns(runs: runs.map { .init(text: $0.text, font: face($0.family, $0.size)) }))
    let label = view.label!
    let origins = view.textLines(label, view.readerText(label)).1
    var (top, expected) = (CGFloat.zero, [CGFloat]())
    for box in boxes {
      expected.append(top + box.above)
      top += box.above + box.below + (room ?? 0)
    }
    precondition(origins.map(\.y) == expected, "\(name) stands on \(origins), not \(expected)")

    for trim in [false, true] {
      var paragraph = ExactSceneMeasureParagraph()
      paragraph.strut = records[0].style
      paragraph.whitespace = 3
      if let lineHeight {
        (paragraph.strut.line_height_set, paragraph.strut.line_height) = (1, Float(lineHeight))
      }
      if trim {
        guard runs.count == 1 else { continue }
        paragraph.trim = SceneKernelTextBoxTrim.trimend.rawValue
        paragraph.edge = SceneKernelTextBoxEdge.textalphabetic.rawValue
      }
      var result = ExactSceneMetrics()
      measureStyledTextMac(
        records, records.count, &paragraph, bytes, bytes.count, 200, &result)
      let height = trim ? expected.last! : top - (room ?? 0)
      precondition(
        CGFloat(result.height) == height && CGFloat(result.baseline) == expected[0],
        "\(name) measured \(result), not \(height)")
    }
  }
}

final class SelectionDouble { func refresh() {} }
class MacGrowingBase: NSTextView {
  var growsWithText: Bool { false }
  var formatting: SelectionDouble?
  var authoredStyle: (font: NSFont, color: NSColor)?
  var placeholderField: NSTextField?
  let selectionWatch = SelectionDouble()
}

/// The lines of ink of a view, by their lower edges.
@MainActor private func inkEdges(_ view: NSView) -> [CGFloat] {
  let image = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
  view.cacheDisplay(in: view.bounds, to: image)
  let scale = CGFloat(image.pixelsHigh) / view.bounds.height
  var (edges, inside) = ([CGFloat](), false)
  for y in 0..<image.pixelsHigh {
    let ink = (0..<image.pixelsWide).contains { image.colorAt(x: $0, y: y)!.alphaComponent > 0.5 }
    if inside && !ink { edges.append(CGFloat(y) / scale) }
    inside = ink
  }
  return edges
}

@MainActor func checkEditorLines() {
  for size: CGFloat in [28, 32, 64] {
    let font = face(8, size)
    let own = box([font])
    let line = own.above + own.below
    for (kind, room): (String, CGFloat) in [
      ("fixed", 0), ("growing", 0), ("growing", 4), ("reader", 0),
    ] {
      let area = MacGrowingArea(usingTextLayoutManager: true)
      area.frame = NSRect(x: 0, y: 0, width: 200, height: 3 * line + 2 * room)
      (area.textContainerInset, area.textContainer!.lineFragmentPadding) = (.zero, 0)
      (area.isVerticallyResizable, area.drawsBackground) = (false, false)
      // An emoji hangs below the baseline. The lines around it show that its own is no higher.
      let text = kind == "reader" ? "H\nH\nH" : "H\n🧩H\nH"
      if kind == "reader" {
        let label = NSAttributedString(
          string: text, attributes: [.font: font, .paragraphStyle: NSParagraphStyle()])
        area.textStorage!.setAttributedString(readerLines(strutted(label, font as CTFont), area))
      } else {
        (area.font, area.authoredStyle) = (font, (font, .black))
        area.string = text
        var style = ExactSceneTextStyle()
        if room > 0 {
          (style.line_height_set, style.line_height) = (1, -Float(bitPattern: UInt32(room * 64)))
        }
        area.applyGrowingEditor(style, grows: kind == "growing")
      }
      let layout = area.textLayoutManager!
      layout.ensureLayout(for: layout.documentRange)
      let edges = inkEdges(area)
      let expected = (0..<3).map { CGFloat($0) * (line + room) + own.above }
      precondition(
        layout.usageBoundsForTextContainer.height == 3 * line + 2 * room
          && edges.count == 3
          && (kind == "reader" ? [0, 1, 2] : [0, 2]).allSatisfy {
            abs(edges[$0] - expected[$0]) <= 0.5
          },
        "\(kind) editor of \(size) stands on \(edges), not \(expected)")
      var selected: [CGRect] = []
      layout.enumerateTextSegments(in: layout.documentRange, type: .selection, options: []) {
        _, rect, _, _ in
        selected.append(rect)
        return true
      }
      precondition(
        selected.count == 3
          && zip(selected, 0...).allSatisfy {
            $0.minY <= CGFloat($1) * (line + room) + own.above - font.capHeight
              && $0.maxY >= CGFloat($1) * (line + room) + own.above
          },
        "\(kind) editor of \(size) selects \(selected)")
    }
  }
}
