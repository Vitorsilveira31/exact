import UIKit

private final class SubmitObservation {
  static let key = unsafeBitCast(SubmitObservation.self, to: UnsafeRawPointer.self)
}
extension SessionView {
  func rememberFieldDelivery(_ id: UInt32, _ value: String) {
    guard let field = views[id] as? TextInputView,
      let node = snapshot?.node(id), node.flags & SceneFlag.fieldSubmit != 0
    else { return }
    if let line = field as? UITextField { clearUnpostedFieldCapture(line) }
    if fieldValues[id] != nil { dirtyFields[id] = (value, .input) }
    objc_setAssociatedObject(field, SubmitObservation.key, value, .OBJC_ASSOCIATION_COPY_NONATOMIC)
  }
  func settleFieldDelivery(_ id: UInt32, _ field: TextInputView) {
    if fieldValues[id] != nil {
      objc_setAssociatedObject(field, SubmitObservation.key, nil, .OBJC_ASSOCIATION_COPY_NONATOMIC)
    }
  }
  @objc func textFieldShouldReturn(_ field: UITextField) -> Bool {
    settleFieldLength(field)
    if handlePromptReturn(field) { return false }
    return returnField(field)
  }

  func returnField(_ field: TextInputView) -> Bool {
    let id = UInt32(clamping: field.tag)
    if fieldCompletion(field, .returnKey) {
      return field.markedTextRange != nil
        || (snapshot?.node(id)?.flags ?? 0) & SceneFlag.fieldSubmit == 0
    }
    guard views[id] === field, session != nil, let snapshot, let node = snapshot.node(id),
      node.flags & SceneFlag.fieldSubmit != 0, !snapshot.fieldInert(id),
      field.textInputIsEnabled, field.markedTextRange == nil,
      let shown = snapshot.shown(
        ExactSceneTarget(
          revision: snapshot.header.revision,
          node: id, generation: node.generation))
    else { return true }
    let value = field.textInputText
    #if FIELD_CHANGE && (CAPTURED_SHOWN || CANVAS_FIELD_EVENTS)
      guard
        settleReturnFieldInput(
          field, value, shown, flags: node.flags, capture: changeDrafts[id]?.heldCapture)
      else { return false }
      if changeDrafts[id] != nil {
        changeDrafts[id] = FieldChangeDraft(original: value, owner: nil)
      }
    #else
      guard settleReturnFieldInput(field, value, shown, flags: node.flags, capture: nil) else {
        return false
      }
    #endif
    deliverFieldSubmit(shown)
    return false
  }

  func settleReturnFieldInput(
    _ field: TextInputView, _ value: String, _ shown: ShownTarget, flags: UInt32,
    capture: FieldCapture?
  ) -> Bool {
    let id = shown.target.node
    let observed = objc_getAssociatedObject(field, SubmitObservation.key) as? String
    let pending = dirtyFields[id] != nil || composingFields[id] != nil
    let last = pending ? observed ?? fieldValues[id] : fieldValues[id] ?? observed
    let heldComposition = composingFields[id]?.candidate.map { _ in
      compositionCapture(id, extending: FieldCapture())
    }
    return flags & (SceneFlag.fieldInput | SceneFlag.fieldChange) == 0
      || (last ?? "").utf8.elementsEqual(value.utf8)
      || deliverText(
        shown, value,
        capture: capture ?? heldComposition ?? (field as? UITextField).map {
          unpostedFieldCapture($0, matching: value) ?? FieldCapture().extending($0)
        } ?? FieldCapture())
  }

  func deliverFieldSubmit(_ shown: ShownTarget) {
    guard let session else { return }
    var target = shown.target
    var queued = false
    if !postFieldSubmit(session, &target, shown.authority.raw, &queued) {
      refuse(sessionError())
    }
    if queued { runPosted(shown: true) }
  }
}
