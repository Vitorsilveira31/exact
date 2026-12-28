import ExactModules

/// The view of a session, which owns the players of its scene.
@MainActor
@_spi(Playback) public protocol ExactPlaybackLevels: AnyObject {
  func playbackLevels(_ id: String) -> AsyncThrowingStream<Double, any Error>
}

extension ExactModuleContext {
  /// How loud the `audio` with this id plays, from 0 to 1, about every 60 ms.
  @_spi(Playback) public func playbackLevels(_ id: String, for call: CallContext)
    -> AsyncThrowingStream<Double, any Error>
  {
    do {
      guard let view = try sdk(call).anchor as? any ExactPlaybackLevels else {
        throw ModuleCallError.cancelled(requestId: call.requestId)
      }
      return view.playbackLevels(id)
    } catch {
      return AsyncThrowingStream { $0.finish(throwing: error) }
    }
  }
}
