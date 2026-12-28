@MainActor
extension GestureSessionHost {
  func retune(_ node: UInt64, from: String, to: String) -> Bool {
    if from == to { return true }
    guard changesSwipeCues, let raw else { return false }
    var old = from
    var new = to
    return old.withUTF8 { a in
      new.withUTF8 { b in
        exact_gesture_retune(raw, node, a.baseAddress, a.count, b.baseAddress, b.count)
      }
    }
  }

  func drainHaptics(swipe: Bool = false) {
    guard let view = sessionView else { return }
    withUnsafeTemporaryAllocation(of: UInt32.self, capacity: 8) { kinds in
      while let raw {
        let count = exact_gesture_take_haptics(raw, kinds.baseAddress, kinds.count)
        for kind in kinds.prefix(count) { playHaptic(kind, in: view, swipe: swipe) }
        if count < kinds.count { return }
      }
    }
  }

  // A drop handler can synchronously replace the scene. Leave Rust before calling it.
  func gestureCommits() -> [(UInt64, UInt32, String)] {
    typealias Commit = (UInt64, UInt32, String)
    var items: [Commit] = []
    withUnsafeMutablePointer(to: &items) { ptr in
      _ = exact_gesture_take_commits(raw, ptr) { ctx, node, wire, bytes, len in
        let payload = UnsafeBufferPointer(start: bytes, count: len)
        let value = String(decoding: payload, as: UTF8.self)
        ctx?.assumingMemoryBound(to: [Commit].self).pointee.append((node, wire, value))
      }
    }
    return items
  }
}
