// A line that is too long and keeps both of its ends.
#if MIDDLE_ELLIPSIS
  @inline(__always) func cutsMiddle(_ overflow: UInt32) -> Bool { overflow == 2 }
#endif

extension MultilineLineHeightMain {
  static func middleEllipsis() {
    let (view, label) = (SessionView(), TypographyLabel())
    label.textColor = .black
    view.snapshot!.style.whitespace = SceneKernelWhiteSpace.nowrap.rawValue
    let format = UIGraphicsImageRendererFormat()
    format.scale = 1
    func drawn(_ text: String, _ size: CGFloat, _ width: CGFloat, middle: Bool = true) -> Data {
      view.snapshot!.style.overflow = middle ? 2 : 1
      label.font = .systemFont(ofSize: size)
      view.applyTypography(label, 1, text: text)
      label.bounds = CGRect(x: 0, y: 0, width: width, height: 30)
      return UIGraphicsImageRenderer(size: label.bounds.size, format: format).pngData { _ in
        label.drawText(in: label.bounds)
      }
    }
    // The two of each pair differ at their ends only. One label draws them all.
    let address = "https://example.org/courses/2026/autumn/materials/lesson-0"
    for (first, second) in [
      (address + "1.pdf", address + "2.pdf"),
      (
        "Holiday 👩‍👩‍👧‍👦 photos from the mountains 🏔️ and lakes 1.jpeg",
        "Holiday 👩‍👩‍👧‍👦 photos from the mountains 🏔️ and lakes 2.jpeg"
      ),
      (
        "תיקיית מסמכים ארוכה מאוד מאוד לשיעור הראשון.pdf",
        "תיקיית מסמכים ארוכה מאוד מאוד לשיעור השלישי.pdf"
      ),
    ] {
      for (size, width): (CGFloat, CGFloat) in [(16, 280), (16, 200), (22, 280), (22, 200)] {
        let place = "of \(first) at \(size) px in \(width) px"
        check(
          drawn(first, size, width, middle: false) == drawn(second, size, width, middle: false),
          "the last letters \(place) fit without a cut in the middle")
        let cut = drawn(first, size, width)
        check(cut != drawn(second, size, width), "the ending \(place) is hidden")
        check(label.text == second, "the label \(place) has \(label.text ?? "no text")")
      }
      check(
        drawn(first, 16, 900) == drawn(first, 16, 900, middle: false), "a line that fits is cut")
    }
    // A selection has the letters on both sides of the cut.
    _ = drawn(address + "1.pdf", 16, 200)
    let shown = SelectionLayout(label, shownText(label)!)
    let count = (label.text! as NSString).length
    for (range, edge) in [(0..<1, 0..<20), (count - 1..<count, 160..<201)] {
      let rects = shown.rectangles(NSRange(range))
      check(
        rects.count == 1 && edge.contains(Int(rects[0].midX)),
        "letter \(range) of a cut line is at \(rects)")
    }
    let all = shown.rectangles(NSRange(0..<count)).reduce(CGRect.null) { $0.union($1) }
    check(all.minX < 1 && all.maxX > 160, "the whole line selects \(all)")
    print("MIDDLE_ELLIPSIS_PASSED")
    exit(0)
  }
}
