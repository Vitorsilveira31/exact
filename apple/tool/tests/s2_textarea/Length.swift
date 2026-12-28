import UIKit

extension TextAreaProbeMain {
  // A text area with `maxlength` cuts a paste and a composition before they enter the text, so one
  // Undo returns to the text before them (LLP 1172.015).
  static func checkLimitedTextarea(_ host: SessionView, _ scene: Snapshot, _ area: SceneTextArea) {
    let hints = scene.hints[2]!
    scene.hints[2]!.max_length_plus_one = 5
    func start() {
      scene.texts[2] = "ab"
      host.fieldFace(2)
      host.settleFields()
      area.text = "ab"
      area.selectedRange = NSRange(location: 2, length: 0)
      area.undoManager?.removeAllActions()
    }
    func wait(_ done: () -> Bool) {
      let deadline = Date(timeIntervalSinceNow: 5)
      while !done() && deadline.timeIntervalSinceNow > 0 {
        RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.02))
      }
    }

    check(area.becomeFirstResponder(), "textarea refused focus")
    start()
    check(area.pasteDelegate === host, "a limited textarea must insert its own paste")
    area.paste(itemProviders: [NSItemProvider(object: "XYZW" as NSString)])
    wait { area.text != "ab" }
    check(area.text == "abXY", "a textarea must cut a paste: \(area.text!)")
    area.undoManager?.undo()
    check(area.text == "ab", "Undo must remove the paste from a textarea: \(area.text!)")
    area.undoManager?.redo()
    check(area.text == "abXY", "Redo must return the paste to a textarea: \(area.text!)")

    start()
    area.setMarkedText("nihao", selectedRange: NSRange(location: 5, length: 0))
    check(area.text == "abnihao" && area.markedTextRange != nil, "a textarea must keep its mark")
    // Without its memory of the mark, the field cannot cut the text after the commit.
    host.forgetFieldLength(area)
    area.unmarkText()
    check(area.text == "abni", "a textarea must cut a composition: \(area.text!)")
    // The app takes the value. Without that, the field returns to "ab" and forgets its steps.
    scene.texts[2] = "abni"
    host.fieldFace(2)
    host.settleFields()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(
      area.text == "abni" && area.undoManager?.canUndo == true,
      "a cut composition must stay until Undo: \(area.text!)")
    area.undoManager?.undo()
    check(area.text == "ab", "Undo must remove the composition from a textarea: \(area.text!)")
    area.undoManager?.redo()
    check(area.text == "abni", "Redo must return the composition to a textarea: \(area.text!)")

    scene.hints[2]!.editor_events = 32
    for (paste, kept) in [
      ("Aか\u{3099}", "A"), ("👍🏽", ""), ("🇯🇵", ""), ("👩‍🔬", ""), ("か\u{3099}X", "か\u{3099}"),
    ] {
      start()
      area.selectedRange = NSRange(0..<2)
      scene.hints[2]!.max_length_plus_one = 3
      area.paste(itemProviders: [NSItemProvider(object: paste as NSString)])
      wait { area.text != "ab" }
      check(area.text == kept, "paste \(paste) kept \(area.text!)")
      area.undoManager?.undo()
      check(area.text == "ab", "Undo must restore the selection after a cut paste")
    }
    start()
    scene.hints[2]!.max_length_plus_one = 5
    area.setMarkedText("Aか\u{3099}", selectedRange: NSRange(3..<3))
    check(area.text == "abAか\u{3099}", "the marked syllable must stay whole")
    area.unmarkText()
    check(area.text == "abA", "the commit must omit the whole syllable")

    scene.hints[2] = hints
    host.forgetFieldLength(area)
    scene.texts[2] = "Settled"
    host.fieldFace(2)
    host.settleFields()
    check(area.pasteDelegate == nil, "an unlimited textarea must keep UIKit's paste")
  }
}
