import ObjectiveC.runtime

/// Stands in for the trackpad, which feels a cue only below a finger.
final class PressRecorder: NSObject, NSHapticFeedbackPerformer {
  var patterns: [NSHapticFeedbackManager.FeedbackPattern] = []
  func perform(
    _ pattern: NSHapticFeedbackManager.FeedbackPattern,
    performanceTime _: NSHapticFeedbackManager.PerformanceTime
  ) { patterns.append(pattern) }

  @MainActor static func install() -> PressRecorder {
    let recorder = PressRecorder()
    let performer = #selector(getter: NSHapticFeedbackManager.defaultPerformer)
    let answer: @convention(block) (AnyObject) -> AnyObject = { _ in recorder }
    method_setImplementation(
      class_getClassMethod(NSHapticFeedbackManager.self, performer)!,
      imp_implementationWithBlock(answer))
    return recorder
  }
}
