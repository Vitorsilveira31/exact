import Foundation

/// How VoiceOver reads the texts with `speak-as` or a language (LLP 1172.015 E3).
extension Snapshot {
  private func accessState(_ id: UInt32) -> UInt32 {
    (row(id, .authored) as ExactSceneAuthored?)?.state ?? 0
  }

  /// The texts with `speak-as` or a language and the nodes around them. The name of each of these
  /// can hold one.
  func aroundSpokenText() -> Set<UInt32> {
    let marks = SpokenState.spellOut | SpokenState.literalPunctuation
    return around(all.lazy.filter { self.accessState($0) & marks != 0 || hasLanguage(self, $0) })
  }

  /// The nodes whose names `revision` can have changed, or nil for all.
  func renamed(by revision: Revision) -> Set<UInt32>? {
    guard revision.header.whole == 0 else { return nil }
    let removed = revision.removals.map { UInt32(truncatingIfNeeded: $0.key) }
    let written = revision.nodes.map(\.node) + revision.presented
    return around(withLanguages(written + removed, revision))
  }

  private func around(_ nodes: some Sequence<UInt32>) -> Set<UInt32> {
    var found = Set<UInt32>()
    for id in nodes {
      var at = Int64(id)
      while let node = UInt32(exactly: at), found.insert(node).inserted { at = parent(node) }
    }
    return found
  }

  /// `name`, which is the name of `element`, with `spell` and `punctuation` on the texts that ask
  /// for them and with the `language` of each, or nil if none has any. A name holds its texts in
  /// the order of the scene, so the search for each starts behind the one before it.
  func spoken(
    _ name: String, of element: UInt32, spell: NSAttributedString.Key,
    punctuation: NSAttributedString.Key, language: NSAttributedString.Key
  ) -> NSAttributedString? {
    let result = NSMutableAttributedString(string: name)
    let paragraph = node(element)?.kind == SceneKind.text.rawValue
    let merged = !paragraph && (row(element, .label) as ExactSceneLabel?) != nil
    let ways = SpokenState.normal | SpokenState.spellOut | SpokenState.literalPunctuation
    var (rest, marked) = (NSRange(location: 0, length: result.length), false)
    // The spaces between the texts of a paragraph have the language of the paragraph.
    let common = languageTag(self, element)
    if let common {
      result.addAttribute(language, value: common, range: rest)
      marked = true
    }
    func read(_ id: UInt32, _ outer: UInt32) {
      let state = accessState(id)
      let way = state & ways == 0 ? outer : state & ways
      let named = (row(id, .label) as ExactSceneLabel?) != nil
      let words = named || node(id)?.kind == SceneKind.text.rawValue
      // The compiler hides the words that it has put into the name of a merged element. Any other
      // hidden node is not in the name, such as a list that the element offers as details.
      guard !displayNone(id), id == element || state & SpokenState.hidden == 0 || merged && words
      else { return }
      let inner = children(id)
      if !inner.isEmpty, id == element || !named {
        for child in inner { read(child, way) }
        return
      }
      let text = self.name(id).trimmingCharacters(in: .whitespacesAndNewlines)
      let found = result.mutableString.range(of: text, options: .literal, range: rest)
      guard found.location != NSNotFound else { return }
      let end = NSMaxRange(found)
      rest = NSRange(location: end, length: result.length - end)
      if let tag = languageTag(self, id) {
        result.addAttribute(language, value: tag, range: found)
        marked = true
      } else if common != nil {
        result.removeAttribute(language, range: found)
      }
      for (state, key) in [
        (SpokenState.spellOut, spell), (SpokenState.literalPunctuation, punctuation),
      ] where way & state != 0 {
        result.addAttribute(key, value: true, range: found)
        marked = true
      }
    }
    read(element, 0)
    return marked ? result : nil
  }
}

// An app with `lang` links the concrete overloads.
@inline(__always) private func hasLanguage<T>(_: T, _: UInt32) -> Bool { false }
@inline(__always) private func languageTag<T>(_: T, _: UInt32) -> String? { nil }
@inline(__always) private func withLanguages<T>(_ nodes: T, _: Revision) -> T { nodes }
