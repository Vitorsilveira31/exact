#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

/// A pill that hears a press, and the place of its source in the text of its node, in UTF-16 units
/// (LLP 1045.000 D7).
struct AtomPress: Hashable {
  static let key = NSAttributedString.Key("ExactAtomPress")
  let node: UInt32, link: Bool
  var start: Int, end: Int

  /// What the engine reads of a press. `keys` adds 1 for Shift, 2 for Control, 4 for Option and 8
  /// for Command.
  func event(_ source: String, _ keys: Int) -> String { "\(start) \(end) \(keys)\n\(source)" }
}

typealias PillPress = AtomPress?

/// Reads the end of a pill's row, which only a pill that hears a press has.
func pillPress(_ row: [Any], _ id: UInt32) -> PillPress {
  guard let place = row.last as? [Int], place.count == 3 else { return nil }
  return AtomPress(node: id, link: place[0] == 2, start: place[1], end: place[2])
}

func markPress(_ attributes: inout [NSAttributedString.Key: Any], _ press: PillPress) {
  attributes[AtomPress.key] = press
}

/// A pill on the screen that hears a press.
struct PressedPill {
  weak var host: SessionView?
  let press: AtomPress, source: String, name: String
  /// Its place among the pills of its text.
  let order: Int
  let frame: CGRect
}

extension PressedPill {
  /// The pill of one laid out character.
  init?(
    _ attributes: [NSAttributedString.Key: Any], _ order: Int, _ frame: (AtomPill) -> CGRect?
  ) {
    guard let press = attributes[AtomPress.key] as? AtomPress,
      let pill = attributes[.attachment] as? AtomPill, let frame = frame(pill), !frame.isEmpty
    else { return nil }
    self.init(
      host: pill.host, press: press, source: String(decoding: pill.paint.source, as: UTF8.self),
      name: pill.paint.name.isEmpty ? pill.label : pill.paint.name, order: order, frame: frame)
  }
}

/// The pills of a laid out text that hear a press. `frame` gives the place of a pill's character.
@MainActor func pressedPills(_ text: NSAttributedString, _ frame: (NSRange) -> CGRect?)
  -> [PressedPill]
{
  var found: [PressedPill] = []
  text.enumerateAttribute(AtomPress.key, in: NSRange(location: 0, length: text.length)) {
    value, range, _ in
    guard value != nil else { return }
    let attributes = text.attributes(at: range.location, effectiveRange: nil)
    let pill = PressedPill(attributes, found.count) { _ in frame(range) }
    if let pill { found.append(pill) }
  }
  return found
}

extension NSTextLayoutManager {
  /// The place of the pill at an offset of the text. A text segment has no width for a pill that is
  /// the whole text.
  func frame(ofPillAt offset: Int) -> CGRect? {
    guard let content = textContentManager,
      let start = content.location(content.documentRange.location, offsetBy: offset)
    else { return nil }
    var frame: CGRect?
    enumerateTextLayoutFragments(from: start, options: [.ensuresLayout]) { fragment in
      let origin = fragment.layoutFragmentFrame.origin
      frame = fragment.frameForTextAttachment(at: start).offsetBy(dx: origin.x, dy: origin.y)
      return false
    }
    return frame
  }
}
