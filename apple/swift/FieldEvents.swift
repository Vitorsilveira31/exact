import UIKit

extension SessionView {
  func textInputFocus(_ input: TextInputView, focused: Bool) {
    let kind: SceneNativeEvent = focused ? .focus : .blur
    let id = UInt32(clamping: input.tag)
    guard views[id] === input, let snapshot, let node = snapshot.node(id),
      !snapshot.fieldInert(id), node.flags & SceneFlag.disabled == 0
    else { return }
    let listener = kind == .focus ? SceneFlag.fieldFocus : SceneFlag.fieldBlur
    #if CANVAS_FIELD_EVENTS
      let hears = node.flags & SceneFlag.fieldPolicy == 0 || node.flags & listener != 0
    #else
      let hears = node.flags & listener != 0
    #endif
    let target = hears ? snapshot.nativeTarget(id) : nil
    if pairFocus(self, id, target, kind) { return }
    if let target { nativeInput(target, kind) }
  }
}

@inline(__always)
private func pairFocus<T, U>(_: T, _: UInt32, _: U, _: SceneNativeEvent) -> Bool { false }
