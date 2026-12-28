import AppKit
import ObjectiveC

/// Holds the names that VoiceOver reads as `speak-as` and the languages ask (LLP 1172.015 E3).
@MainActor struct MacSpokenText {
  private static let key = unsafeBitCast(MacSpokenText.self, to: UnsafeRawPointer.self)
  private typealias Attributes = AttributeScopes.AccessibilityAttributes
  private var elements: [UInt32: NSView] = [:]

  private final class Spoken {
    let text: NSAttributedString
    let isName: Bool

    init(_ text: NSAttributedString, isName: Bool) { (self.text, self.isName) = (text, isName) }
  }

  /// Runs after each scene that AppKit shows.
  mutating func applied(_ host: SessionView, _ revision: Revision) {
    guard let scene = host.snapshot else { return }
    let renamed = scene.renamed(by: revision)
    var next: [UInt32: NSView] = [:]
    for id in scene.aroundSpokenText() {
      if let view = host.views[id], renamed?.contains(id) == false, elements[id] === view {
        next[id] = view
        continue
      }
      guard let view = host.views[id], let name = Self.words(view),
        let text = scene.spoken(
          name, of: id, spell: .init(Attributes.SpellOutAttribute.name),
          punctuation: .init(Attributes.IncludesPunctuationAttribute.name),
          language: .accessibilityLanguage)
      else { continue }
      next[id] = view
      let spoken = Spoken(text, isName: view.accessibilityRole() != .staticText)
      objc_setAssociatedObject(view, Self.key, spoken, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    let live = Set(next.values.map(ObjectIdentifier.init))
    for view in elements.values where !live.contains(ObjectIdentifier(view)) {
      objc_setAssociatedObject(view, Self.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
    elements = next
  }

  /// A text is read by its value, any other element by its name.
  private static func words(_ view: NSView) -> String? {
    view.accessibilityRole() == .staticText
      ? view.accessibilityValue() as? String : view.accessibilityLabel()
  }

  private static func spoken(_ view: NSView) -> Spoken? {
    objc_getAssociatedObject(view, key) as? Spoken
  }

  static func held(_ view: NSView) -> NSAttributedString? { spoken(view)?.text }
  static func holdsName(_ view: NSView) -> Bool { spoken(view)?.isName == true }
}

extension SceneIdentifiedView {
  /// VoiceOver reads a text in ranges.
  override func accessibilityAttributedString(for range: NSRange) -> NSAttributedString? {
    guard accessibilityRole() == .staticText, let text = MacSpokenText.held(self),
      range.location >= 0, NSMaxRange(range) <= text.length
    else { return super.accessibilityAttributedString(for: range) }
    return text.attributedSubstring(from: range)
  }

  /// The name of any other element has no ranges. AppKit's protocol has no attributed name, so
  /// this answers with the attribute that a SwiftUI view answers with.
  private static let spokenName = NSAccessibility.Attribute(rawValue: "AXAttributedDescription")

  /// AppKit asks for these names when a text reads its stored heading level to answer with its role,
  /// so this must not ask for the role.
  override func accessibilityAttributeNames() -> [NSAccessibility.Attribute] {
    let names = super.accessibilityAttributeNames()
    return MacSpokenText.holdsName(self) ? names + [Self.spokenName] : names
  }

  override func accessibilityAttributeValue(_ attribute: NSAccessibility.Attribute) -> Any? {
    attribute == Self.spokenName
      ? MacSpokenText.held(self) : super.accessibilityAttributeValue(attribute)
  }
}
