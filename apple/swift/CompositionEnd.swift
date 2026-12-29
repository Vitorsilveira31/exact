import UIKit

// Measure from both ends because conversion can change the candidate’s length.
@MainActor private final class MarkedRange {
  static let key = unsafeBitCast(MarkedRange.self, to: UnsafeRawPointer.self)
  let generation: UInt32
  var prefix = 0
  var suffix = 0
  var secure = false
  var marked = ""
  /// The app heard the start of this composition.
  var heard = false
  var observer: CFRunLoopObserver?

  init(_ generation: UInt32) { self.generation = generation }

  func update(_ input: TextInputView, _ range: UITextRange) {
    prefix = max(0, input.offset(from: input.textInputStart, to: range.start))
    suffix = max(0, input.offset(from: range.end, to: input.endOfDocument))
    secure = secure || input.textInputIsSecure
    marked = input.textInputText
  }

  func segment(in value: String, editor: TextInputView) -> String {
    let old = marked.utf16
    let new = value.utf16
    let left = new.starts(with: old.prefix(prefix))
    let right = new.suffix(suffix).elementsEqual(old.suffix(suffix))
    let candidate = old.dropFirst(prefix).dropLast(suffix)
    if left && right {
      // An outer insertion can look like a longer conversion that repeats an edge.
      // UIKit advances the caret past the full conversion.
      if prefix > 0 && suffix > 0 && new.count > old.count,
        new.starts(with: old) || new.suffix(old.count).elementsEqual(old),
        editor.textInputSelection?.location == old.count - suffix
      {
        return String(candidate) ?? ""
      }
      return String(new.dropFirst(prefix).dropLast(suffix)) ?? ""
    }
    // A separate edit can shift the mark. Trust only a candidate next to an intact edge.
    if left && new.dropFirst(prefix).starts(with: candidate)
      || right && new.dropLast(suffix).suffix(candidate.count).elementsEqual(candidate)
    {
      return String(candidate) ?? ""
    }
    return ""
  }

  deinit { observer.map(CFRunLoopObserverInvalidate) }
}

// An app with `compositionstart` links the concrete overloads.
extension SessionView {
  @inline(__always) func forgetDraft<T>(_ input: T) {}
  @inline(__always) func keepDraft<T>(_ input: T, _ id: UInt32) {}
  @inline(__always) func confirmDisabled<T>(_ input: T, _ id: UInt32) {}
}

extension SessionView {
  func forgetMarkedRange(_ input: TextInputView) {
    objc_setAssociatedObject(input, MarkedRange.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    // A reused view must not start with the text of its former field.
    forgetDraft(input)
  }

  func awaitingCommit(_ input: TextInputView) -> Bool {
    objc_getAssociatedObject(input, MarkedRange.key) != nil
  }

  func restorePlainEdit(_ input: TextInputView, _ id: UInt32, _ flags: UInt32) {
    guard flags & SceneFlag.fieldComputed != 0, !awaitingCommit(input),
      let hints: ExactSceneFieldHints = snapshot?.row(id, .fieldhints),
      hints.editor_events & 2 != 0
    else { return }
    dirtyFields[id] = (input.textInputText, .composition)
    settleFields()
  }

  func observeMarkedRange(_ input: TextInputView) {
    let id = UInt32(clamping: input.tag)
    let previous = objc_getAssociatedObject(input, MarkedRange.key) as? MarkedRange
    if let range = input.markedTextRange {
      if let previous, previous.observer != nil { return previous.update(input, range) }
      guard views[id] === input, let scene = snapshot, let node = scene.node(id),
        let hints: ExactSceneFieldHints = scene.row(id, .fieldhints), hints.editor_events & 10 != 0
      else { return }
      let mark = MarkedRange(node.generation)
      mark.secure = previous?.secure ?? false
      mark.heard = previous?.heard ?? false
      mark.update(input, range)
      objc_setAssociatedObject(input, MarkedRange.key, mark, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      // Unmarking unchanged text can skip both the edit and selection delegates.
      mark.observer = CFRunLoopObserverCreateWithHandler(
        nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 0
      ) { [weak self, weak input, weak mark] observer, _ in
        guard let self, let input, self.views[id] === input else {
          return CFRunLoopObserverInvalidate(observer)
        }
        if mark?.heard == true { self.confirmDisabled(input, id) }
        if input.markedTextRange == nil { self.textInputDidChangeSelection(input) }
      }
      CFRunLoopAddObserver(CFRunLoopGetMain(), mark.observer, .commonModes)
      // A mark that comes back before the end is delivered continues its composition.
      if previous == nil {
        mark.heard = beginComposition(input, mark.prefix, mark.suffix, hints.editor_events)
      }
      return
    }
    guard let mark = previous, let observer = mark.observer else {
      if previous == nil { keepDraft(input, id) }
      return
    }
    CFRunLoopObserverInvalidate(observer)
    mark.observer = nil
    // UIKit may announce selection before it installs the final candidate.
    DispatchQueue.main.async { [weak self, weak input, weak mark] in
      guard let self, let input, let mark else { return }
      guard input.markedTextRange == nil else { return self.observeMarkedRange(input) }
      self.settleFieldLength(input)
      self.forgetMarkedRange(input)
      self.keepDraft(input, id)
      guard self.views[id] === input, let scene = self.snapshot, let current = scene.node(id),
        mark.generation == current.generation
      else { return }
      guard
        mark.heard || current.flags & SceneFlag.disabled == 0 && !scene.fieldInert(id),
        let target = scene.nativeTarget(id)
      else { return self.settleFields() }
      let value = input.textInputText
      // A controlled editor with only a completion handler has no input turn to settle it.
      let readers = SceneFlag.fieldInput | SceneFlag.fieldChange
      if current.flags & (readers | SceneFlag.fieldComputed) == SceneFlag.fieldComputed,
        self.dirtyFields[id]?.source != .assignment
      {
        self.dirtyFields[id] = (value, .composition)
      }
      let data = mark.segment(in: value, editor: input)
      let secure = mark.secure || input.textInputIsSecure
      let request = UInt64(data.utf8.count) << 1 | (secure ? 1 : 0)
      if !self.nativeInput(target, .compositionend, request: request, value: data + value) {
        self.settleFields()
      }
    }
  }
}
