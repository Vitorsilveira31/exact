@MainActor extension MacGestureInput {
  func playHaptic(_ kind: UInt32, in host: SessionView, swipe: Bool) {
    guard swipe, kind == 1 || kind == 3 else { return }
    HapticFeedback.forSession(host).play(kind == 1 ? .impactLight : .impactRigid, in: host)
  }
}
