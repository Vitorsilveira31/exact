import CoreText
import ExactAppModules

import enum ExactModules.ModuleCallError

#if os(iOS)
  import UIKit
  typealias Ink = UIColor
  typealias BodyFont = UIFont
#else
  import AppKit
  typealias Ink = NSColor
  typealias BodyFont = NSFont
#endif

final class ReadingTextModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Sentence.tag: Sentence.factory { _, events in Sentence(events: events) }]
  }
}

private struct Part {
  let id: String
  let range: NSRange
}

private struct Document {
  var text = ""
  var bases: [Part] = []
  var spans: [Part] = []
  var readings: [(Part, String)] = []

  init(_ runs: [ReadingRun]) throws {
    var start = 0
    for run in runs {
      let length = run.base.utf16.count
      text += run.base
      let base = Part(id: run.id, range: NSRange(location: start, length: length))
      bases.append(base)
      if let ruby = run.reading, !ruby.isEmpty, length > 0 { readings.append((base, ruby)) }
      defer { start += length }
      guard !run.spans.isEmpty else { continue }
      var edges = Set(run.base.indices.map { $0.utf16Offset(in: run.base) })
      edges.insert(length)
      var last = 0
      for span in run.spans.sorted(by: { $0.start < $1.start }) {
        guard let a = Int(exactly: span.start), let b = Int(exactly: span.end),
          a >= last, b > a, edges.contains(a), edges.contains(b)
        else {
          throw ModuleCallError.invalidArgument(
            field: "spans",
            detail:
              "Give span \(span.id) of run \(run.id) whole characters in UTF-16 offsets without overlap."
          )
        }
        spans.append(Part(id: span.id, range: NSRange((start + a)..<(start + b))))
        last = b
      }
    }
  }
}

