@_spi(Playback) import ExactAppModules
import ExactModules

/// Each provider of this package gets it, whichever recorder it has.
extension ExactModule {
  func playbackLevel(context call: CallContext, args: ExactMedia_PlaybackLevelStreamInput)
    -> AsyncThrowingStream<Double, any Error>
  {
    context.playbackLevels(args.id, for: call)
  }
}
