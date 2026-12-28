import AppKit

// The Mac measurers give each line the height that its fonts have in CSS. Arial has a line gap.
func mixedLineFaults() -> [String] {
  func font(_ family: UInt32, _ size: Float) -> NSFont {
    family == 8
      ? NSFont(name: "ArialMT", size: CGFloat(size))! : .systemFont(ofSize: CGFloat(size))
  }
  func box(_ fonts: [NSFont]) -> (above: CGFloat, below: CGFloat) {
    let sides = fonts.map { font in
      let gap = font.leading.rounded()
      return (
        font.ascender.rounded() + floor(gap / 2), (-font.descender).rounded() + ceil(gap / 2)
      )
    }
    return (sides.map(\.0).max()!, sides.map(\.1).max()!)
  }
  let (small, large, system) = (font(8, 32), font(8, 64), font(0, 64))
  let face = NSFont(name: "AppleColorEmoji", size: 32)!
  typealias Run = (text: String, family: UInt32, size: Float)
  let cases: [(String, [Run], UInt32, Float, [[NSFont]])] = [
    ("one font", [("H\nH", 8, 32)], 0, 200, [[small], [small]]),
    ("a larger word", [("H ", 8, 32), ("H", 8, 64)], 0, 200, [[small, large]]),
    (
      "a larger word in the second line", [("H\nH ", 8, 32), ("H", 8, 64), ("\nH", 8, 32)], 0, 200,
      [[small], [small, large], [small]]
    ),
    ("a system word", [("H ", 8, 32), ("H", 0, 64)], 0, 200, [[small, system]]),
    ("a word in a system line", [("H ", 0, 32), ("H", 8, 32)], 0, 200, [[small, font(0, 32)]]),
    ("one size", [("H ", 8, 32), ("H\nH", 8, 32)], 0, 200, [[small], [small]]),
    ("an emoji alone in a line", [("H\n🧩\nH", 8, 32)], 0, 200, [[small], [small, face], [small]]),
    ("a wrapped larger word", [("H H H H ", 8, 32), ("H", 8, 64)], 2, 80, [[small], [small]]),
    ("runs without text", [("", 8, 32), ("", 8, 32)], 0, 200, [[small]]),
  ]
  var faults: [String] = []
  for (name, runs, clamp, width, fonts) in cases {
    var bytes: [UInt8] = []
    let records = runs.map { run in
      defer { bytes += Array(run.text.utf8) }
      var record = ExactSceneMeasureRun()
      (record.style.size, record.style.family) = (run.size, run.family)
      record.text_offset = UInt32(bytes.count)
      record.text_count = UInt32(run.text.utf8.count)
      return record
    }
    var p = ExactSceneMeasureParagraph()
    p.strut = records[0].style
    p.whitespace = SceneKernelWhiteSpace.prewrap.rawValue
    p.clamp = clamp
    let boxes = fonts.map(box)
    let height = Float(boxes.reduce(0) { $0 + $1.above + $1.below })
    var main = ExactSceneMetrics()
    let worker = records.withUnsafeBufferPointer { runs in
      bytes.withUnsafeBufferPointer { bytes in
        measureStyledTextMac(
          runs.baseAddress, runs.count, &p, bytes.baseAddress ?? UnsafePointer(bitPattern: 1),
          bytes.count, width, &main)
        return WorkerCoreTextMeasurer().measure(runs, p, bytes, width)
      }
    }
    for (where_, m) in [("main thread", main), ("off-main", worker)] {
      if where_ == "off-main" && bytes.isEmpty { continue }
      if m.height != height || m.baseline != Float(boxes[0].above) {
        faults.append(
          "\(where_): lines of \(name) measured \(m.height) at \(m.baseline), not \(height)")
      }
    }
  }

  // One worker measures the same text as a label, an input and a text area. The lines of an editor
  // have the height of its own font.
  let worker = WorkerCoreTextMeasurer()
  for text in ["H 🧩", "H\n🧩\nH"] {
    let bytes = Array(text.utf8)
    var run = ExactSceneMeasureRun()
    (run.style.size, run.style.family, run.text_count) = (32, 8, UInt32(bytes.count))
    let lines = text.split(separator: "\n")
    for field: UInt32 in [0, 1, 2, 0] {
      let boxes = lines.map { box(field == 0 && $0.contains("🧩") ? [small, face] : [small]) }
      let height = Float(boxes.reduce(0) { $0 + $1.above + $1.below })
      var p = ExactSceneMeasureParagraph()
      (p.strut, p.field) = (run.style, field)
      p.whitespace = SceneKernelWhiteSpace.prewrap.rawValue
      var main = ExactSceneMetrics()
      let off = withUnsafePointer(to: run) { runs in
        bytes.withUnsafeBufferPointer { bytes in
          measureStyledTextMac(runs, 1, &p, bytes.baseAddress, bytes.count, 200, &main)
          return worker.measure(UnsafeBufferPointer(start: runs, count: 1), p, bytes, 200)
        }
      }
      for (where_, m) in [("main thread", main), ("off-main", off)]
      where m.height != height || m.baseline != Float(boxes[0].above) {
        faults.append(
          "\(where_): field \(field) of \(text.debugDescription) measured \(m), not \(height)")
      }
    }
  }
  return faults
}
