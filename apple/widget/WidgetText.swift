// One set of lines serves the layout and the drawing (LLP 1126.000 D5).
import CoreText
import UIKit

struct WidgetFont: Equatable, Sendable {
  var size: CGFloat
  var weight: UInt32 = 0
  var family: UInt32 = 0
  var italic = false
  var tabular = false

  var resolved: UIFont {
    let weights: [UIFont.Weight] = [
      .ultraLight, .thin, .light, .regular, .medium, .semibold, .bold, .heavy, .black,
    ]
    let face = weight == 0 ? .regular : weights[min(8, max(0, Int((weight + 50) / 100) - 1))]
    // The ids of the generic families in contract/lower/src/fonts.rs.
    let font =
      family == 5 || family == 6
      ? UIFont.monospacedSystemFont(ofSize: size, weight: face)
      : UIFont.systemFont(ofSize: size, weight: face)
    var descriptor = font.fontDescriptor
    switch family {
    case 3, 4: descriptor = descriptor.withDesign(.serif) ?? descriptor
    case 7: descriptor = descriptor.withDesign(.rounded) ?? descriptor
    default: break
    }
    if tabular {
      let digits: [UIFontDescriptor.FeatureKey: Int] = [
        .type: kNumberSpacingType, .selector: kMonospacedNumbersSelector,
      ]
      descriptor = descriptor.addingAttributes([.featureSettings: [digits]])
    }
    if italic {
      let traits = descriptor.symbolicTraits.union(.traitItalic)
      descriptor = descriptor.withSymbolicTraits(traits) ?? descriptor
    }
    return UIFont(descriptor: descriptor, size: size)
  }
}

private func widgetWords(_ text: String) -> [String] {
  text.split(whereSeparator: { " \n\t\r".contains($0) }).map(String.init)
}

struct WidgetLines: Sendable {
  var texts: [String] = []
  var width: CGFloat = 0
}

/// Break `text` to `width`. With a clamp, the last line holds all the rest, which the view cuts.
func widgetLines(
  _ text: String, _ font: UIFont, spacing: CGFloat, width: CGFloat, clamp: Int, wraps: Bool
) -> WidgetLines {
  let words = widgetWords(text)
  let run = NSAttributedString(
    string: words.joined(separator: " "), attributes: [.font: font, .kern: spacing])
  let setter = CTTypesetterCreateWithAttributedString(run)
  var lines = WidgetLines()
  var start = 0
  while start < run.length {
    let rest = run.length - start
    let last = !wraps || lines.texts.count + 1 == clamp
    let fitting = max(1, CTTypesetterSuggestLineBreak(setter, start, Double(max(0, width))))
    let count = last ? rest : min(rest, fitting)
    let line = CTTypesetterCreateLine(setter, CFRange(location: start, length: count))
    let advance =
      CTLineGetTypographicBounds(line, nil, nil, nil) - CTLineGetTrailingWhitespaceWidth(line)
    lines.width = max(lines.width, last ? min(advance, width) : advance)
    let range = NSRange(location: start, length: count)
    let piece = (run.string as NSString).substring(with: range)
    lines.texts.append(piece.trimmingCharacters(in: .whitespaces))
    start += count
  }
  return lines
}

/// The layout asks for the size of one text.
func measureWidgetText(
  _ runs: UnsafePointer<ExactSceneMeasureRun>?, _ count: Int,
  _ paragraph: UnsafePointer<ExactSceneMeasureParagraph>?, _ bytes: UnsafePointer<UInt8>?,
  _ length: Int, _ offer: Float, _ out: UnsafeMutablePointer<ExactSceneMetrics>?
) {
  guard let paragraph = paragraph?.pointee, let out, count == 1, let run = runs?.pointee else {
    return
  }
  let arena = UnsafeBufferPointer(start: bytes, count: length)
  let range = Int(run.text_offset)..<Int(run.text_offset + run.text_count)
  let text = String(decoding: arena[range], as: UTF8.self)
  let style = run.style
  let font = WidgetFont(
    size: CGFloat(style.size), weight: style.weight, family: style.family,
    italic: style.slant == SceneKernelFontStyle.italic.rawValue,
    tabular: style.numeric == SceneKernelFontVariantNumeric.tabularnums.rawValue
  ).resolved
  let wraps = paragraph.whitespace == SceneKernelWhiteSpace.normal.rawValue
  // Infinity asks for the widest box and negative zero for the narrowest (Session.h).
  var fit = offer.isFinite ? CGFloat(offer) : .greatestFiniteMagnitude
  if offer == 0 && offer.sign == .minus {
    let words = wraps ? widgetWords(text) : [text]
    let widths = words.map { word in
      widgetLines(
        word, font, spacing: CGFloat(style.spacing), width: .greatestFiniteMagnitude, clamp: 1,
        wraps: false
      ).width
    }
    fit = widths.max() ?? 0
  }
  let lines = widgetLines(
    text, font, spacing: CGFloat(style.spacing), width: fit, clamp: Int(paragraph.clamp),
    wraps: wraps)
  let height = style.line_height_set == 0 ? font.lineHeight : CGFloat(style.line_height)
  out.pointee = ExactSceneMetrics(
    width: Float(ceil(lines.width)), height: Float(height * CGFloat(max(1, lines.texts.count))),
    baseline: Float((height - font.lineHeight) / 2 + font.ascender))
}
