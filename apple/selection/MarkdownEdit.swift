#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

typealias MarkdownEdit = (span: NSRange, text: NSAttributedString, selections: [NSRange])

// Rust and NSTextStorage both address UTF-16 offsets.
func markdownOffsets(_ ranges: [NSRange]) -> [UInt32]? {
  var offsets: [UInt32] = []
  for range in ranges {
    guard let start = UInt32(exactly: range.location), let length = UInt32(exactly: range.length),
      length < UInt32.max - start
    else { return nil }
    offsets += [start, start + length]
  }
  return offsets
}

func runMarkdown(
  _ source: String, _ ranges: [NSRange], _ command: String = "", _ argument: String = ""
) -> [String: Any]? {
  guard let offsets = markdownOffsets(ranges) else { return nil }
  let bytes = source.utf8.count
  return readMarkdown(
    source.withCString { exact_mac_markdown($0, bytes, offsets, ranges.count, command, argument) })
}

func readMarkdown(_ json: UnsafeMutablePointer<CChar>?) -> [String: Any]? {
  guard let json else { return nil }
  defer { exact_mac_markdown_free(json) }
  let data = Data(bytesNoCopy: json, count: strlen(json), deallocator: .none)
  return try? JSONSerialization.jsonObject(with: data) as? [String: Any]
}

func markdownFormats(_ source: String, _ ranges: [NSRange]) -> [(String, String, Bool)] {
  guard let status = runMarkdown(source, ranges, "selection"),
    let active = (status["formats"] as? String)?.split(separator: " "),
    let blocked = (status["unavailable"] as? String)?.split(separator: " ")
  else { return [] }
  return [
    ("Bold", "bold"), ("Italic", "italic"), ("Strikethrough", "strike"),
    ("Inline Code", "code"), ("Toggle Link", "link"), ("Bulleted List", "bullet"),
    ("Numbered List", "ordered"), ("Checklist", "task"), ("Quote", "quote"),
    ("Code Block", "codeblock"),
  ].compactMap { title, key in
    let name = Substring(key)
    return blocked.contains(name) ? nil : (title, key, active.contains(name))
  }
}

// A key or menu item has no argument. Only a key leaves a plain newline to the text system.
func markdownEdit(
  _ storage: NSAttributedString, _ selected: [NSRange], _ command: String,
  _ argument: String? = nil
) -> MarkdownEdit? {
  let value = argument ?? (command == "heading" ? "1" : "")
  guard let result = runMarkdown(storage.string, selected, command, value),
    let edit = markdownEdit(storage, result)
  else { return nil }
  let plain = [edit.span] == selected && edit.text.string == "\n"
  let newline = command == "paragraph" || command == "newline"
  return plain && newline && argument == nil ? nil : edit
}

// Keep untouched runs, including AppKit attachments, in a single undoable edit.
func markdownEdit(_ storage: NSAttributedString, _ result: [String: Any]) -> MarkdownEdit? {
  guard let edits = result["replacements"] as? [[Any]], let start = edits.first?.first as? Int,
    start >= 0, let after = result["selections"] as? [[Int]], !after.isEmpty
  else { return nil }
  let text = NSMutableAttributedString(string: "")
  var end = start
  for edit in edits {
    guard edit.count == 3, let lo = edit[0] as? Int, let hi = edit[1] as? Int,
      let value = edit[2] as? String, end <= lo, lo <= hi, hi <= storage.length
    else { return nil }
    if end < lo { text.append(storage.attributedSubstring(from: NSRange(end..<lo))) }
    text.append(NSAttributedString(string: value))
    end = hi
  }
  let span = NSRange(start..<end)
  let length = storage.length - span.length + text.length
  guard after.allSatisfy({ $0.count == 2 && 0 <= $0[0] && $0[0] <= $0[1] && $0[1] <= length })
  else { return nil }
  return (span, text, after.map { NSRange($0[0]..<$0[1]) })
}

// Text undo selects one range. Restore every range of the command on Undo and Redo.
@MainActor func undoMarkdown<View: AnyObject>(
  _ manager: UndoManager?, _ view: View, _ before: [NSRange], _ after: [NSRange],
  _ select: @escaping @MainActor (View, [NSRange]) -> Void, edit: () -> Void
) {
  manager?.beginUndoGrouping()
  // Undo and Redo replay a group from its end, so select after the text on each side.
  restoreMarkdown(manager, view, before, undoing: true, select)
  edit()
  restoreMarkdown(manager, view, after, undoing: false, select)
  manager?.endUndoGrouping()
}

@MainActor private func restoreMarkdown<View: AnyObject>(
  _ manager: UndoManager?, _ view: View, _ ranges: [NSRange], undoing: Bool,
  _ select: @escaping @MainActor (View, [NSRange]) -> Void
) {
  manager?.registerUndo(withTarget: view) { [weak manager] view in
    MainActor.assumeIsolated {
      if manager?.isUndoing == undoing { select(view, ranges) }
      restoreMarkdown(manager, view, ranges, undoing: undoing, select)
    }
  }
}

