import UIKit

#if CAPTURED_SHOWN || CANVAS_FIELD_EVENTS
  typealias NativeTarget = ShownTarget

  // Every selected native event source uses the authority for this revision.
  func publishShownInputs(_ snapshot: Snapshot, _ session: UnsafeMutableRawPointer?) {
    if let session {
      snapshot.authority = exact_session_shown_identity(session).map(ShownAuthority.init)
    }
  }
#else
  struct NativeTarget {
    var target: ExactSceneTarget
  }
#endif

extension Snapshot {
  func nativeTarget(_ id: UInt32) -> NativeTarget? {
    guard let node = node(id) else { return nil }
    let target = ExactSceneTarget(revision: header.revision, node: id, generation: node.generation)
    #if CAPTURED_SHOWN || CANVAS_FIELD_EVENTS
      return shown(target)
    #else
      return NativeTarget(target: target)
    #endif
  }
}

extension SceneNativeEvent {
  /// Whether a press, a key or a choice ends in this event. A captured session decides by the
  /// input itself.
  fileprivate var followsAPerson: Bool {
    switch self {
    case .activate, .submit, .controlchange, .doubletap, .swipeleft, .swiperight: return true
    default: return false
    }
  }
}

extension SessionView {
  @discardableResult func nativeInput(
    _ input: NativeTarget, _ kind: SceneNativeEvent, request: UInt64 = 0,
    value: String = "", reportError: Bool = true
  ) -> Bool {
    guard postNativeInput(input, kind, request: request, value: value, reportError: reportError)
    else { return false }
    runPosted(shown: true, activation: kind.followsAPerson)
    return true
  }

  func postNativeInput(
    _ input: NativeTarget, _ kind: SceneNativeEvent, request: UInt64 = 0,
    value: String = "", reportError: Bool = true
  ) -> Bool {
    settleFocusLoss(self)
    guard let session else { return false }
    var target = input.target
    let bytes = Array(value.utf8)
    #if CAPTURED_SHOWN || CANVAS_FIELD_EVENTS
      var queued = false
      let accepted = bytes.withUnsafeBufferPointer {
        exact_session_native(
          session, &target, input.authority.raw, kind.rawValue, request,
          $0.baseAddress, $0.count, &queued)
      }
    #else
      let accepted = bytes.withUnsafeBufferPointer {
        exact_session_native(session, &target, kind.rawValue, request, $0.baseAddress, $0.count)
      }
      let queued = accepted
    #endif
    if !accepted && reportError { refuse(sessionError()) }
    guard queued else { return false }
    #if RESIDENT
      // Images can finish loading during a press. Their results are not additional user inputs.
      if kind != .load && kind != .imageerror { hostWitness.delivered() }
    #endif
    return true
  }
}

@inline(__always) private func settleFocusLoss<T>(_: T) {}
