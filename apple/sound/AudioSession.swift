import AVFAudio

/// ExactAudioHold uses the same monitor to acquire and release a recording.
func activateSoundSession(longForm: Bool) throws {
  let session = AVAudioSession.sharedInstance()
  objc_sync_enter(session)
  defer { objc_sync_exit(session) }

  let current = session.category
  guard current == .ambient || current == .soloAmbient || current == .playback else { return }
  let category: AVAudioSession.Category = soundSession.playback ? .playback : .ambient
  let options: AVAudioSession.CategoryOptions = soundSession.mixes ? .mixWithOthers : []
  let policy: AVAudioSession.RouteSharingPolicy =
    longForm && category == .playback && !soundSession.mixes ? .longFormAudio : .default
  if longForm || current != .playback,
    current != category || session.categoryOptions != options
      || session.routeSharingPolicy != policy || session.mode != .default
  {
    try session.setCategory(category, mode: .default, policy: policy, options: options)
  }
  try session.setActive(true)
}
