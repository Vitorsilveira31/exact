import UIKit

extension MultilineLineHeightMain {
  static func faceOptions() {
    final class Label: TypographyLabel {
      var suppliedStyle: NSParagraphStyle?
      override var attributedText: NSAttributedString? {
        willSet {
          if let text = newValue, text.length > 0 {
            suppliedStyle =
              text.attribute(.paragraphStyle, at: 0, effectiveRange: nil)
              as? NSParagraphStyle
          }
        }
      }
    }
    let (view, label) = (SessionView(), Label())
    label.textColor = .black
    let format = UIGraphicsImageRendererFormat()
    format.scale = 2
    func ink(_ width: CGFloat) -> Int {
      label.bounds = CGRect(x: 0, y: 0, width: width, height: 30)
      let image = UIGraphicsImageRenderer(size: label.bounds.size, format: format).image { _ in
        label.drawText(in: label.bounds)
      }.cgImage!
      let bytes = [UInt8](image.dataProvider!.data! as Data)
      let pixel = image.bitsPerPixel / 8
      return (0..<image.height).reduce(0) { sum, y in
        (0..<image.width).reduce(sum) {
          $0 + Int(bytes[y * image.bytesPerRow + ($1 + 1) * pixel - 1])
        }
      } / 255
    }

    // The measurers and the label use the font's own capitals.
    func measured(_ text: String, _ numeric: UInt32, worker: Bool) -> CGFloat {
      let arena = Array(text.utf8)
      let style = ExactSceneResolvedStyle(size: 20, numeric: numeric)
      let run = [ExactSceneMeasureRun(style: style, text_count: UInt32(arena.count))]
      var (paragraph, out) = (ExactSceneMeasureParagraph(strut: style), ExactSceneMetrics())
      run.withUnsafeBufferPointer { run in
        arena.withUnsafeBufferPointer { bytes in
          if worker {
            out = WorkerCoreTextMeasurer().measure(run, paragraph, bytes, .infinity)
          } else {
            measureStyledText(
              run.baseAddress, 1, &paragraph, bytes.baseAddress, bytes.count, .infinity, &out)
          }
        }
      }
      return CGFloat(out.width)
    }
    let base = UIFont.systemFont(ofSize: 20)
    let small = [kLowerCaseType: kLowerCaseSmallCapsSelector]
    let all = small.merging([kUpperCaseType: kUpperCaseSmallCapsSelector]) { $1 }
    let tabular = all.merging([kNumberSpacingType: kMonospacedNumbersSelector]) { $1 }
    var widths: [CGFloat] = []
    for (numeric, features) in [(0, [:]), (2, small), (4, all), (5, tabular)] {
      let settings = features.map {
        [UIFontDescriptor.FeatureKey.type: $0.key, .selector: $0.value]
      }
      let font = UIFont(
        descriptor: base.fontDescriptor.addingAttributes([.featureSettings: settings]), size: 20)
      for text in ["Read Later 11 読む", "Read Later"] {
        let expected = (text as NSString).size(withAttributes: [.font: font]).width
        let style = ExactSceneResolvedStyle(size: 20, numeric: UInt32(numeric), ligatures: 2)
        let key = MeasurementFont(style, UnsafeBufferPointer(start: nil, count: 0))
        let combined = key.resolve()
        let width = (text as NSString).size(withAttributes: [.font: combined]).width
        check(abs(width - expected) < 1, "small capitals with ligatures disabled measure \(width)")
        for worker in [false, true] {
          let width = measured(text, UInt32(numeric), worker: worker)
          check(
            abs(width - expected) < 1,
            "small capitals \(numeric) of \(text) measure \(width), not \(expected)")
        }
        label.font = typographyFont(base, 0, UInt32(numeric))
        view.applyTypography(label, 1, text: text)
        let shown = label.sizeThatFits(CGSize(width: 1000, height: 100)).width
        check(
          abs(shown - expected) < 1,
          "small capitals \(numeric) of \(text) draw \(shown), not \(expected)")
        check(label.text == text, "small capitals change the text to \(label.text ?? "none")")
        widths.append(expected)
      }
    }
    check(widths[3] > widths[1] + 2 && widths[5] < widths[3] - 1, "the fixture has no capitals")

    // A line that misses its box by a little keeps every letter.
    label.font = .systemFont(ofSize: 17)
    let natural = ("Wednesday" as NSString).size(withAttributes: [.font: label.font!]).width
    view.snapshot!.style.whitespace = SceneKernelWhiteSpace.nowrap.rawValue
    view.snapshot!.style.overflow = SceneKernelTextOverflow.ellipsis.rawValue
    func drawn(_ tightening: UInt32, _ width: CGFloat, spacing: Float = 0) -> Int {
      view.snapshot!.style.numeric = tightening << 4
      view.snapshot!.style.spacing = spacing
      view.applyTypography(label, 1, text: "Wednesday")
      return ink(width)
    }
    let whole = drawn(0, natural + 10)
    func keeps(_ ink: Int) -> Bool { abs(ink - whole) * 50 < whole }
    // One label takes each value after another.
    for (tightening, kept) in [(UInt32(0), false), (2, true), (1, false), (2, true), (0, false)] {
      let ink = drawn(tightening, natural - 1.5)
      check(keeps(ink) == kept, "tightened \(tightening) draws \(ink) of \(whole)")
    }
    check(!keeps(drawn(2, natural / 2)), "tightened letters fit in half the room")
    check(keeps(drawn(2, natural + 10)), "tightened letters change a line that fits")

    for value: UInt32 in [1, 2, 1, 2] {
      _ = drawn(value, natural, spacing: 0.25)
      check(
        label.suppliedStyle?.allowsDefaultTighteningForTruncation == (value == 2),
        "tightened style \(value)")
    }
    view.resetRecycledTypography(label)
    check(!label.allowsDefaultTighteningForTruncation, "tightened after recycling")

    // A symbol takes the filled form that the system has.
    let load = { (name: String) in UIImage(systemName: name).map { _ in name } }
    for (name, expected) in [
      ("star", "star"), ("star+fill", "star.fill"), ("wifi+fill", "wifi"),
      ("folder.badge.plus+fill", "folder.fill.badge.plus"), ("no.such.symbol+fill", nil),
    ] as [(String, String?)] {
      let found = symbolNamed(name, load)
      check(found == expected, "symbol \(name) is \(found ?? "none")")
    }
    let host = SessionView()
    host.snapshot!.style.numeric = 65
    let type = textBoxType(host, 1, TypographyLabel.self)
    guard let number = type.init() as? NumericLabel else {
      check(false, "numeric presenter missing")
      return
    }
    host.views[1] = number
    number.font = .monospacedDigitSystemFont(ofSize: 24, weight: .regular)
    func update(_ value: String, _ previous: String?) -> CGFloat {
      number.isAccessibilityElement = true
      number.accessibilityLabel = "Goal \(value)"
      host.applyTypography(number, 1, text: value)
      number.bounds.size = number.sizeThatFits(CGSize(width: 320, height: 100))
      number.layoutIfNeeded()
      let digits = number.digits!
      check(
        digits.rootView.previous == previous && digits.rootView.text == value,
        "numeric update \(value)")
      check(
        number.isAccessibilityElement && number.accessibilityLabel == "Goal \(value)"
          && digits.view.accessibilityElementsHidden,
        "numeric speech")
      return number.bounds.width
    }
    for (text, value) in [
      ("$100", 100.0), ("1,000", 1000), ("99%", 99), ("−12.5 of 20", -12.5), ("01:00", 1),
    ] {
      check(NumericText.value(text, locale: Locale(identifier: "en_US")) == value, text)
    }
    check(NumericText.value("-1.234,5", locale: Locale(identifier: "de_DE")) == -1234.5, "decimal")
    check(NumericText.value("none") == nil, "no digits")
    let two = update("99", nil)
    let first = number.digits!
    check(!first.rootView.rolls, "numeric mount")
    let three = update("100", "99")
    check(three > two && update("101", "100") == three, "numeric width")
    check(first === number.digits, "numeric identity")
    check(update("100", "101") == three, "numeric reversal")
    host.snapshot!.style.numeric = 129
    _ = update("102", "100")
    check(first.rootView.countdown && tightens(129) == nil, "numeric countdown")
    var reduced = first.rootView
    reduced.reduceMotion = true
    check(!reduced.rolls, "numeric reduced motion")
    host.resetRecycledTypography(number)
    _ = update("8", nil)
    check(number.digits !== first, "numeric reuse")
    print("FACE_OPTIONS_PASSED")
    exit(0)
  }
}
