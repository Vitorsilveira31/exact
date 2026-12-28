import AVFoundation

@MainActor final class NSSavePanel {
  var nameFieldStringValue = ""
  var allowedContentTypes: [UTType] = []
  var url: URL?
  var answer: ((NSApplication.ModalResponse) -> Void)?
  func beginSheetModal(
    for host: ExactModule, completion: @escaping (NSApplication.ModalResponse) -> Void
  ) {
    host.sheet = self
    answer = completion
  }
  func cancel(_ sender: Any?) { answer?(.cancel) }
}

@MainActor struct Reply {
  let send: (URL?) -> Bool
}

@MainActor class ExactModule {
  var context: ExactModule { self }
  var sheet: NSSavePanel?
  var occupied = false
  var cancel: (() -> Void)?
  func present(_ call: CallContext, start: (ExactModule, Reply) -> () -> Void) async throws -> URL?
  {
    guard !occupied else { throw ModuleCallError.busy(resource: "presentation") }
    defer {
      sheet = nil
      cancel = nil
    }
    return await withTaskCancellationHandler {
      await withCheckedContinuation { continuation in
        cancel = start(
          self,
          Reply { value in
            self.sheet?.answer = nil
            continuation.resume(returning: value)
            return true
          })
      }
    } onCancel: {
      Task { @MainActor in self.cancel?() }
    }
  }
  func destroy() {}
}

@MainActor final class Capture: Recorder {
  let url = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
  var resume: CheckedContinuation<Void, Never>?
  var stops = 0
  var closed = false
  var status = noErr
  func start(_ pid: pid_t) async throws {
    await withCheckedContinuation { resume = $0 }
  }
  func stop() async throws -> Take {
    stops += 1
    try Data([42]).write(to: url)
    return Take(url: url, teardown: status)
  }
  func destroy() async { closed = true }
}

struct LocalSystemAudio_DiscardProcessRecordingArgs {}
struct CallContext {}
struct LocalSystemAudio_StartProcessRecordingArgs { let pid: Double }
struct LocalSystemAudio_StopProcessRecordingArgs {}
enum ModuleCallError: Error {
  case busy(resource: String)
  case declaredRefusal(reason: String)
}

@main struct CheckRecording {
  @MainActor static func wait(until ready: () -> Bool) async {
    let deadline = ContinuousClock.now + .seconds(20)
    while !ready() {
      precondition(ContinuousClock.now < deadline)
      await Task.yield()
    }
  }

