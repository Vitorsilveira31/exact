import UIKit

extension SessionView {
  func language(_ id: UInt32) -> TextLanguage {
    snapshot.map { textLanguage($0, id) } ?? TextLanguage()
  }
}

@MainActor func hasLanguage(_ host: SessionView, _ id: UInt32) -> Bool {
  host.language(id) != TextLanguage()
}

/// Whether `label` still shows the text of `id` in its language.
@MainActor func keepsLanguage(_ host: SessionView, _ id: UInt32, _ label: UILabel) -> Bool {
  shownLanguage(label.attributedText) == host.language(id)
}

@MainActor func markLanguage(
  _ attributes: inout [NSAttributedString.Key: Any]?, _ host: SessionView, _ id: UInt32
) {
  let language = host.language(id)
  if language != TextLanguage() { markLanguage(&attributes!, language) }
}

@MainActor func languageAttributes(_ host: SessionView, _ id: UInt32)
  -> [NSAttributedString.Key: Any]
{
  var attributes: [NSAttributedString.Key: Any] = [:]
  markLanguage(&attributes, host.language(id))
  return attributes
}

/// What tells two faces of a button apart whose captions differ only in their language.
func captionKey(_ key: AnyHashable?, _ scene: Snapshot, _ id: UInt32) -> AnyHashable? {
  languageTag(scene, id).map { [key, $0] } ?? key
}

/// Sets both lines of a button in the language of its caption.
@MainActor func markLanguage(
  _ config: inout UIButton.Configuration, _ scene: Snapshot, _ id: UInt32
) {
  guard let tag = languageTag(scene, id) else { return }
  func mark(_ line: UIConfigurationTextAttributesTransformer?)
    -> UIConfigurationTextAttributesTransformer
  {
    .init { incoming in
      var attributes = line?(incoming) ?? incoming
      attributes.languageIdentifier = tag
      return attributes
    }
  }
  config.titleTextAttributesTransformer = mark(config.titleTextAttributesTransformer)
  if config.subtitle != nil {
    config.subtitleTextAttributesTransformer = mark(config.subtitleTextAttributesTransformer)
  }
}
