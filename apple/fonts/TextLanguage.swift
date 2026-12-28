import CoreText

#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

/// The language of the nearest `lang`, or no tag for the system's choice (LLP 1172.023.000 §9). It
/// chooses the shapes of the characters, the room between scripts and the places where a line
/// breaks.
struct TextLanguage: Hashable {
  fileprivate(set) var tag: String?
}

private let languageKey = NSAttributedString.Key(kCTLanguageAttributeName as String)

func languageTag(_ scene: Snapshot, _ id: UInt32) -> String? {
  var count = 0
  guard let tag = exact_snapshot_text_language(scene.raw, id, &count) else { return nil }
  return String(decoding: UnsafeBufferPointer(start: tag, count: count), as: UTF8.self)
}

func hasLanguage(_ scene: Snapshot, _ id: UInt32) -> Bool {
  var count = 0
  return exact_snapshot_text_language(scene.raw, id, &count) != nil
}

func textLanguage(_ scene: Snapshot, _ id: UInt32) -> TextLanguage {
  TextLanguage(tag: languageTag(scene, id))
}

func markLanguage(_ attributes: inout [NSAttributedString.Key: Any], _ language: TextLanguage) {
  attributes[languageKey] = language.tag
}

func markLanguage(
  _ attributes: inout [NSAttributedString.Key: Any], _ scene: Snapshot, _ id: UInt32
) {
  markLanguage(&attributes, textLanguage(scene, id))
}

/// The language that a text on the screen has.
func shownLanguage(_ text: NSAttributedString?) -> TextLanguage {
  guard let text, text.length > 0 else { return TextLanguage() }
  return TextLanguage(tag: text.attribute(languageKey, at: 0, effectiveRange: nil) as? String)
}

func inLanguage(_ text: NSAttributedString, _ language: TextLanguage) -> NSAttributedString {
  guard let tag = language.tag else { return text }
  let result = NSMutableAttributedString(attributedString: text)
  result.addAttribute(languageKey, value: tag, range: NSRange(location: 0, length: text.length))
  return result
}

/// `nodes` and the texts whose language alone changed. Swift's scene tables have no number for a
/// language, so the scan of a revision leaves these out.
func withLanguages(_ nodes: [UInt32], _ revision: Revision) -> [UInt32] {
  var count = 0
  let rows = exact_revision_text_languages(revision.raw, &count)
  if count == 0 { return nodes }
  return nodes + UnsafeBufferPointer(start: rows, count: count).lazy.map(\.node)
}

/// The number of bytes before U+FDD1, which stands between the words of a measured run and the tag
/// of its language. A tag has at most 11 bytes.
func wordCount(_ run: ExactSceneMeasureRun, _ bytes: UnsafeBufferPointer<UInt8>) -> UInt32 {
  let (start, end) = (Int(run.text_offset), Int(run.text_offset + run.text_count))
  let tail = bytes[max(start, end - 14)..<end]
  guard let mark = tail.lastIndex(of: 0xEF), tail[mark...].starts(with: [0xEF, 0xB7, 0x91])
  else { return run.text_count }
  return UInt32(mark - start)
}

private func measuredTag(_ run: ExactSceneMeasureRun, _ bytes: UnsafeBufferPointer<UInt8>)
  -> String?
{
  let words = wordCount(run, bytes)
  guard words < run.text_count else { return nil }
  let tag = Int(run.text_offset + words) + 3..<Int(run.text_offset + run.text_count)
  return String(decoding: bytes[tag], as: UTF8.self)
}

func inLanguage(
  _ attributes: [NSAttributedString.Key: Any], _ run: ExactSceneMeasureRun,
  _ bytes: UnsafeBufferPointer<UInt8>
) -> [NSAttributedString.Key: Any] {
  guard let tag = measuredTag(run, bytes) else { return attributes }
  return attributes.merging([languageKey: tag]) { _, new in new }
}

func inLanguage(
  _ text: NSAttributedString, _ run: ExactSceneMeasureRun, _ bytes: UnsafeBufferPointer<UInt8>
) -> NSAttributedString {
  inLanguage(text, TextLanguage(tag: measuredTag(run, bytes)))
}

func inLanguage(
  _ text: CFAttributedString, _ run: ExactSceneMeasureRun, _ bytes: UnsafeBufferPointer<UInt8>
) -> CFAttributedString {
  inLanguage(text as NSAttributedString, TextLanguage(tag: measuredTag(run, bytes)))
}

func hashLanguage(
  _ hasher: inout Hasher, _ run: ExactSceneMeasureRun, _ bytes: UnsafeBufferPointer<UInt8>
) {
  hasher.combine(measuredTag(run, bytes))
}
