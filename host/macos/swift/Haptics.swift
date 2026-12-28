import AppKit

/// Plays cues on a trackpad that gives feedback. macOS has three patterns for the ten cues, and
/// other hardware does nothing.
@MainActor struct HapticFeedback {
  static func forSession(_: SessionView) -> HapticFeedback { HapticFeedback() }

  func play(_ cue: HapticCue, in _: NSView) {
    let pattern: NSHapticFeedbackManager.FeedbackPattern
    switch cue {
    case .selection, .impactLight, .impactSoft: pattern = .alignment
    case .success, .warning, .error: pattern = .levelChange
    case .impact, .impactMedium, .impactHeavy, .impactRigid: pattern = .generic
    }
    NSHapticFeedbackManager.defaultPerformer.perform(pattern, performanceTime: .now)
  }
}
