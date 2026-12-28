/// Reads the language in which each text is drawn, measured and spoken while `lang` changes and the
/// words stay.
extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    let languageKey = NSAttributedString.Key(kCTLanguageAttributeName as String)
    func view(_ name: String) -> NSView? {
      host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }
    }
    /// The words with the tag of each range before it.
    func marked(_ text: NSAttributedString?, _ key: NSAttributedString.Key) -> String {
      guard let text else { return "-" }
      var result = ""
      let all = NSRange(location: 0, length: text.length)
      text.enumerateAttribute(key, in: all) { tag, range, _ in
        let words = text.attributedSubstring(from: range).string
        result += (tag as? String).map { "\($0)(\(words))" } ?? words
      }
      return result
    }
    func spoken(_ name: String) -> String {
      let shown = view(name)
      let element =
        (shown as? SceneTextView).flatMap(MacParagraph.reader)
        ?? shown.flatMap(NSAccessibility.unignoredDescendant) as? NSAccessibilityProtocol
      guard let element else { return "no \(name)" }
      var text: NSAttributedString?
      if [.staticText, .textArea].contains(element.accessibilityRole()) {
        let value = element.accessibilityValue() as? String ?? ""
        text = element.accessibilityAttributedString(
          for: NSRange(location: 0, length: value.utf16.count))
      } else {
        let words = NSAccessibility.Attribute(rawValue: "AXAttributedDescription")
        let object = element as! NSObject
        if object.accessibilityAttributeNames().contains(words) {
          text = object.accessibilityAttributeValue(words) as? NSAttributedString
        }
      }
      let plain = element.accessibilityLabel() ?? element.accessibilityTitle() ?? "-"
      return text.map { marked($0, .accessibilityLanguage) } ?? plain
    }
    func drawn(_ name: String) -> NSAttributedString? {
      if let text = view(name) as? SceneTextView {
        return MacParagraph.reader(text)?.textStorage ?? text.label.map { text.readerText($0) }
      }
      let face = view(name)?.subviews.lazy.compactMap { $0 as? MacButtonFace }.first
      return face?.cell.attributedTitle
    }
    func image(_ name: String) -> Data? {
      guard let view = view(name), let map = view.bitmapImageRepForCachingDisplay(in: view.bounds)
      else { return nil }
      view.cacheDisplay(in: view.bounds, to: map)
      return map.tiffRepresentation
    }
    /// The size and the count of Core Text's own lines for a text.
    func needed(_ text: NSAttributedString, _ width: CGFloat) -> (size: CGSize, lines: Int) {
      let setter = CTFramesetterCreateWithAttributedString(text)
      let room = CGSize(width: width, height: 10_000)
      let size = CTFramesetterSuggestFrameSizeWithConstraints(setter, CFRange(), nil, room, nil)
      let path = CGPath(rect: CGRect(origin: .zero, size: room), transform: nil)
      let frame = CTFramesetterCreateFrame(setter, CFRange(), path, nil)
      return (size, CFArrayGetCount(CTFrameGetLines(frame)))
    }
    var failures: [String] = []
    var first: [String: Data] = [:]
    for step in 0..<4 {
      let row = ["ja(東京)", "Tokyo", "ja(京都)", "ja(京都)"][step]
      let tag = ["ja", "zh-Hans", "", "ja"][step]
      func own(_ words: String) -> String { tag.isEmpty ? words : "\(tag)(\(words))" }
      func check(_ holds: Bool, _ claim: String) {
        if !holds { failures.append("\(claim) at step \(step)") }
      }
      if step > 0 {
        let next = host.testIds.first { $0.value == "next" }!.key
        guard host.performAccessiblePress(next) else { fatalError("Next does not press") }
      }
      let limit = Date().addingTimeInterval(8)
      while marked(drawn("heading"), languageKey) != own("東京") || spoken("row") != row,
        Date() < limit
      {
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      window.displayIfNeeded()
      let both = "\(own("東京")) \(own("骨直"))"
      let sentence = "en(Read )\(own("東京"))en( aloud.)"
      let texts = [
        "one": own("骨Reads直。「はい」"),
        "wrapped": own("東京キャッチコピーがあります。っとッとー、「はい」と言った。"),
        "sentence": sentence, "selectable": sentence, "heading": own("東京"),
        "leaf": own("東京 aloud"), "rich": own("骨 東京 aloud"), "plain": "Plain 骨", "row": row,
        "caption": own("骨直"), "lines": own("東京\u{2029}骨直"),
      ]
      let names = ["map": own("東京 map"), "card": "en(Tokyo, )\(own("東京"))"]
      for (name, wanted) in texts.merging(names, uniquingKeysWith: { first, _ in first }) {
        let said = spoken(name)
        // A native text view guesses a language for words without one.
        let guesses = ["selectable", "leaf"].contains(name) && tag.isEmpty
        // The title of a heading has no ranges.
        check(
          guesses
            ? said.contains("東京") && !said.contains("zh-Hans")
            : said == (name == "heading" ? "東京" : name == "lines" ? both : wanted),
          "\(name) says \(said)")
      }
      for (name, wanted) in texts {
        let text = drawn(name)
        check(marked(text, languageKey) == wanted, "\(name) shows \(marked(text, languageKey))")
        guard let text, !["row", "caption", "heading", "lines"].contains(name) else {
          continue
        }
        let (size, wide) = (view(name)!.bounds.size, name == "wrapped" ? 103 : CGFloat(10_000))
        let (need, lines) = needed(text, wide)
        check(
          name == "wrapped" || abs(need.width - size.width) <= 1,
          "\(name) is \(size.width) wide and needs \(need.width)")
        // Layout rounds the height of each line up.
        check(
          (0..<CGFloat(lines) + 1).contains(size.height - need.height),
          "\(name) is \(size.height) high and needs \(need.height)")
      }
      // The system has a shape of these characters for each language.
      for name in ["one", "wrapped", "caption", "lines"] {
        let now = image(name)
        if step == 0 { first[name] = now }
        guard step == 1 || step == 3 else { continue }
        let same = now == first[name]
        check(same == (step == 3), "\(name) is drawn \(same ? "as before" : "in another way")")
      }
    }
    if !failures.isEmpty { fatalError(failures.sorted().joined(separator: "\n")) }
    window.orderOut(nil)
  }
}
