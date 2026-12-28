// Draws both fixtures with the host's own view, as Core Animation shows it on a screen, and compares
// each state with the browser's ink in `pixels.txt` and `ring.txt`.
import QuartzCore

let (width, height, scale) = (240, 180, 2)

func read(_ path: String) -> Data { try! Data(contentsOf: URL(fileURLWithPath: path)) }
func lines(_ path: String) -> [Substring] {
  String(decoding: read(path), as: UTF8.self).split(separator: "\n")
}
/// The text of the scene row of a shape: its outline, then its dash list after a `;`.
func text(_ values: [String], _ record: VectorRecord, _ node: Int) -> String {
  func value(_ what: Int) -> String? {
    let index = record.rows.indices.first {
      record.boundShapes[$0] == node && Int(record.rows[$0].what) == what
    }
    return index.map { values[$0] }
  }
  let outline = value(3).map { read("outline\($0)").base64EncodedString() } ?? ""
  let list = value(8) ?? ""
  return list.isEmpty ? outline : outline + ";" + list
}
func number(_ value: String) -> CGFloat { CGFloat(Double(value)!) }

#if targetEnvironment(macCatalyst)
  @MainActor func makeView(_ data: Data) -> VectorView {
    let view = VectorView(record: try! VectorRecord.decode(data, at: 12).0)
    view.frame = CGRect(x: 0, y: 0, width: width, height: height)
    return view
  }

  @MainActor func show(_ values: [String], in view: VectorView, _ record: VectorRecord) {
    for (index, row) in record.rows.enumerated() {
      let node = record.boundShapes[index]!
      switch row.what {
      case 3: view.setPath(node, wire: text(values, record, node))
      case 8: view.setDashes(node, text(values, record, node))
      default: view.setMetric(index, value: number(values[index]))
      }
    }
    view.layoutIfNeeded()
  }

  @MainActor func drawing(_ view: VectorView) -> CALayer { view.layer }
#else
  @MainActor func makeView(_ data: Data) -> SceneVectorView {
    let view = SceneVectorView(frame: CGRect(x: 0, y: 0, width: width, height: height))
    let site = data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: 4, as: UInt32.self) }
    view.configure(
      site: site, store: MacVectorStore(data: data), currentLight: 0xff, currentDark: 0xff,
      hasCurrent: true, label: ""
    ) { _, _, _ in nil }
    return view
  }

  @MainActor func show(_ values: [String], in view: SceneVectorView, _ record: VectorRecord) {
    for (index, row) in record.rows.enumerated() {
      let node = record.boundShapes[index]!
      switch row.what {
      case 3: view.setPath(node, text(values, record, node))
      case 4: view.setRadius(node, number(values[index]))
      case 5: view.setStrokeWidth(node, number(values[index]))
      case 8: view.setDashes(node, text(values, record, node))
      default: view.setDashOffset(node, number(values[index]))
      }
    }
  }

  @MainActor func drawing(_ view: SceneVectorView) -> CALayer { view.layer!.sublayers![0] }
#endif

extension Screen {
  /// The blue channel of each pixel. The page is white and the ink black.
  func ink(_ drawing: CALayer) -> [UInt8] {
    let bytes = pixels(drawing)
    return stride(from: 0, to: bytes.count, by: 4).map { bytes[$0] }
  }
}

func shapes(_ layer: CALayer) -> [CAShapeLayer] {
  (layer.sublayers ?? []).flatMap { ($0 as? CAShapeLayer).map { [$0] } ?? shapes($0) }
}

struct Page {
  let name: String
  /// The browser's ink at the centres of squares 3 pixels wide: `#`, `.`, or `-` near an edge.
  let squares: [[Character]]

  /// The squares of a part of the page whose ink differs from the browser's.
  func differences(_ ink: [UInt8], x: Range<Int> = 0..<80, y: Range<Int> = 0..<60) -> [String] {
    y.flatMap { y in
      x.compactMap { x in
        let at = ((y * 3 + 1) * scale + 1) * width * scale + (x * 3 + 1) * scale + 1
        // At offset 1 the browser leaves a dot at the end of a curve, whose length it rounds.
        let browser = name == "offset 1" && x < 60 ? "." : squares[y][x]
        let ours: Character = ink[at] < 32 ? "#" : ink[at] > 223 ? "." : "-"
        if browser == "-" || browser == ours { return nil }
        return "\(name) at \(x),\(y): \(ours) for \(browser)"
      }
    }
  }
}

/// The browser's pages of a drawing, and its bound values: at first, then on each page.
struct Drawing {
  let name: String
  var pages: [Page] {
    let pixels = lines(name + "-pixels")
    return stride(from: 0, to: pixels.count, by: 61).map { start in
      Page(name: String(pixels[start]), squares: pixels[start + 1...start + 60].map(Array.init))
    }
  }
  var states: [[String]] {
    lines(name + "-rows").map {
      $0.split(separator: "|", omittingEmptySubsequences: false).map(String.init)
    }
  }

  /// Compares the drawing with the browser's. Each of the seeds is a change that must differ.
  @MainActor func compare(seeds: Int, on screen: Screen) {
    let (pages, states) = (pages, states)
    precondition(pages.count == 4 && states.count == 5)
    for seed in 0...seeds {
      let data = read("\(name)-\(seed)")
      let record = try! VectorRecord.decode(data, at: 12).0
      let view = makeView(data)
      show(states[0], in: view, record)
      var wrong: [String] = []
      var outlines: [CGPath] = []
      for (page, values) in zip(pages, states[1...]) {
        show(values, in: view, record)
        let layer = drawing(view)
        wrong += page.differences(screen.ink(layer)).prefix(4)
        let now = shapes(layer).map { $0.path! }
        if !outlines.isEmpty && !zip(outlines, now).allSatisfy({ $0 === $1 }) {
          wrong.append("\(page.name) drew new geometry")
        }
        outlines = now
      }
      if seed == 0 && name == "strokes" {
        let data = read("large-units")
        let record = try! VectorRecord.decode(data, at: 12).0
        let view = makeView(data)
        for page in pages {
          show([String(page.name.dropFirst("offset ".count))], in: view, record)
          let found = page.differences(screen.ink(drawing(view)), x: 0..<20, y: 20..<40)
          wrong += found.prefix(4).map { "large units, " + $0 }
        }
      }
      print(name, seed, wrong.isEmpty ? "matches the browser" : wrong.joined(separator: "; "))
      precondition(wrong.isEmpty == (seed == 0), "\(name) \(seed)")
    }
  }
}

@main struct Dashes {
  @MainActor static func main() {
    let screen = Screen(width: width, height: height, scale: scale)
    for (name, seeds) in zip(["strokes", "ring"], CommandLine.arguments[1...]) {
      Drawing(name: name).compare(seeds: Int(seeds)!, on: screen)
    }
  }
}
