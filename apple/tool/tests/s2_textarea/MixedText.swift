import UIKit

// Compositions in text that runs in both directions.
extension TextAreaProbeMain {
  static func checkMixedTextarea(
    _ host: SessionView, _ s: Snapshot, _ area: GrowingTextArea
  ) {
    // The emoji occupies two UTF-16 units. The middle Hebrew letter starts at offset four.
    s.setDirection(2, rtl: true)
    s.hints[2]!.content_sizing = 1
    s.texts[2] = "A😀Z"
    host.fieldFace(2)
    func checkAppearance(_ suffix: String = "") {
      check(
        area.semanticContentAttribute == .forceRightToLeft,
        "textarea lost its RTL direction\(suffix)")
      check(area.textAlignment == .right, "textarea lost its right alignment\(suffix)")
      check(area.returnKeyType == .done, "textarea missed the Done return key\(suffix)")
    }
    checkAppearance()
    area.selectedRange = NSRange(location: 3, length: 0)
    let beforeBidi = host.posts.count
    let areaWrites = host.writes[2]
    let mixed = "A😀אבגZ"
    s.hints[2]!.editor_events = 2
    area.setMarkedText("אבג", selectedRange: NSRange(location: 1, length: 1))
    func checkBidi(_ step: String) {
      checkAppearance(" \(step)")
      check(
        host.posts.count == beforeBidi + 1 && host.posts.last?.0.node == 2
          && host.posts.last?.1 == mixed && host.posts.last?.2 == .marked,
        "expected one mixed textarea edit \(step)")
      check(
        area.text == mixed && area.markedTextRange.flatMap { area.text(in: $0) } == "אבג",
        "mixed text or marked range changed \(step)")
      check(
        area.selectedRange == NSRange(location: 4, length: 1),
        "\(area.text ?? "") \(step) expected UTF-16 selection {4, 1}, got \(area.selectedRange)")
    }
    checkBidi("before echo")
    func lineHeight() -> CGFloat? {
      (area.textStorage.attribute(.paragraphStyle, at: 4, effectiveRange: nil) as? NSParagraphStyle)?
        .minimumLineHeight
    }
    func kerns() -> [CGFloat?] {
      let stored = area.textStorage.attribute(.kern, at: 4, effectiveRange: nil)
      return [stored as? CGFloat, area.typingAttributes[.kern] as? CGFloat]
    }
    let markedHeight = lineHeight()
    s.header.revision += 1
    s.texts[2] = host.posts.last?.1
    s.styles[2]!.line_height_set = 1
    s.styles[2]!.line_height = 36
    s.styles[2]!.spacing = 2
    host.fieldFace(2)
    host.settleFields()
    checkBidi("after echo")
    check(
      markedHeight != 36 && lineHeight() == markedHeight && kerns() == [nil, nil],
      "restyled marked textarea text")
    area.unmarkText()
    host.textViewDidChangeSelection(area)
    host.textViewDidChange(area)
    settleComposition(host, 2)
    // The completion handler has now seen the candidate. Apply any held reply.
    host.settleFields()
    s.hints[2]!.editor_events = 0
    check(host.commits == ["12 אבג" + mixed], "expected one mixed textarea completion")
    func checkCommittedArea() {
      checkAppearance(" on commit")
      check(host.writes[2] == areaWrites, "rewrote the mixed textarea value on commit")
      check(
        area.markedTextRange == nil && area.text == mixed,
        "textarea commit changed the text or mark")
      check(
        area.selectedRange == NSRange(location: 4, length: 0),
        "textarea commit expected caret {4, 0}, got \(area.selectedRange)")
      check(host.posts.count == beforeBidi + 1, "commit repeated the mixed textarea edit")
    }
    checkCommittedArea()
    host.fieldFace(2)
    checkCommittedArea()
    check(lineHeight() == 36, "the next style pass missed the new line height")
    check(kerns() == [2, 2], "the editor missed its letter-spacing")
    s.styles[2] = nil
    s.nodes[2]!.flags &= ~SceneFlag.layoutRtl
    host.fieldFace(2)
    check(kerns() == [nil, nil], "the editor kept its old letter-spacing")
  }

