import UIKit

@MainActor private final class CompositionStart {
  static let key = unsafeBitCast(CompositionStart.self, to: UnsafeRawPointer.self)
  var draft = ComposedDraft()

  static func of(_ input: TextInputView) -> CompositionStart {
    if let start = objc_getAssociatedObject(input, key) as? CompositionStart { return start }
    let start = CompositionStart()
    objc_setAssociatedObject(input, key, start, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return start
  }
}

extension SessionView {
  func forgetDraft(_ input: TextInputView) {
    objc_setAssociatedObject(input, CompositionStart.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  func keepDraft(_ input: TextInputView, _ id: UInt32) {
    guard !input.textInputIsSecure, let selection = input.textInputSelection,
      let hints: ExactSceneFieldHints = snapshot?.row(id, .fieldhints), hints.editor_events & 8 != 0
    else { return }
    CompositionStart.of(input).draft = ComposedDraft(
      text: input.textInputText, selection: selection)
  }

  /// Tells the app of the start, and answers whether it did.
  func beginComposition(
    _ input: TextInputView, _ head: Int, _ tail: Int, _ events: UInt32
  ) -> Bool {
    guard events & 8 != 0, let target = snapshot?.nativeTarget(UInt32(clamping: input.tag)) else {
      return false
    }
    let start = CompositionStart.of(input)
    let shown = input.textInputText
    let data = start.draft.replaced(in: shown, head: head, tail: tail)
    let units = shown.utf16
    let rest = String(decoding: Array(units.prefix(head)) + units.suffix(tail), as: UTF16.self)
    let value = data == nil ? rest : start.draft.text
    let request = UInt64((data ?? "").utf8.count) << 1 | (input.textInputIsSecure ? 1 : 0)
    return nativeInput(
      target, .compositionstart, request: request, value: (data ?? "") + value)
  }

  /// UIKit can leave the marked range in an editor that the app disables or makes read-only.
  func confirmDisabled(_ input: TextInputView, _ id: UInt32) {
    guard input.markedTextRange != nil, let scene = snapshot, let flags = scene.node(id)?.flags,
      flags & (SceneFlag.disabled | SceneFlag.fieldReadonly) != 0
        || flags & SceneFlag.editable == 0 || scene.fieldInert(id)
    else { return }
    input.unmarkText()
  }
}
