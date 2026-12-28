import CoreText

#if canImport(UIKit)
  import UIKit
  private typealias InkColor = UIColor
#else
  import AppKit
  private typealias InkColor = NSColor
#endif

/// The room beside the text of a run, in points, which the padding of the elements around it
/// leaves (CSS 2.2 §8.6). `run` tells equal neighbours apart.
struct RunRoom: Hashable {
  fileprivate var run: UInt32 = 0
  fileprivate(set) var before: Float = 0, after: Float = 0
  /// The size of an image that stands in the room before the run, next to it.
  fileprivate(set) var width: Float = 0, height: Float = 0
}

func readRoom(_ snapshot: Snapshot, _ id: UInt32) -> RunRoom {
  guard let row: ExactSceneFieldInsets = snapshot.row(id, .fieldinsets) else { return RunRoom() }
  return RunRoom(
    run: id, before: row.left, after: row.right, width: row.bottom, height: row.top)
}

/// Marks the characters of a run with its room.
func markRoom(_ attributes: inout [NSAttributedString.Key: Any], _ room: RunRoom) {
  if room.before > 0 || room.after > 0 { attributes[roomMark] = room }
}

func markRoom(
  _ attributes: inout [NSAttributedString.Key: Any], _ snapshot: Snapshot, _ id: UInt32
) {
  markRoom(&attributes, readRoom(snapshot, id))
}

private let roomMark = NSAttributedString.Key("ExactRunRoomMark")

/// U+FDD0 stands around the room of a measured run. A Swift literal takes no such noncharacter.
private let brace = Unicode.Scalar(UInt32(0xFDD0))!

/// Whether the one run to measure has room beside it.
func holdsRoom(
  _ runs: UnsafeBufferPointer<ExactSceneMeasureRun>, _ bytes: UnsafeBufferPointer<UInt8>
) -> Bool {
  runs.count == 1 && bytes.dropFirst(Int(runs[0].text_offset)).starts(with: String(brace).utf8)
}

/// Marks a measured run whose text starts with "U+FDD0 before after U+FDD0".
func roomRun(_ run: NSAttributedString, _ index: Int) -> NSAttributedString {
  let parts = run.string.unicodeScalars.split(
    separator: brace, maxSplits: 2, omittingEmptySubsequences: false)
  guard parts.count == 3, parts[0].isEmpty else { return run }
  let points = parts[1].split(separator: " ").compactMap { Float(String($0)) }
  guard points.count == 2 else { return run }
  var attributes = run.attributes(at: 0, effectiveRange: nil)
  markRoom(&attributes, RunRoom(run: UInt32(index), before: points[0], after: points[1]))
  return NSAttributedString(string: String(parts[2]), attributes: attributes)
}

/// Puts signs without ink where the marked runs have room. White space has collapsed by then.
///
/// Neither Core Text nor TextKit has room at the edge of a line. A no-break space in its place can
/// stay behind at the end of a line, because both count it as white space there. The word joiner
/// keeps the sign with its text.
func placeRooms(_ text: NSAttributedString) -> NSAttributedString {
  let all = NSRange(location: 0, length: text.length)
  var marks: [(NSRange, RunRoom)] = []
  text.enumerateAttribute(roomMark, in: all, options: .reverse) { room, range, _ in
    if let room = room as? RunRoom { marks.append((range, room)) }
  }
  guard !marks.isEmpty else { return text }
  let result = NSMutableAttributedString(attributedString: text)
  result.removeAttribute(roomMark, range: all)
  func hold(
    _ room: RunRoom, _ side: KeyPath<RunRoom, Float>, _ sign: String, at place: Int,
    beside character: Int
  ) {
    let points = room[keyPath: side]
    guard points > 0 else { return }
    var attributes = result.attributes(at: character, effectiveRange: nil)
    for key in unshared { attributes[key] = nil }
    attributes[runRoomKey] = room
    attributes[.foregroundColor] = InkColor.clear
    let held = NSMutableAttributedString(string: sign, attributes: attributes)
    let own = CTLineGetTypographicBounds(CTLineCreateWithAttributedString(held), nil, nil, nil)
    let at = (sign as NSString).range(of: "=")
    held.addAttribute(.kern, value: CGFloat(points) - own, range: at)
    result.insert(held, at: place)
  }
  // Each sign moves the text behind it, so the last run goes first.
  for (range, room) in marks {
    var end = NSMaxRange(range)
    // A line can end at these spaces, and the room stays with the word before them.
    while end > range.location + 1, result.mutableString.character(at: end - 1) == 32 { end -= 1 }
    hold(room, \.after, "\u{2060}=", at: end, beside: end - 1)
    hold(room, \.before, "=\u{2060}", at: range.location, beside: range.location)
  }
  return result
}

/// The text of a label at the same offsets, for the system's own reading. It shows nothing in the
/// place of a sign that holds room.
func shownWords(_ text: NSAttributedString) -> String {
  let words = NSMutableString(string: text.string)
  text.enumerateAttribute(runRoomKey, in: NSRange(location: 0, length: words.length)) {
    sign, range, _ in
    guard sign != nil else { return }
    let joiners = String(repeating: "\u{2060}", count: range.length)
    words.replaceCharacters(in: range, with: joiners)
  }
  return words as String
}

func holdRooms(_ text: NSMutableAttributedString) {
  let placed = placeRooms(text)
  // A text must not be set to itself.
  if placed !== text { text.setAttributedString(placed) }
}

/// What a run's room does not share with the character beside it.
private let unshared: [NSAttributedString.Key] = [
  .attachment, .underlineStyle, .strikethroughStyle, .kern, NSAttributedString.Key("MacAtom"),
]
