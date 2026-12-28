import CoreText
import UIKit

/// Checks drawing, measurement and speech as the language and the words change.
@MainActor final class LanguageChecks {
  private weak var host: SessionView?
  private var failures: [String] = []
  private var first: [String: Data] = [:]
  private let rows = ["ja(東京)", "Tokyo", "ja(京都)", "ja(京都)"]
  private var step = 0

  init(_ host: SessionView) {
    self.host = host
    host.overrideUserInterfaceStyle = .light
    loadAccessibility()
    wait({ self.shown("row") != nil }) {
      // VoiceOver asks for the elements when it starts. Later scenes have to mark the names again
      // without that.
      _ = host.accessibilityElements
      self.read()
    }
  }

  /// The runtime that an accessibility client loads gives a plain label its words.
  private func loadAccessibility() {
    guard let library = dlopen("/usr/lib/libAccessibility.dylib", RTLD_NOW),
      let initialize = dlsym(dlopen(nil, RTLD_NOW), "_UIAccessibilityInitialize")
    else { return failures.append("the accessibility runtime did not load") }
    for name in ["_AXSSetAccessibilityEnabled", "_AXSApplicationAccessibilitySetEnabled"] {
      if let symbol = dlsym(library, name) {
        unsafeBitCast(symbol, to: (@convention(c) (Bool) -> Void).self)(true)
      }
    }
    unsafeBitCast(initialize, to: (@convention(c) () -> Void).self)()
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private func check(_ holds: Bool, _ claim: String) {
    if !holds { failures.append("\(claim) at step \(step)") }
  }

  /// The words with the tag of each range before it.
  private func marked(_ text: NSAttributedString?, _ key: NSAttributedString.Key) -> String {
    guard let text else { return "-" }
    var result = ""
    let all = NSRange(location: 0, length: text.length)
    text.enumerateAttribute(key, in: all) { tag, range, _ in
      let words = text.attributedSubstring(from: range).string
      result += (tag as? String).map { "\($0)(\(words))" } ?? words
    }
    return result
  }

  private func shown(_ name: String) -> NSAttributedString? {
    let view = view(name)
    if name == "lines" { return (view as? UIButton)?.subtitleLabel?.attributedText }
    let label = (view as? UIButton)?.titleLabel ?? view as? UILabel
    return label?.attributedText ?? (view as? UITextView)?.attributedText
  }

  private func spoken(_ name: String) -> String {
    marked(view(name).accessibilityAttributedLabel, .accessibilitySpeechLanguage)
  }

  private func image(_ view: UIView) -> Data {
    UIGraphicsImageRenderer(bounds: view.bounds).pngData { _ in
      view.drawHierarchy(in: view.bounds, afterScreenUpdates: true)
    }
  }

  private func read() {
    let tag = ["ja", "zh-Hans", "", "ja"][step]
    func own(_ words: String) -> String { tag.isEmpty ? words : "\(tag)(\(words))" }
    let texts = [
      "city": own(step == 1 ? "北京" : "東京"),
      "one": own("骨Reads直。「はい」"),
      "wrapped": own("東京キャッチコピーがあります。っとッとー、「はい」と言った。"),
      "sentence": "en(Read )\(own("東京"))en( aloud.)", "caption": own("骨直"),
      "selectable": "en(Read )\(own("東京"))en( aloud.)", "heading": own("東京"),
      "lines": own("骨直"),
      "leaf": own("東京 aloud"), "rich": own("骨 東京 aloud"), "plain": "Plain 骨", "row": rows[step],
    ]
    let names = ["map": own("東京 map"), "card": "en(Tokyo, )\(own("東京"))"]
    for (name, wanted) in texts.merging(names, uniquingKeysWith: { first, _ in first }) {
      let wanted = name == "lines" ? "\(own("東京")) \(own("骨直"))" : wanted
      check(spoken(name) == wanted, "\(name) says \(spoken(name))")
    }
    let key = NSAttributedString.Key(kCTLanguageAttributeName as String)
    for (name, wanted) in texts {
      let text = shown(name)
      check(marked(text, key) == wanted, "\(name) shows \(marked(text, key))")
      // The words of a native label with the same text need the room that layout measured.
      let native = UILabel()
      (native.numberOfLines, native.attributedText) = (0, text)
      let box = view(name).bounds
      let wide = name == "wrapped" ? 103 : CGFloat.greatestFiniteMagnitude
      let size = native.sizeThatFits(CGSize(width: wide, height: .greatestFiniteMagnitude))
      if !["row", "caption", "heading", "lines"].contains(name) {
        check(
          name == "wrapped" || abs(size.width - box.width) <= 1,
          "\(name) is \(box.width) wide and needs \(size.width)")
        check(
          abs(size.height - box.height) <= 1,
          "\(name) is \(box.height) high and needs \(size.height)")
      }
    }
    // The device has a shape of these characters for each language.
    for name in ["one", "wrapped", "caption", "lines"] {
      let now = image(view(name))
      if step == 0 { first[name] = now }
      let same = now == first[name]
      check(step == 2 || same == (step != 1), "\(name) is \(same ? "drawn as before" : "changed")")
    }
    if step == 3 { return finish() }
    step += 1
    (view("next") as? UIControl)?.sendActions(for: .touchUpInside)
    wait({ self.step == 3 || self.spoken("row") == self.rows[self.step] }) { self.read() }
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
      .appendingPathComponent("languages.json")
    try! JSONSerialization.data(withJSONObject: ["failures": failures.sorted()]).write(
      to: path, options: .atomic)
  }
}