  static func checkMixedField(_ host: SessionView, _ s: Snapshot, _ single: UITextField) {
    s.setDirection(1, rtl: true)
    s.texts[1] = "א😀ז"
    s.hints[1]!.editor_events = 1
    host.fieldFace(1)
    func checkAppearance(_ suffix: String = "") {
      check(
        single.semanticContentAttribute == .forceRightToLeft,
        "field lost its RTL direction\(suffix)")
      check(single.textAlignment == .right, "field lost its right alignment\(suffix)")
      check(single.returnKeyType == .done, "field missed the Done return key\(suffix)")
    }
    checkAppearance()
    check(single.becomeFirstResponder(), "single-line editor refused focus")
    // The standalone probe has no UIApplication to route UIControl actions.
    let edit = NSStringFromSelector(#selector(SessionView.edit(_:)))
    check(
      single.actions(forTarget: host, forControlEvent: .editingChanged) == [edit],
      "single-line edit handler was not installed")
    func singleSelection() -> NSRange? {
      single.selectedTextRange.map {
        NSRange(
          location: single.offset(from: single.beginningOfDocument, to: $0.start),
          length: single.offset(from: $0.start, to: $0.end))
      }
    }
    guard let middle = single.position(from: single.beginningOfDocument, offset: 3),
      let range = single.textRange(from: middle, to: middle)
    else {
      check(false, "missing single-line position after the emoji")
      return
    }
    single.selectedTextRange = range
    let beforeSingle = host.posts.count
    let singleWrites = host.writes[1]
    single.setMarkedText("a中c", selectedRange: NSRange(location: 1, length: 1))
    host.edit(single)
    func checkSingle(_ step: String) {
      checkAppearance(" \(step)")
      check(
        host.posts.count == beforeSingle + 1 && host.posts.last?.0.node == 1
          && host.posts.last?.1 == "א😀a中cז" && host.posts.last?.2 == .marked,
        "expected one mixed single-line edit \(step)")
      check(
        single.text == "א😀a中cז" && single.markedTextRange.flatMap { single.text(in: $0) } == "a中c",
        "single-line text or mark changed \(step)")
      check(
        singleSelection() == NSRange(location: 4, length: 1),
        "single-line selection changed \(step)")
    }
    checkSingle("before echo")
    s.header.revision += 1
    s.texts[1] = host.posts.last?.1
    host.fieldFace(1)
    host.settleFields()
    checkSingle("after echo")
    host.textFieldDidChangeSelection(single)
    settleSelection()
    check(host.selections.isEmpty, "single-line selection exposed marked text")
    single.unmarkText()
    host.textFieldDidChangeSelection(single)
    host.edit(single)
    settleComposition(host, 1)
    checkAppearance(" on commit")
    check(host.writes[1] == singleWrites, "rewrote the mixed single-line value on commit")
    check(
      single.markedTextRange == nil && single.text == "א😀a中cז",
      "single-line commit changed the text or mark")
    guard let caret = singleSelection() else {
      check(false, "single-line commit lost the selection")
      return
    }
    check(
      caret == NSRange(location: 4, length: 0),
      "single-line commit expected caret {4, 0}, got \(caret)")
    check(host.posts.count == beforeSingle + 1, "commit repeated the mixed single-line edit")

    settleSelection()
    check(
      host.selections.count == 1 && host.selections.last?.0 == 1
        && host.selections.last?.2 == "4 4 none change\nא😀a中cז",
      "missing single-line selection after composition")
    let start = single.beginningOfDocument
    for (a, b) in [(0, 1), (1, 3), (3, 4), (4, 5)] {
      let left = single.position(from: start, offset: a)!
      let right = single.position(from: start, offset: b)!
      single.selectedTextRange = single.textRange(from: left, to: right)
      host.textFieldDidChangeSelection(single)
      settleSelection()
      check(
        host.selections.last?.2 == "\(a) \(b) none change\nא😀a中cז",
        "wrong UTF-16 selection at \(a)..<\(b) in a right-to-left field")
    }
    s.hints[1]!.editor_events = 0
    _ = host.applyTextInputHints(1, single)
    host.selections.removeAll()
    single.selectedTextRange = single.textRange(from: middle, to: middle)

    // A later assignment differs from the live mark. The equal echo above cannot expose an overwrite.
    single.setMarkedText("xyz", selectedRange: NSRange(location: 1, length: 1))
    host.edit(single)
    host.settleFields()
    let markedValue = single.text
    guard let selection = singleSelection(), selection.length == 1, single.markedTextRange != nil
    else {
      check(false, "single-line editor refused a second mark or its selection")
      return
    }
    s.header.revision += 1
    s.texts[1] = "Assigned"
    host.fieldFace(1)
    host.settleFields()
    check(single.text == markedValue, "scene assignment overwrote the single-line mark")
    check(
      single.markedTextRange.flatMap { single.text(in: $0) } == "xyz",
      "scene assignment ended single-line composition")
    check(singleSelection() == selection, "scene assignment moved the single-line selection")
    single.unmarkText()
    host.textFieldDidChangeSelection(single)
    settleComposition(host, 1)
    check(single.text == "Assigned", "single-line editor missed the postponed assignment")
    s.styles[1] = nil
    s.nodes[1]!.flags &= ~SceneFlag.layoutRtl
    host.fieldFace(1)
  }
}
