import CoreText
import UIKit

/// The title of a valid ISO day, as `PickerValue` gives it. The layout worker calls this while the
/// main thread uses the shared formatters of `PickerValue`, so it reads the day without one.
func dateTitle(_ text: String, _ locale: Locale) -> String? {
  let bytes = Array(text.utf8)
  guard bytes.count == 10, bytes[4] == 0x2D, bytes[7] == 0x2D else { return nil }
  func number(_ range: Range<Int>) -> Int? {
    bytes[range].reduce(0) { sum, byte in
      guard let sum, (0x30...0x39).contains(byte) else { return nil }
      return sum * 10 + Int(byte) - 0x30
    }
  }
  guard let year = number(0..<4), let month = number(5..<7), let day = number(8..<10) else {
    return nil
  }
  // ISO days are proleptic. Foundation's calendar gives a Julian century year a leap day.
  if month == 2, day == 29, year % 100 == 0, year % 400 != 0 { return nil }
  var calendar = Calendar(identifier: .gregorian)
  calendar.locale = locale
  // The calendar moves a day that no month, time zone or change from the Julian calendar has.
  guard let date = calendar.date(from: DateComponents(year: year, month: month, day: day)) else {
    return nil
  }
  let shown = calendar.dateComponents([.era, .year, .month, .day], from: date)
  guard shown.era == 1, shown.year == year, shown.month == month, shown.day == day else {
    return nil
  }
  return date.formatted(
    Date.FormatStyle(
      date: .abbreviated, time: .omitted, locale: locale, calendar: calendar,
      timeZone: calendar.timeZone))
}

/// Capture the calendar glyph and the title insets in the same generation as sized buttons.
/// Only Foundation formats the live value on the worker.
final class DateMetrics {
  private struct Face {
    let attributes: [NSAttributedString.Key: Any]
    let lineHeight, leading: CGFloat
    let extra: CGSize
    let baseline: CGFloat
  }

  private let buttons: CaptionSnapshot
  private let empty: CGSize
  private let faces: [String: Face]
  private let scale: CGFloat
  private let locale: Locale

  @MainActor
  init?(
    faces requested: [ButtonFace: [String]], traits: UITraitCollection, symbols: [String: UIImage]
  ) {
    let traits = textSizeTraits(traits)
    guard let buttons = CaptionSnapshot(faces: requested, traits: traits, symbols: symbols) else {
      return nil
    }
    self.buttons = buttons
    let locale = Locale.current
    self.locale = locale
    let scale = traits.displayScale
    self.scale = scale
    var captured = [String: Face]()
    var icon = CGSize.zero
    traits.performAsCurrent {
      let button = UIButton(type: .system)
      func applyTraits(_ view: UIView) {
        if #available(iOS 17, *) {
          view.traitOverrides.preferredContentSizeCategory = traits.preferredContentSizeCategory
          view.traitOverrides.legibilityWeight = traits.legibilityWeight
          view.traitOverrides.displayScale = traits.displayScale
          view.updateTraitsIfNeeded()
        }
      }
      applyTraits(button)
      @MainActor func fit(_ title: String?) -> CGSize {
        button.configuration = dateConfiguration(title)
        button.updateConfiguration()
        // Without a window the symbol does not take the text size of its button.
        if title == nil, let symbol = button.imageView { applyTraits(symbol) }
        let size = button.sizeThatFits(CGSize(width: 4096, height: 4096))
        button.bounds.size = size
        button.setNeedsLayout()
        button.layoutIfNeeded()
        return size
      }
      icon = fit(nil)
      for tag in dateLanguages {
        let language = tag.isEmpty ? locale : Locale(identifier: tag)
        let size = fit(dateTitle("2000-09-28", language))
        guard let label = button.titleLabel, let font = label.font else { return }
        let paragraph = NSMutableParagraphStyle()
        paragraph.lineBreakStrategy = label.lineBreakStrategy
        captured[tag] = Face(
          attributes: [.font: font, .paragraphStyle: paragraph.copy()],
          lineHeight: CTFontGetAscent(font) + CTFontGetDescent(font),
          leading: max(0, CTFontGetLeading(font)),
          extra: CGSize(
            width: ((size.width - label.bounds.width) * scale).rounded() / scale,
            height: size.height - label.bounds.height),
          baseline: label.convert(CGPoint.zero, to: button).y + font.ascender)
      }
    }
    guard captured.count == dateLanguages.count else { return nil }
    faces = captured
    empty = icon
  }

  func symbolSize(_ role: UnsafeBufferPointer<UInt8>) -> CGSize? { buttons.symbolSize(role) }

  func measure(
    _ face: ButtonFace, titleBytes: UnsafeBufferPointer<UInt8>, symbol: CGSize, width: Int32
  ) -> (size: CGSize, baseline: CGFloat)? {
    guard face.style == 0 else {
      return buttons.measure(face, titleBytes: titleBytes, symbol: symbol, width: width)
    }
    let tag = String(decoding: titleBytes.prefix(Int(face.size)), as: UTF8.self)
    let value = String(decoding: titleBytes.dropFirst(Int(face.size)), as: UTF8.self)
    guard let title = dateTitle(value, tag.isEmpty ? locale : Locale(identifier: tag)) else {
      return (empty, empty.height)
    }
    guard let metrics = faces[tag] ?? faces[""],
      let label = ButtonSnapshot.fit(
        NSAttributedString(string: title, attributes: metrics.attributes),
        chrome: metrics.extra.width, lineHeight: metrics.lineHeight, leading: metrics.leading,
        width: width, scale: scale)
    else { return nil }
    return (
      CGSize(
        width: label.width + metrics.extra.width, height: label.height + metrics.extra.height),
      metrics.baseline
    )
  }
}
