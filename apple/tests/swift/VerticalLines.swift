import AppKit

func checkColumns() {
  let worker = WorkerCoreTextMeasurer()
  let sample = "「今日は、ABCを読む。」🍵2026年（株）ー…—"
  for (text, size, pitch, length) in [
    ("ABC DE", 20, 24, 0), ("日。月", 20, 24, 0),
    (sample, 20, 24, 130), (sample, 17, 0, 130), (sample, 34, 0, 130),
    (sample, 20, 24, Int.max), ("", 20, 24, 130), ("日\n本", 20, 24, 130),
  ] {
    let font = NSFont.systemFont(ofSize: CGFloat(size))
    let attr = NSAttributedString(string: text, attributes: [.font: font])
    let layout = VerticalText(attr, font, pitch == 0 ? nil : CGFloat(pitch), 0, CGFloat(length))
    let offer: Float = length == 0 ? -0.0 : Float(length)
    var run = ExactSceneMeasureRun()
    run.style.size = Float(size)
    run.style.line_height_set = pitch == 0 ? 0 : 1
    run.style.line_height = Float(pitch)
    run.text_count = UInt32(text.utf8.count)
    var p = ExactSceneMeasureParagraph()
    p.strut = run.style
    p.whitespace = 3
    p.direction = 4
    var m = ExactSceneMetrics()
    measureStyledTextMac(&run, 1, &p, Array(text.utf8) + [0], text.utf8.count, offer, &m)
    let answer = (Array(text.utf8) + [0]).withUnsafeBufferPointer { bytes in
      withUnsafePointer(to: &run) { ptr in
        let runs = UnsafeBufferPointer(start: ptr, count: 1)
        var horizontal = p
        horizontal.direction = 0
        _ = worker.measure(runs, horizontal, bytes, offer)
        return worker.measure(runs, p, bytes, offer)
      }
    }
    precondition(
      answer.height == m.height && answer.width == m.width && answer.baseline == m.baseline)
    if length == 0 {
      let piece = attr.attributedSubstring(
        from: NSRange(location: 0, length: text == "ABC DE" ? 3 : 2))
      let expected = VerticalText(piece, font, 24, 0, .infinity)
      precondition(m.width == layoutAdvance(expected.advance) && m.height == 48)
      continue
    }
    precondition(m.height == Float(layout.extent))
    precondition(m.baseline == (text.isEmpty ? 0 : Float(layout.pitch / 2)))
    if size == 17 { precondition(m.height == 84) }
    if size == 34 { precondition(m.height == 328) }
    if text.isEmpty { precondition(m.height == 0) }
    if text.contains("\n") { precondition(m.height == 48) }
    if length == Int.max { precondition(m.height == 24) }
    if size == 20 && length == 130 && text == sample {
      precondition(
        m.height == 96 && layout.lines.map { CTLineGetStringRange($0).length } == [5, 5, 9, 7])
      let ctx = CGContext(
        data: nil, width: 192, height: 260, bitsPerComponent: 8,
        bytesPerRow: 192, space: CGColorSpaceCreateDeviceGray(), bitmapInfo: 0)!
      ctx.setFillColor(gray: 1, alpha: 1)
      ctx.fill(CGRect(x: 0, y: 0, width: 192, height: 260))
      ctx.setFillColor(gray: 0, alpha: 1)
      ctx.scaleBy(x: 2, y: 2)
      layout.draw(ctx, in: CGRect(x: 0, y: 0, width: 96, height: 130), flush: 0)
      let pixels = ctx.data!.assumingMemoryBound(to: UInt8.self)
      func ink(_ xs: Range<Int>, _ ys: Range<Int>) -> CGRect {
        var box = CGRect.null
        for y in ys {
          for x in xs where pixels[y * 192 + x] < 128 {
            box = box.union(CGRect(x: x, y: y, width: 1, height: 1))
          }
        }
        return box
      }
      let bracket = ink(144..<192, 0..<37)
      let comma = ink(144..<192, 152..<184)
      let latin = ink(96..<144, 0..<79)
      precondition(bracket.midX > 168 && bracket.maxY <= 37 && !bracket.isNull)
      precondition(comma.midX > 168 && comma.midY < 166 && !comma.isNull)
      precondition(latin.height > latin.width && abs(latin.midX - 120) <= 1)
    }
  }
}