final class Sentence: LocalReadingText_ReadingText {
  private let page = ReadingView()
  private var props: Props?
  private var document: Document?
  private var body: BodyFont?
  private var reported = CGSize.zero
  private var marks: [Part] = []
  private var color: Ink?
  override var view: ExactNativeView { page }
  #if os(macOS)
    override var keyView: NSView? { page.text }
  #endif

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    page.prepare(self)
  }

  override func update(_ next: Props) throws {
    guard next.scale > 0, next.scale <= 1 else {
      throw ModuleCallError.invalidArgument(
        field: "scale", detail: "Use a number above 0 and up to 1.")
    }
    let fill = try next.highlightColor.map(highlight)
    let replace = props?.runs != next.runs
    if replace { document = try Document(next.runs) }
    let restyle = replace || props?.scale != next.scale
    let reveal = restyle || props?.revealed != next.revealed
    props = next
    guard let document else { return }
    let marked = Set(next.highlighted ?? [])
    marks = (document.bases + document.spans).filter { marked.contains($0.id) }
    color = fill
    if restyle { style(replace: replace) } else if reveal { annotate() }
    page.refresh()
  }

  private func style(replace: Bool) {
    guard let document, let props else { return }
    let font = page.bodyFont
    body = font
    let paragraph = NSMutableParagraphStyle()
    // TextKit reserves the horizontal advance of ruby but uses the base font for line height.
    let room = document.readings.isEmpty ? 0 : ceil((font.ascender - font.descender) * props.scale)
    paragraph.lineSpacing = room
    page.inset(room)
    let storage = page.storage
    if replace { page.clearSelection() }
    storage.beginEditing()
    if replace { storage.mutableString.setString(document.text) }
    storage.setAttributes(
      [.font: font, .foregroundColor: page.ink, .paragraphStyle: paragraph],
      range: NSRange(location: 0, length: storage.length))
    annotate()
    storage.endEditing()
  }

  private func annotate() {
    guard let document, let props else { return }
    let visible = Set(props.revealed)
    let storage = page.storage
    storage.beginEditing()
    var spoken: [String] = []
    for (base, reading) in document.readings {
      var attributes: [CFString: Any] = [kCTRubyAnnotationSizeFactorAttributeName: props.scale]
      if visible.contains(base.id) {
        spoken.append("\((document.text as NSString).substring(with: base.range)) \(reading)")
      } else {
        attributes[kCTForegroundColorAttributeName] = Ink.clear.cgColor
      }
      let ruby = CTRubyAnnotationCreateWithAttributes(
        .auto, .auto, .before, reading as CFString, attributes as CFDictionary)
      storage.addAttribute(
        NSAttributedString.Key(kCTRubyAnnotationAttributeName as String),
        value: ruby, range: base.range)
    }
    storage.endEditing()
    page.describe(spoken.isEmpty ? nil : spoken.joined(separator: ", "))
  }

  func layout() {
    guard page.bounds.width > 0 else { return }
    if body != page.bodyFont { style(replace: false) }
    let size = CGSize(width: page.bounds.width, height: max(1, ceil(page.measuredHeight)))
    if reported != size {
      reported = size
      events.intrinsicSize(size)
    }
  }

  private func boxes(_ part: Part, _ visit: (CGRect) -> Void) {
    guard let manager = page.text.textLayoutManager,
      let a = manager.location(manager.documentRange.location, offsetBy: part.range.location),
      let b = manager.location(a, offsetBy: part.range.length),
      let range = NSTextRange(location: a, end: b)
    else { return }
    manager.enumerateTextSegments(in: range, type: .standard, options: .rangeNotRequired) {
      _, rect, _, _ in
      visit(rect.offsetBy(dx: self.page.origin.x, dy: self.page.origin.y))
      return true
    }
  }

  func draw(_ context: CGContext, accent: Ink) {
    guard !marks.isEmpty, let font = body else { return }
    context.setFillColor((color ?? accent.withAlphaComponent(0.25)).cgColor)
    for part in marks {
      boxes(part) { rect in
        context.addRect(
          CGRect(
            x: rect.minX, y: rect.midY - font.pointSize / 2, width: rect.width,
            height: font.pointSize))
      }
    }
    context.fillPath()
  }

  func span(at point: CGPoint) -> String? {
    guard let document else { return nil }
    for span in document.spans {
      var hit = false
      boxes(span) { hit = hit || $0.contains(point) }
      if hit { return span.id }
    }
    return nil
  }
}

private func highlight(_ raw: String) throws -> Ink {
  let value = raw.lowercased().trimmingCharacters(in: .whitespacesAndNewlines)
  func hex(_ text: String) -> Ink? {
    let digits = text.trimmingCharacters(in: .whitespacesAndNewlines)
    guard digits.first == "#", [4, 5, 7, 9].contains(digits.count),
      digits.dropFirst().allSatisfy(\.isHexDigit)
    else { return nil }
    var bytes = String(digits.dropFirst())
    if bytes.count < 6 { bytes = bytes.map { "\($0)\($0)" }.joined() }
    guard let rgba = UInt32(bytes + (bytes.count == 6 ? "ff" : ""), radix: 16) else { return nil }
    func component(_ shift: Int) -> CGFloat { CGFloat((rgba >> shift) & 255) / 255 }
    return Ink(red: component(24), green: component(16), blue: component(8), alpha: component(0))
  }
  if let single = hex(value) { return single }
  let pair = value.dropFirst("light-dark(".count).dropLast().components(separatedBy: ",")
  guard value.hasPrefix("light-dark("), value.hasSuffix(")"), pair.count == 2,
    let light = hex(pair[0]), let dark = hex(pair[1])
  else {
    throw ModuleCallError.invalidArgument(
      field: "highlightColor",
      detail: "Use a hex color or light-dark() with two hex colors.")
  }
  #if os(iOS)
    return Ink { $0.userInterfaceStyle == .dark ? dark : light }
  #else
    return Ink(name: nil) { $0.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua ? dark : light }
  #endif
}
