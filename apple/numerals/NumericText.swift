import SwiftUI

// The native label owns layout and speech. SwiftUI sees successive strings
// at the same identity and matches their digits, including leading zeroes.
struct NumericText: View {
  let text: String
  let font: Font
  let ink: Color
  let alignment: Alignment
  let countdown: Bool
  let previous: String?
  var reduceMotion: Bool

  var baseline: CGFloat? = nil

  var rolls: Bool { !reduceMotion && previous != nil && previous != text }
  static func value(_ text: String, locale: Locale = .current) -> Double? {
    guard let start = text.firstIndex(where: { $0.isWholeNumber }) else { return nil }
    let sign = text[..<start].last
    var digits = sign == "-" || sign == "−" ? "-" : ""
    var fraction = false
    for character in text[start...] {
      if let digit = character.wholeNumberValue {
        digits += String(digit)
      } else if !fraction && String(character) == locale.decimalSeparator {
        fraction = true
        digits += "."
      } else if fraction || String(character) != locale.groupingSeparator {
        break
      }
    }
    guard let value = Double(digits), value.isFinite else { return nil }
    return value
  }

  var transition: ContentTransition {
    if !countdown, let number = Self.value(text) {
      if #available(iOS 17, macOS 14, *) { return .numericText(value: number) }
      return .numericText(countsDown: number < (previous.flatMap { Self.value($0) } ?? number))
    }
    return .numericText(countsDown: countdown)
  }

  var body: some View {
    Text(verbatim: text)
      .font(font)
      .foregroundStyle(ink)
      .lineLimit(1)
      .contentTransition(transition)
      .animation(rolls ? .default : nil, value: text)
      .alignmentGuide(.top) { line in
        baseline.map { line[.firstTextBaseline] - $0 } ?? line[.top]
      }
      .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: alignment)
      .accessibilityHidden(true)
  }
}
