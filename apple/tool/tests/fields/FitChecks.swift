import UIKit

/// Compares the size of each shrunk paragraph with the largest size at which UIKit's own lines fit
/// its box.
@MainActor final class FitChecks {
  private weak var host: SessionView?
  private var failures: [String] = []
  private var sizes: [String: CGFloat] = [:]

  init(_ host: SessionView) {
    self.host = host
    wait({ self.label("live").bounds.width == 200 }) { self.read() }
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private func label(_ name: String) -> UILabel { view(name) as? UILabel ?? UILabel() }

  private func check(_ holds: Bool, _ claim: String) {
    if !holds { failures.append(claim) }
  }

  /// Whether UIKit lays the words out in a box, with every word on one line.
  private func fits(_ label: UILabel, _ size: CGFloat, _ room: CGSize) -> Bool {
    let text = label.text ?? ""
    let font = label.font.withSize(size)
    let probe = UILabel()
    (probe.font, probe.text, probe.numberOfLines) = (font, text, 0)
    let all = probe.sizeThatFits(CGSize(width: room.width, height: 10_000))
    if label.numberOfLines > 0 {
      probe.numberOfLines = label.numberOfLines
      let shown = probe.sizeThatFits(CGSize(width: room.width, height: 10_000))
      if all.height > shown.height + 0.5 { return false }
    }
    // UIKit breaks Japanese between characters, and other text at its spaces.
    let latin = text.unicodeScalars.allSatisfy { $0.value < 0x250 }
    let words = latin ? text.split(whereSeparator: \.isWhitespace) : []
    let widest = words.map { ($0 as NSString).size(withAttributes: [.font: font]).width }.max()
    return all.height <= room.height + 0.5 && (widest ?? 0) <= room.width
  }

  private func fit(_ name: String, own: CGFloat, least: CGFloat, height: CGFloat = 10_000) {
    let label = label(name)
    let (size, room) = (label.font.pointSize, CGSize(width: label.bounds.width, height: height))
    sizes[name] = size
    check(size >= least && size <= own, "\(name) has the size \(size)")
    check(label.bounds.height <= height + 0.5, "\(name) is \(label.bounds.height) high")
    check(
      size == least || fits(label, size, room),
      "\(name) is cut off at \(size) in \(label.bounds)")
    check(
      size == own || !fits(label, min(own, size + 0.5), room),
      "\(name) has \(size) and fits at \(size + 0.5) in \(label.bounds)")
  }

  private func read() {
    for text in 0..<10 {
      for width in [120, 200] {
        fit("t\(text)-\(width)", own: 28, least: 7)
        fit("h\(text)-\(width)", own: 28, least: 7, height: 60)
      }
    }
    fit("live", own: 24, least: 6)
    fit("column", own: 32, least: 8, height: 80)
    runs()
    let first = label("live").font.pointSize
    press("box", { self.label("live").bounds.width == 140 }) {
      self.fit("live", own: 24, least: 6)
      self.check(self.label("live").font.pointSize < first, "a narrow box keeps \(first)")
      self.press("words", { self.label("live").text == "Short" }) {
        self.fit("live", own: 24, least: 6)
        self.check(self.label("live").font.pointSize == 24, "a short text stays small")
        self.finish()
      }
    }
  }

  /// The elements of a paragraph shrink by its share, and all of them stay in sight.
  private func runs() {
    let label = label("runs")
    guard let text = label.attributedText, text.length > 0 else {
      return check(false, "a paragraph with elements has no text")
    }
    var found: [CGFloat] = []
    text.enumerateAttribute(.font, in: NSRange(location: 0, length: text.length)) { font, _, _ in
      found.append((font as? UIFont)?.pointSize ?? 0)
    }
    sizes["runs"] = found.first
    check(
      found.count == 3 && found[0] == found[2] && found[0] < 24
        && abs(found[1] / found[0] - 1.5) < 0.01, "the elements have the sizes \(found)")
    let probe = UILabel()
    (probe.numberOfLines, probe.attributedText) = (0, text)
    let all = probe.sizeThatFits(CGSize(width: label.bounds.width, height: 10_000))
    check(all.height <= label.bounds.height + 1, "\(all) is cut off in \(label.bounds)")
  }

  private func press(
    _ name: String, _ ready: @escaping () -> Bool, _ next: @escaping () -> Void
  ) {
    (view(name) as? UIControl)?.sendActions(for: .touchUpInside)
    wait(ready, 80, next)
  }

  private func wait(
    _ ready: @escaping () -> Bool, _ attempts: Int = 80, _ next: @escaping () -> Void
  ) {
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
      if attempts == 0 || self.host?.acknowledgement == nil && ready() { return next() }
      self.wait(ready, attempts - 1, next)
    }
  }

  private func finish() {
    let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      .appendingPathComponent("fitting.json")
    try! JSONSerialization.data(withJSONObject: ["failures": failures, "sizes": sizes]).write(
      to: path, options: .atomic)
  }
}
