import Foundation

#if os(iOS)
  private import AVFAudio

  /// Keep one hold per player or utterance. Stop that player before ending its hold.
  /// A different policy throws ModuleCallError.busy while another hold is active.
  public final class ExactAudioHold: Sendable {
    public enum Policy: Sendable {
      case ambient
      case voicePrompt
      case recording
      case controlRecording

      fileprivate func apply(to audio: AVAudioSession) throws {
        switch self {
        case .ambient:
          try audio.setCategory(.ambient, mode: .default)
        case .voicePrompt:
          try audio.setCategory(
            .playback, mode: .voicePrompt,
            options: [.duckOthers, .interruptSpokenAudioAndMixWithOthers])
        case .recording:
          try audio.setCategory(.playAndRecord, mode: .default, options: .defaultToSpeaker)
        case .controlRecording:
          try audio.setCategory(.playAndRecord, mode: .default, options: .mixWithOthers)
        }
      }
    }

    private struct Settings: Equatable {
      let category: AVAudioSession.Category
      let mode: AVAudioSession.Mode
      let options: AVAudioSession.CategoryOptions

      init(_ audio: AVAudioSession) {
        category = audio.category
        mode = audio.mode
        options = audio.categoryOptions
      }

      func restore(_ audio: AVAudioSession) {
        try? audio.setCategory(category, mode: mode, options: options)
      }
    }

    // The platform session owns its holders. Keep its monitor through each transition
    // so the last deactivation cannot overtake a new activation.
    private final class Active {
      let policy: Policy
      let previous: Settings
      let applied: Settings
      var holders: Set<ObjectIdentifier> = []

      init(_ audio: AVAudioSession, _ policy: Policy) throws {
        self.policy = policy
        let saved = Settings(audio)
        try policy.apply(to: audio)
        do {
          try audio.setActive(true)
        } catch {
          saved.restore(audio)
          throw error
        }
        previous = saved
        applied = Settings(audio)
      }
    }

    private final class Key: Sendable {}
    private static let key = Key()

    public init(_ policy: Policy) throws {
      let audio = AVAudioSession.sharedInstance()
      objc_sync_enter(audio)
      defer { objc_sync_exit(audio) }
      let key = Unmanaged.passUnretained(Self.key).toOpaque()
      let active: Active
      if let current = objc_getAssociatedObject(audio, key) as? Active {
        guard current.policy == policy, current.applied == Settings(audio) else {
          throw ModuleCallError.busy(resource: "audioSession")
        }
        active = current
      } else {
        active = try Active(audio, policy)
        objc_setAssociatedObject(audio, key, active, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      }
      active.holders.insert(ObjectIdentifier(self))
    }

    /// Safe to call from both cancellation and completion.
    public func end() {
      let audio = AVAudioSession.sharedInstance()
      objc_sync_enter(audio)
      defer { objc_sync_exit(audio) }
      let key = Unmanaged.passUnretained(Self.key).toOpaque()
      guard let active = objc_getAssociatedObject(audio, key) as? Active,
        active.holders.remove(ObjectIdentifier(self)) != nil, active.holders.isEmpty
      else { return }
      objc_setAssociatedObject(audio, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
      // A player outside the provider API may have taken over the session.
      guard active.applied == Settings(audio) else { return }
      try? audio.setActive(false, options: .notifyOthersOnDeactivation)
      active.previous.restore(audio)
    }

    deinit { end() }
  }
#endif