  @MainActor static func lifecycle() async throws {
    let module = SystemAudioModule()
    let capture = Capture()
    module.recorder = capture
    func start() async throws -> Bool {
      try await module.startProcessRecording(context: .init(), args: .init(pid: 1))
    }
    func stop() async throws -> Bool {
      try await module.stopProcessRecording(context: .init(), args: .init())
    }
    let setup = Task { try await start() }
    await wait { capture.resume != nil }
    do {
      _ = try await start()
      fatalError("Overlapping start")
    } catch ModuleCallError.busy {}
    module.occupied = true
    Task { @MainActor in capture.resume!.resume() }
    do {
      _ = try await stop()
      fatalError("Presented over another sheet")
    } catch ModuleCallError.busy(resource: "presentation") {}
    guard case .failure(is CancellationError) = await setup.result else { fatalError("Late start") }
    module.occupied = false
    let cancel = Task { try await stop() }
    await wait { module.sheet != nil }
    cancel.cancel()
    do {
      _ = try await cancel.value
      fatalError("Retired call returned")
    } catch is CancellationError {}
    let retry = Task { try await stop() }
    await wait { module.sheet != nil }
    module.sheet!.cancel(nil)
    let saved = try await retry.value
    precondition(!saved && FileManager.default.fileExists(atPath: capture.url.path))
    let failure = Task { try await stop() }
    await wait { module.sheet != nil }
    module.sheet!.url = capture.url.appendingPathComponent("missing")
    module.sheet!.answer!(.OK)
    do {
      _ = try await failure.value
      fatalError("Wrote into a file as a directory")
    } catch is CocoaError {}
    let destination = capture.url.appendingPathExtension("saved")
    defer { try? FileManager.default.removeItem(at: destination) }
    let save = Task { try await stop() }
    await wait { module.sheet != nil }
    module.sheet!.url = destination
    module.sheet!.answer!(.OK)
    let success = try await save.value
    let copy = try Data(contentsOf: destination)
    precondition(success && copy == Data([42]) && capture.stops == 1)
    precondition(!FileManager.default.fileExists(atPath: capture.url.path))

    for action in ["error", "discard", "close", "starting"] {
      let module = SystemAudioModule()
      let capture = Capture()
      module.recorder = capture
      let task = Task {
        try await module.startProcessRecording(context: .init(), args: .init(pid: 1))
      }
      await wait { capture.resume != nil }
      if action == "starting" {
        module.destroy()
        capture.resume!.resume()
        do {
          _ = try await task.value
          fatalError("Started after close")
        } catch is CancellationError {}
        await wait { capture.closed }
        return
      }
      capture.resume!.resume()
      _ = try await task.value
      capture.status = -1
      let finish = Task { try await module.stopProcessRecording(context: .init(), args: .init()) }
      await wait { module.sheet != nil }
      if action == "close" {
        module.destroy()
        guard case .failure(is CancellationError) = await finish.result else {
          fatalError("Late save")
        }
      } else if action == "error" {
        try FileManager.default.removeItem(at: destination)
        module.sheet!.url = destination
        module.sheet!.answer!(.OK)
        do {
          _ = try await finish.value
          fatalError("Lost teardown error")
        } catch ModuleCallError.declaredRefusal(let reason) {
          precondition(reason.contains("saved") && reason.contains("-1"))
        }
        let bytes = try Data(contentsOf: destination)
        precondition(bytes == Data([42]))
      } else {
        module.sheet!.cancel(nil)
        _ = try await finish.value
        _ = try await module.discardProcessRecording(context: .init(), args: .init())
      }
      precondition(!FileManager.default.fileExists(atPath: capture.url.path))
    }
  }
  static func main() async throws {
    guard #available(macOS 14.2, *) else { return }
    try await lifecycle()
    let source = ProcessRecorder.source(37)
    precondition(source.processes == [37] && !source.isExclusive && source.isPrivate)
    if #available(macOS 26, *) { precondition(!source.isProcessRestoreEnabled) }
    let module = SystemAudioModule()
    for pid in [0, -1, 1.5, Double(getpid()), Double(Int32.max)] {
      do {
        _ = try await module.startProcessRecording(context: .init(), args: .init(pid: pid))
        fatalError("Captured an invalid source")
      } catch ModuleCallError.declaredRefusal {}
    }
    do {
      _ = try await module.stopProcessRecording(context: .init(), args: .init())
      fatalError("Returned a recording after a refusal")
    } catch ModuleCallError.declaredRefusal {}
    module.destroy()

    for interleaved in [true, false] {
      let format = AVAudioFormat(
        commonFormat: .pcmFormatFloat32, sampleRate: 48000,
        channels: 2, interleaved: interleaved)!
      let input = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: 64)!
      input.frameLength = 64
      for i in 0..<64 {
        input.floatChannelData![0][i * input.stride] = 0.25
        input.floatChannelData![1][i * input.stride] = -0.5
      }
      let file = try RecordingFile(format.streamDescription.pointee)
      file.append(input.audioBufferList)
      file.append(input.audioBufferList)
      let take = try file.finish(teardown: -1)
      precondition(take.teardown == -1)
      let url = take.url
      defer { try? FileManager.default.removeItem(at: url) }
      let saved = try AVAudioFile(forReading: url)
      precondition(saved.length == 128 && saved.processingFormat.sampleRate == 48000)
      let samples = AVAudioPCMBuffer(pcmFormat: saved.processingFormat, frameCapacity: 128)!
      try saved.read(into: samples)
      for i in 0..<128 {
        precondition(samples.floatChannelData![0][i] == 0.25)
        precondition(samples.floatChannelData![1][i] == -0.5)
      }
      if !interleaved {
        let short = try RecordingFile(format.streamDescription.pointee)
        let buffers = UnsafeMutableAudioBufferListPointer(input.mutableAudioBufferList)
        buffers[1].mDataByteSize /= 2
        short.append(UnsafePointer(buffers.unsafeMutablePointer))
        let path = try short.finish(teardown: noErr).url
        defer { try? FileManager.default.removeItem(at: path) }
        let partial = try AVAudioFile(forReading: path)
        precondition(partial.length == 32)
      }
      let abandoned: URL
      do {
        let empty = try RecordingFile(format.streamDescription.pointee)
        abandoned = empty.url
        do {
          _ = try empty.finish(teardown: noErr)
          fatalError("Published an empty recording")
        } catch ModuleCallError.declaredRefusal {}
      }
      precondition(!FileManager.default.fileExists(atPath: abandoned.path))
    }
  }
}
