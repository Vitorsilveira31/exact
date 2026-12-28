import Foundation
import ObjectiveC

/// Names the text of one mounted editor. Every later change of the text ends the name, and with it
/// the ranges that carry it (LLP 1258.001 D3.2).
@MainActor final class EditorText: NSObject {
  private static let key = unsafeBitCast(EditorText.self, to: UnsafeRawPointer.self)
  private let owner: [UInt32]
  private let mount = UInt32.random(in: .min ... .max)
  private var edits: UInt32 = 0
  private var text: String

  private init(_ owner: [UInt32], _ text: String) { (self.owner, self.text) = (owner, text) }

  /// The first name starts the count. `made` can then listen for later changes.
  static func name(
    _ editor: AnyObject, _ node: UInt32, _ generation: UInt32, _ text: String,
    made: (EditorText) -> Void = { _ in }
  ) -> [UInt32] {
    var held = objc_getAssociatedObject(editor, key) as? EditorText
    // A pooled view serves one node after another.
    if held?.owner != [node, generation] {
      held = EditorText([node, generation], text)
      objc_setAssociatedObject(editor, key, held, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      made(held!)
    }
    held!.see(text)
    return [node, held!.mount, held!.edits]
  }

  /// Call it after each change: a change and its reversal leave the same text.
  static func changed(_ editor: AnyObject, _ text: @autoclosure () -> String) {
    (objc_getAssociatedObject(editor, key) as? EditorText)?.see(text())
  }

  func see(_ text: String) {
    guard !text.utf8.elementsEqual(self.text.utf8) else { return }
    self.text = text
    edits &+= 1
  }
}

/// `commitTextRange` as the engine sends it, one word after another.
struct RangeCommit {
  private var words: [UInt32]
  private var text = ""
  /// Nil when the app only checks the range.
  private(set) var replacement: String?

  var node: UInt32 { words[0] }
  var name: ArraySlice<UInt32> { words[..<3] }
  var ticket: UInt64 { UInt64(words[5]) | UInt64(words[6]) << 32 }
  var range: NSRange { NSRange(location: Int(words[3]), length: Int(words[4]) - Int(words[3])) }

  static func consume(
    _ pending: inout Self?, _ kind: UInt32, _ argument: UInt32, apply: (Self) -> Void
  ) -> Bool {
    switch kind {
    case 90: pending = Self(words: [argument])
    case 91...96: pending?.words.append(argument)
    case 97: Unicode.Scalar(argument).map { pending?.text.unicodeScalars.append($0) }
    case 98:
      guard var commit = pending, commit.words.count == 7 else { return true }
      commit.replacement = argument == 0 ? nil : commit.text
      pending = nil
      apply(commit)
    default: return false
    }
    return true
  }

  /// Nil if an end of the range is past `source` or inside a character. If the range is still
  /// selected, the caret goes behind the new text. Any other selection stays on its text.
  func edit(_ source: String, selected: NSRange, singleLine: Bool) -> TextReplacement? {
    guard words[3] <= words[4] else { return nil }
    let edit = TextReplacement(
      node: node, range: range, text: replacement ?? "", mode: selected == range ? 3 : 5)
    guard edit.ranges(in: source, selected: selected)?.target == range else { return nil }
    return edit.normalized(singleLine: singleLine)
  }

  /// The answer after `edit` ran on `source`. An editor can refuse the edit, and the app can have
  /// answered it with other text.
  func applied(_ edit: TextReplacement, _ source: String, _ now: String, _ name: [UInt32]?)
    -> String
  {
    let expected = (source as NSString).replacingCharacters(in: range, with: edit.text)
    guard let name, now.utf8.elementsEqual(expected.utf8) else {
      return now.utf8.elementsEqual(source.utf8) ? "readonly" : "applied"
    }
    let inserted = NSRange(location: range.location, length: edit.text.utf16.count)
    return "applied \(Self.words(inserted, name))"
  }

  static func word(_ name: [UInt32]) -> String {
    "#" + name.map(String.init).joined(separator: ".")
  }

  static func words(_ range: NSRange, _ name: [UInt32]) -> String {
    "\(range.location) \(NSMaxRange(range)) \(word(name))"
  }
}
