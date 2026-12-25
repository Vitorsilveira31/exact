// The pixels of inline backgrounds in a label.
let inlinePillKey = NSAttributedString.Key("ExactInlinePill")
func drawsItsOwnText(_: UIView) -> Bool { false }

/// A part of a pill in one line, in points, and whether its upper corners are round.
struct PillPart {
  let box: CGRect
  let left, right: Bool
}

extension MultilineLineHeightMain {
  static func pills(
    _ runs: [(String, UInt32)], width: CGFloat, lines: Int = 0, alignment: NSTextAlignment = .left,
    radius: CGFloat = 4, ellipsis: Bool = false
  ) -> [PillPart?] {
    let (body, mono) = pillFonts()
    let text = NSMutableAttributedString()
    for (string, id) in runs {
      var attributes = lineAttributes(
        id == 0 ? body : string == "tall" ? mono.withSize(16) : mono, 22, alignment,
        ellipsis ? .byTruncatingTail : .byWordWrapping, 0,
        .natural)
      if id > 0 {
        attributes[inlinePillKey] = InlinePill(id, .red, radius: radius)
      }
      text.append(NSAttributedString(string: string, attributes: attributes))
    }
    let label = TypographyLabel(frame: CGRect(x: 0, y: 0, width: width, height: 500))
    label.numberOfLines = lines
    label.lineBreakMode = ellipsis ? .byTruncatingTail : .byWordWrapping
    label.attributedText = text
    label.frame.size.height = label.sizeThatFits(CGSize(width: width, height: 500)).height
    let format = UIGraphicsImageRendererFormat()
    let scale = max(1, label.traitCollection.displayScale)
    (format.scale, format.preferredRange) = (scale, .standard)
    let image = UIGraphicsImageRenderer(bounds: label.bounds, format: format).image {
      label.layer.render(in: $0.cgContext)
    }.cgImage!
    var bytes = [UInt8](repeating: 0, count: image.width * image.height * 4)
    CGContext(
      data: &bytes, width: image.width, height: image.height, bitsPerComponent: 8,
      bytesPerRow: image.width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
      .draw(image, in: CGRect(x: 0, y: 0, width: image.width, height: image.height))
    func red(_ x: Int, _ y: Int) -> Bool {
      let at = (y * image.width + x) * 4
      return bytes[at] > 230 && bytes[at + 1] < 60
    }
    let height = Int(22 * scale)
    return (0..<Int(label.bounds.height / 22)).map { line in
      var box = CGRect.null
      for y in line * height..<min(image.height, line * height + height) {
        for x in 0..<image.width where red(x, y) {
          box = box.union(CGRect(x: x, y: y, width: 1, height: 1))
        }
      }
      guard !box.isNull else { return nil }
      for y in [Int(box.minY) - 1, Int(box.maxY)] where (0..<image.height).contains(y) {
        let at = (y * image.width + Int(box.midX)) * 4
        check(bytes[at] <= 128, "soft edge in line \(line)")
      }
      return PillPart(
        box: CGRect(
          x: box.minX / scale, y: box.minY / scale - CGFloat(line) * 22, width: box.width / scale,
          height: box.height / scale),
        left: !red(Int(box.minX), Int(box.minY)), right: !red(Int(box.maxX) - 1, Int(box.minY)))
    }
  }
  static func pillFonts() -> (UIFont, UIFont) {
    (.systemFont(ofSize: 14), .monospacedSystemFont(ofSize: 13, weight: .regular))
  }

  static func inlinePills() {
    let mono = pillFonts().1
    func width(_ text: String) -> CGFloat {
      (text as NSString).size(withAttributes: [.font: mono]).width
    }
    func near(_ a: CGFloat, _ b: CGFloat) -> Bool { abs(a - b) <= 1 }
    // "Run exact check and then" / "exact build macos --" / "release now"
    let runs: [(String, UInt32)] = [
      ("Run ", 0), ("exact check", 1), (" and then ", 0), ("exact build macos --release", 2),
      (" now", 0),
    ]
    for alignment in [NSTextAlignment.left, .center] {
      let parts = pills(runs, width: 190, alignment: alignment)
      check(parts.count == 3, "pill lines \(parts)")
      for (part, (text, left, right)) in zip(
        parts,
        [
          ("exact check", true, true), ("exact build macos --", true, false),
          ("release", false, true),
        ])
      {
        check(part != nil, "a line without its pill \(parts)")
        let part = part!
        check(near(part.box.width, width(text)), "pill width \(part) for \(text)")
        check(abs(part.box.height - mono.ascender + mono.descender) <= 0.25, "pill height \(part)")
        check(part.left == left && part.right == right, "pill corners \(part) for \(text)")
      }
      let start = alignment == .left ? 0 : (190 - width("exact build macos --")) / 2
      check(near(parts[1]!.box.minX, start), "pill start \(parts[1]!)")
    }
    let short = pills(runs, width: 190, lines: 2, ellipsis: true)
    check(short.count == 2 && short[1] != nil, "shortened pill \(short)")
    check(
      short[1]!.box.maxX > width("exact build macos") && short[1]!.box.maxX < 190 - 8,
      "shortened pill end \(short)")
    check(short[1]!.left && !short[1]!.right, "shortened pill corners \(short)")
    let hidden = pills(
      [("A first line that is wider than its label ", 0), ("exact", 1)], width: 190, lines: 1,
      ellipsis: true)
    check(hidden.allSatisfy { $0 == nil }, "hidden pill \(hidden)")
    // Lines can also be hidden without an ellipsis.
    let clamped = pills(runs, width: 190, lines: 2)
    check(
      clamped.count == 2 && near(clamped[1]!.box.width, width("exact build macos --"))
        && clamped[1]!.left && !clamped[1]!.right, "clamped pill \(clamped)")
    let hebrew = pills([("שלום עולם טוב מאוד", 1), (" ועוד", 0)], width: 110, alignment: .right)
    check(
      hebrew.count == 2 && hebrew[0]?.left == false && hebrew[0]?.right == true
        && hebrew[1]?.left == true && hebrew[1]?.right == false,
      "right-to-left pill \(hebrew)")
    let space = pills([("exact build macos", 1)], width: 110)
    check(
      space.count == 2 && near(space[0]!.box.width, width("exact build"))
        && near(space[1]!.box.width, width("macos")), "space at a wrap \(space)")
    // One box for the element, so its first letters stand in a corner of the tall one.
    let mixed = pills([("small", 1), ("tall", 1)], width: 190, radius: 0)
    let tall = mono.withSize(16)
    check(
      mixed.count == 1 && abs(mixed[0]!.box.height - tall.ascender + tall.descender) <= 0.25
        && !mixed[0]!.left && !mixed[0]!.right, "two font sizes \(mixed)")
    print("INLINE_PILLS_PASSED")
    exit(0)
  }
}
