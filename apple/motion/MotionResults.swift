import Foundation
import ObjectiveC
import QuartzCore

/// Presenters start tracks before acknowledgement delivers the tickets. Keep just this
/// revision's starts here. A running track retains its own group across later revisions.
@MainActor final class MotionResults {
  private static let key = unsafeBitCast(MotionResults.self, to: UnsafeRawPointer.self)
  var ticket: UInt32 = 0
  var groups: [UInt32: MotionGroup] = [:]
  private var keyframes: [String: MotionStop] = [:]

  static func of(_ host: SessionView) -> MotionResults {
    if let current = objc_getAssociatedObject(host, key) as? MotionResults { return current }
    let results = MotionResults()
    objc_setAssociatedObject(host, key, results, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return results
  }

  func group(_ id: UInt32) -> MotionGroup {
    let group = groups[id] ?? MotionGroup()
    groups[id] = group
    return group
  }

  func follow(_ id: UInt32, _ post: @escaping (UInt32, Bool) -> Bool) {
    let ticket = ticket
    let group = groups[id] ?? MotionGroup()
    group.follow { post(ticket, $0) }
  }

  func begin() {
    groups.removeAll(keepingCapacity: true)
    keyframes = keyframes.filter { $0.value.end != nil }
  }

  /// A host plays the rest of a keyframe track again when its element takes a new size. The
  /// answer stays with the update that started the track.
  func watch(_ id: UInt32, _ animation: CAAnimation, _ track: String, resumes: Bool) {
    let key = "\(id).\(track)"
    let held = resumes ? keyframes[key]?.release() : nil
    let stop = MotionStop(animation, held ?? group(id).start())
    animation.delegate = stop
    keyframes[key] = stop
  }
}

@MainActor final class MotionGroup {
  private var pending = 0
  private var cancelled = false
  private var answers: [(Bool) -> Bool] = []

  func watch(_ animation: CAAnimation) {
    animation.delegate = MotionStop(animation, start())
  }

  func start() -> (Bool) -> Void {
    pending += 1
    var ended = false
    return { finished in
      guard !ended else { return }
      ended = true
      self.pending -= 1
      self.cancelled = self.cancelled || !finished
      self.flush()
    }
  }

  func follow(_ answer: @escaping (Bool) -> Bool) {
    answers.append(answer)
    flush()
  }

  private func flush() {
    guard pending == 0, !answers.isEmpty else { return }
    let ready = answers
    answers.removeAll()
    // Never reenter the runner during paint or while it drains commands.
    DispatchQueue.main.async {
      for answer in ready { self.deliver(answer) }
    }
  }

  private func deliver(_ answer: @escaping (Bool) -> Bool) {
    if !answer(!cancelled) {
      // A captured host between revisions cannot yet post a shown input.
      DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(16)) { self.deliver(answer) }
    }
  }
}

private final class MotionStop: NSObject, CAAnimationDelegate {
  let previous: CAAnimationDelegate?
  private(set) var end: ((Bool) -> Void)?

  init(_ animation: CAAnimation, _ end: @escaping (Bool) -> Void) {
    previous = animation.delegate
    self.end = end
  }

  func release() -> ((Bool) -> Void)? {
    defer { end = nil }
    return end
  }

  func animationDidStop(_ anim: CAAnimation, finished flag: Bool) {
    previous?.animationDidStop?(anim, finished: flag)
    DispatchQueue.main.async { self.release()?(flag) }
  }
}

@MainActor func watchMotion(_ host: SessionView, _ id: UInt32, _ animation: CAAnimation) {
  MotionResults.of(host).group(id).watch(animation)
}

@MainActor func watchMotion(
  _ host: SessionView, _ id: UInt32, _ animation: CAAnimation, _ track: String, _ resumes: Bool
) {
  MotionResults.of(host).watch(id, animation, track, resumes: resumes)
}

@MainActor func beginMotionResults(_ host: SessionView) {
  MotionResults.of(host).begin()
}

@MainActor func exitMotionResult(_ host: SessionView, _ id: UInt32) -> () -> Void {
  let end = MotionResults.of(host).group(id).start()
  return { end(true) }
}

/// A fill can move to a different layer. The old layer will report a cancelled copy.
@MainActor func transferMotion(_ copy: CABasicAnimation) {
  guard let old = copy.delegate as? MotionStop, let end = old.release() else { return }
  copy.delegate = old.previous
  copy.delegate = MotionStop(copy, end)
}
