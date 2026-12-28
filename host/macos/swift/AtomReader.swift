import AppKit

extension MacParagraph {
  /// The text where it shows more than its own characters.
  fileprivate var atoms: NSAttributedString? {
    textStorage.flatMap { hasStandIns($0, NSRange(location: 0, length: $0.length)) ? $0 : nil }
  }

  /// Text is copied, dragged and sent to services as the app wrote it.
  override func writeSelection(to board: NSPasteboard, types: [NSPasteboard.PasteboardType]) -> Bool
  {
    let ranges = selectedRanges.map(\.rangeValue)
    guard let atoms, ranges.contains(where: { hasStandIns(atoms, $0) }) else {
      return super.writeSelection(to: board, types: types)
    }
    board.clearContents()
    return board.setString(ranges.map { atomSource(atoms, $0) }.joined(), forType: .string)
  }

  override func accessibilityValue() -> String? {
    guard atoms != nil, let view = superview as? SceneTextView, let label = view.label else {
      return super.accessibilityValue()
    }
    return atomSpeech(view) ?? label.text
  }

  override func accessibilityString(for range: NSRange) -> String? {
    guard let atoms, range.location >= 0, NSMaxRange(range) <= atoms.length else {
      return super.accessibilityString(for: range)
    }
    return atomSource(atoms, range, .spoken)
  }
}

@MainActor private func readAtoms(_ owner: NSView) -> NSAttributedString? {
  (owner as? SceneTextView).flatMap { MacParagraph.reader($0) }?.atoms
}

/// The offsets that `selectionchange` gives for a range, which count the words of each pill.
@MainActor func atomOffsets(_ owner: NSView, _ range: NSRange) -> NSRange {
  readAtoms(owner).map { appRange($0, range) } ?? range
}

/// The selected text, with each pill's words in its place.
@MainActor func atomWords(_ owner: NSView, _ range: NSRange, _ text: String) -> String {
  readAtoms(owner).map { atomSource($0, range, .label) } ?? text
}

// A text with inline atoms links the concrete overload.
@inline(__always) private func atomSpeech<T>(_: T) -> String? { nil }
