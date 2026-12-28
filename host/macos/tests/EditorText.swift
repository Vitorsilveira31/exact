MainActor.assumeIsolated {
  let editor = NSObject()
  @MainActor func name(_ text: String, node: UInt32 = 1) -> [UInt32] {
    EditorText.name(editor, node, 1, text)
  }
  let first = name("生と生")
  precondition(name("生と生") == first)
  // No name between the two edits saw the changed text.
  EditorText.changed(editor, "生と字")
  EditorText.changed(editor, "生と生")
  let second = name("生と生")
  precondition(second != first && second[..<2] == first[..<2])
  // Canonically equal text is another text, with other offsets.
  EditorText.changed(editor, "e\u{301}")
  precondition(name("\u{e9}")[2] == second[2] + 2)
  // The next node of a pooled view and the first node again have texts of their own.
  let other = name("生と生", node: 2)
  precondition(other[1] != first[1] && name("生と生")[1] != first[1])

  func commit(_ start: UInt32, _ end: UInt32, _ replacement: String?) -> RangeCommit {
    var (pending, done): (RangeCommit?, RangeCommit?) = (nil, nil)
    let scalars = (replacement ?? "").unicodeScalars.map { (UInt32(97), $0.value) }
    let words: [(UInt32, UInt32)] = [
      (90, 4), (91, 5), (92, 6), (93, start), (94, end), (95, 7), (96, 8),
    ]
    for (kind, argument) in words + scalars + [(98, replacement == nil ? 0 : 1)] {
      precondition(RangeCommit.consume(&pending, kind, argument) { done = $0 })
    }
    precondition(pending == nil && !RangeCommit.consume(&pending, 65, 0) { done = $0 })
    return done!
  }
  func result(_ commit: RangeCommit, _ text: String, _ selected: NSRange) -> String? {
    guard let edit = commit.edit(text, selected: selected, singleLine: true),
      let (target, selection) = edit.ranges(in: text, selected: selected)
    else { return nil }
    let now = (text as NSString).replacingCharacters(in: target, with: edit.text)
    precondition(
      commit.applied(edit, text, now, [1, 2, 3])
        == "applied \(RangeCommit.words(NSRange(location: target.location, length: edit.text.utf16.count), [1, 2, 3]))"
    )
    precondition(commit.applied(edit, text, now + "!", [1, 2, 3]) == "applied")
    precondition(commit.applied(edit, text, text, [1, 2, 3]) == "readonly")
    return "\(now) \(selection.location) \(selection.length)"
  }
  let wave = commit(1, 3, "a\nb")
  precondition(wave.ticket == 8 << 32 | 7 && wave.name == [4, 5, 6] && wave.replacement == "a\nb")
  precondition(commit(1, 3, nil).replacement == nil && commit(1, 3, "").replacement == "")
  // The caret follows the new text, and a selection beside it stays on its own.
  precondition(result(wave, "a🌊z", NSRange(1..<3)) == "aabz 3 0")
  precondition(result(wave, "a🌊z", NSRange(3..<4)) == "aabz 3 1")
  precondition(result(wave, "a🌊z", NSRange(3..<3)) == "aabz 3 0")
  precondition(result(wave, "a🌊z", NSRange(0..<1)) == "aabz 0 1")
  precondition(result(commit(1, 1, "b"), "a🌊z", NSRange(0..<1)) == "ab🌊z 0 1")
  precondition(result(commit(1, 1, "b"), "a🌊z", NSRange(1..<3)) == "ab🌊z 2 2")
  // An end inside a character or past the text is refused, not moved.
  for (start, end) in [(1, 2), (2, 3), (1, 5), (5, 5)] as [(UInt32, UInt32)] {
    precondition(result(commit(start, end, "x"), "a🌊z", NSRange(0..<0)) == nil, "\(start) \(end)")
  }
  print("editor texts passed")
}