/// Paragraph kind 4 survives a selection revealing the syntax of the active line.
/// The prefix includes the space before the first word.
struct MarkdownTask: Sendable, Equatable {
  let prefix: NSRange
  let label: String
  let checked: Bool

  static func read(
    _ source: String, _ paragraphs: [[Int]], _ content: [Int], _ hidden: [[Int]], _ spans: [[Any]]
  ) -> [Self] {
    guard paragraphs.contains(where: { $0.count == 6 && $0[2] == 4 }) else { return [] }
    // The active paragraph reveals the same delimiters as marker spans.
    var syntax = IndexSet()
    for pair in hidden where pair.count == 2 { syntax.insert(integersIn: pair[0]..<pair[1]) }
    for span in spans where span.count == 4 {
      if let bits = span[2] as? Int, bits & 64 != 0, let lo = span[0] as? Int,
        let hi = span[1] as? Int
      {
        syntax.insert(integersIn: lo..<hi)
      }
    }
    let text = source as NSString
    return zip(paragraphs, content).compactMap { p, word in
      guard p.count == 6, p[2] == 4, p[0] < word, word <= p[1], p[1] <= text.length
      else { return nil }
      var end = 0
      text.getLineStart(nil, end: nil, contentsEnd: &end, for: NSRange(location: word, length: 0))
      end = min(end, p[1])
      var label = ""
      var cursor = word
      for marker in syntax.rangeView(of: word..<end) {
        label += text.substring(with: NSRange(cursor..<marker.lowerBound))
        cursor = marker.upperBound
      }
      label += text.substring(with: NSRange(cursor..<end))
      return Self(
        prefix: NSRange(p[0]..<word), label: label.isEmpty ? "Task" : label, checked: p[3] == 1)
    }
  }

  func toggle(_ storage: NSAttributedString) -> MarkdownEdit? {
    let at = NSRange(location: prefix.location, length: 0)
    guard NSMaxRange(prefix) <= storage.length,
      let edit = markdownEdit(storage, [at], "toggleTask"),
      edit.span.length == 1, NSLocationInRange(edit.span.location, prefix),
      edit.text.string == (checked ? " " : "x")
    else { return nil }
    return edit
  }

  @MainActor func frame(_ layout: NSTextLayoutManager, _ origin: CGPoint, _ width: CGFloat)
    -> CGRect?
  {
    guard let content = layout.textContentManager,
      let start = content.location(content.documentRange.location, offsetBy: prefix.location),
      let end = content.location(start, offsetBy: prefix.length),
      let range = NSTextRange(location: start, end: end)
    else { return nil }
    var first: CGRect?
    layout.enumerateTextSegments(in: range, type: .standard, options: [.rangeNotRequired]) {
      _, rect, _, _ in
      first = rect
      return false
    }
    guard var box = first, !box.isEmpty else { return nil }
    // Alignment alone cannot tell us which side the words are on.
    let line = layout.textLayoutFragment(for: start)?.textLineFragments.first
    let rtl =
      line.map {
        $0.locationForCharacter(at: 0).x > $0.locationForCharacter(at: 1).x
      } ?? false
    if rtl {
      box.size.width = width - box.minX
    } else {
      box = CGRect(x: 0, y: box.minY, width: box.maxX, height: box.height)
    }
    box.size.height = max(24, box.height)
    return box.offsetBy(dx: origin.x, dy: origin.y)
  }
}

extension NSMutableParagraphStyle {
  func fitTask(_ prefix: NSAttributedString) {
    minimumLineHeight = max(24, minimumLineHeight)
    if maximumLineHeight > 0 { maximumLineHeight = max(24, maximumLineHeight) }
    headIndent = firstLineHeadIndent + prefix.size().width
  }
}

/// Each editor keeps its selection and any candidate across the one-unit replacement.
/// Record the original character as well, since a checked box may use a capital X.
@MainActor protocol MarkdownTaskEditor: AnyObject {
  func replaceMark(_ range: NSRange, with value: String)
}

extension MarkdownTaskEditor {
  func changeMark(
    _ storage: NSTextStorage, _ undo: UndoManager?, _ range: NSRange, _ value: String,
    marked: NSRange? = nil
  ) {
    guard NSMaxRange(range) <= storage.length else { return }
    let before = (storage.string as NSString).substring(with: range)
    // Committing or undoing a candidate can move every task that follows it.
    // Measure those marks from the end that the input method leaves alone.
    let tail = marked.flatMap {
      NSMaxRange($0) <= range.location ? storage.length - range.location : nil
    }
    undo?.registerUndo(withTarget: self) { [weak storage] editor in
      MainActor.assumeIsolated {
        guard let storage else { return }
        let start = tail.map { storage.length - $0 } ?? range.location
        guard start >= 0, start < storage.length else { return }
        let mark = NSRange(location: start, length: 1)
        guard (storage.string as NSString).substring(with: mark) == value else { return }
        editor.replaceMark(mark, with: before)
      }
    }
    storage.replaceCharacters(in: range, with: value)
  }
}
