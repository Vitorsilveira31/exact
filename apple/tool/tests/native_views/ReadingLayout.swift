import ExactAppModules
import UIKit

@main struct ReadingLayout {
  @MainActor static func main() throws {
    var size = CGSize.zero
    let instance = Sentence(
      events: ExactNativeEvents(emit: { _, _ in }, onIntrinsicSize: { size = $0 }))
    let page = instance.view as! ReadingView
    let text = page.text
    let root = UIViewController()
    let window = UIWindow(frame: UIScreen.main.bounds)
    window.rootViewController = root
    let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 90, height: 60))
    root.view.addSubview(scroll)
    scroll.addSubview(page)
    window.makeKeyAndVisible()
    var runs = [
      ReadingRun(id: "start", base: "明日は", reading: nil, spans: []),
      ReadingRun(
        id: "tokyo", base: "東京", reading: "とうきょう",
        spans: [
          ReadingSpan(id: "capital", start: 1, end: 2)
        ]),
      ReadingRun(id: "end", base: "に行きます。", reading: nil, spans: []),
    ]
    page.frame = scroll.bounds
    var fill = "light-dark(#ffe08a, #6b5200)"
    func show(_ visible: Bool) throws -> [CGRect] {
      try instance.update(
        .init(
          runs: runs, revealed: visible ? ["tokyo"] : [],
          highlighted: visible ? ["capital"] : [], highlightColor: fill, scale: 0.45))
      page.layoutIfNeeded()
      page.frame.size = size
      page.layoutIfNeeded()
      scroll.contentSize = size
      let manager = text.textLayoutManager!
      var lines: [CGRect] = []
      manager.enumerateTextSegments(in: manager.documentRange, type: .standard, options: []) {
        _, box, _, _ in
        lines.append(box)
        return true
      }
      return lines
    }
    let hidden = try show(false)
    let initial = size
    precondition(initial.width == 90 && initial.height > 72 && text.accessibilityHint == nil)
    let word = NSRange(3..<5)
    text.selectedRange = word
    scroll.contentOffset.y = 12
    for visible in [true, false, true] {
      let lines = try show(visible)
      precondition(lines == hidden && size == initial)
      precondition(text.accessibilityHint == (visible ? "東京 とうきょう" : nil))
      precondition(text.selectedRange == word && scroll.contentOffset.y == 12)
    }
    // Compare the background alone, with no selection or glyphs over the highlight.
    text.isHidden = true
    func background(_ color: String) throws -> Data {
      fill = color
      _ = try show(true)
      return UIGraphicsImageRenderer(size: size).pngData { page.layer.render(in: $0.cgContext) }
    }
    let pair = fill
    for (style, expected) in [(UIUserInterfaceStyle.light, "#ffe08a"), (.dark, "#6b5200")] {
      page.overrideUserInterfaceStyle = style
      let actual = try background(pair)
      let solid = try background(expected)
      let clear = try background("#0000")
      precondition(actual == solid && actual != clear)
    }
    text.isHidden = false
    text.selectAll(nil)
    text.copy(nil)
    let font = page.bodyFont.pointSize
    root.traitOverrides.preferredContentSizeCategory = .accessibilityLarge
    root.view.updateTraitsIfNeeded()
    page.updateTraitsIfNeeded()
    let larger = try show(true)
    precondition(
      page.bodyFont.pointSize > font && larger.count > hidden.count && size.height > initial.height)
    runs[1] = ReadingRun(id: "today", base: "今日", reading: "きょう", spans: [])
    _ = try show(false)
    precondition(text.selectedRange.length == 0)
    print("passed")
  }
}
