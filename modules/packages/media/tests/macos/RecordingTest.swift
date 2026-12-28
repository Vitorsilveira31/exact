@_spi(Recorder) import ExactAppModules
import ExactModules
import Foundation

// Hold the start reply until Stop has retired the meter, while the recorder
// is still available to a late callback.
class ExactMediaModule: ExactModule {
  func onControlStart(_ observe: @escaping () -> Void) {}

  let session = ExactMediaSession()
  let started = AsyncStream<Void>.makeStream()
  var start: Task<Void, Error>?
  private var reply: CheckedContinuation<Void, Never>?

  func startAudioRecording(
    context call: CallContext, args: ExactMedia_StartAudioRecordingArgs
  ) async throws {
    try await session.startAudioRecording(context: call, args: args)
    await withCheckedContinuation(isolation: MainActor.shared) {
      reply = $0
      started.continuation.yield()
    }
  }

  func stopAudioRecording(
    context call: CallContext, args: ExactMedia_StopAudioRecordingArgs
  ) async throws -> RecordingOutput {
    reply!.resume()
    try await start!.value
    precondition(
      session.withRecorder { $0.isMeteringEnabled } == false, "Late start rearmed the meter")
    return try await session.stopAudioRecording(context: call, args: args)
  }
}

@main struct RecordingTest {
  @MainActor static func main() async throws {
    DispatchQueue.main.asyncAfter(deadline: .now() + 20) { fatalError("No recorder reply") }
    let context = ExactModuleContext()
    let module = ExactMediaProvider().init(context: context) as! MeteredExactMediaModule
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1,
      origin: .userGesture, userActivation: true, foreground: true)
    var levels = module.audioLevel(context: call).makeAsyncIterator()
    let idle = await levels.next()
    precondition(idle == 0)
    module.start = Task {
      defer { module.started.continuation.finish() }
      try await module.startAudioRecording(context: call, args: .init())
    }
    var pending = module.started.stream.makeAsyncIterator()
    guard await pending.next() != nil else { fatalError("Recorder did not start") }
    _ = try await module.stopAudioRecording(context: call, args: .init())
    let stopped = await levels.next()
    precondition(stopped == 0)
    module.destroy()
    await module.session.destroy(sessionId: 1)
    context.close()
    try await recordingPaths()
  }

  @MainActor static func recordingPaths() async throws {
    let files = FileManager.default
    let directory = files.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try files.createDirectory(at: directory, withIntermediateDirectories: false)
    defer { try? files.removeItem(at: directory) }
    let session = ExactMediaSession(tempDirectory: directory)
    let host = ExactSDKHost()
    defer { host.close() }
    func bind(_ module: ExactModuleContext, _ id: UInt64, grants: Set<String>) -> CallContext {
      let call = CallContext(
        sessionId: 1, generation: 1, owner: 1, requestId: id,
        origin: .userGesture, userActivation: true, foreground: true)
      host.begin(call) { true }
      host.bind(module, call, grants: grants)
      return call
    }
    let recorder = ExactModuleContext()
    let reader = ExactModuleContext()
    let record = bind(recorder, 1, grants: ["media.microphone"])
    let read = bind(reader, 2, grants: ["fs.read"])
    let denied = bind(reader, 3, grants: [])
    try recorder.register(session, for: record)

    var clips: [String: Data] = [:]
    for _ in 0..<2 {
      try await session.startAudioRecording(context: record, args: .init())
      let result = try await session.stopAudioRecording(context: record, args: .init())
      guard let path = result.path, path.hasPrefix("app:/tmp/") else {
        fatalError("Stop returned no temporary recording path")
      }
      do {
        _ = try await reader.readFile(path, for: denied)
        fatalError("Read a recording without fs.read")
      } catch ModuleCallError.grantDenied(capability: "fs.read") {}
      clips[path] = try await reader.readFile(path, for: read)
    }
    precondition(clips.count == 2, "Two takes returned the same path")
    for (path, bytes) in clips {
      let retry = try await reader.readFile(path, for: read)
      precondition(!bytes.isEmpty && retry == bytes)
    }
    await session.destroy(sessionId: record.sessionId)
    let remaining = try files.contentsOfDirectory(atPath: directory.path)
    precondition(remaining.isEmpty)
  }
}
