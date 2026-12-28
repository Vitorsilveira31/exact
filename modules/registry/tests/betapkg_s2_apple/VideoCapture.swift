// Compiled in the provider file so the probe can drive the real delegate queue.
private func movieCall(_ id: UInt64 = 1) -> CallContext {
  context(request: id, gesture: true)
}

extension ExactModuleContext {
  func cameraPermission(_ call: CallContext) async throws -> Bool {
    if call.requestId == 9 {
      return try await withSDKResult(call, facility: "camera") { _ in {} }
    }
    return call.requestId != 2
  }
}

private final class PreviewModule: ExactMediaModule, MoviePreview {
  let cameraQueue = DispatchQueue(label: "probe.preview")
  var live: AVCaptureSession?
  var onPrompt: () -> Void = {}

  func movieSource() throws -> (DispatchQueue, @Sendable () throws -> AVCaptureSession)? {
    guard let live else { return nil }
    return (
      cameraQueue,
      {
        guard live.isRunning else {
          throw ModuleCallError.custom(code: "CameraUnavailable", message: "Wait for a picture.")
        }
        return live
      }
    )
  }
}

private final class Shutter: NSObject, AVCaptureVideoDataOutputSampleBufferDelegate {
  var pictures = 0
  func captureOutput(
    _ output: AVCaptureOutput, didOutput sample: CMSampleBuffer,
    from connection: AVCaptureConnection
  ) { pictures += 1 }
}

extension MovieCapture {
  func checkCamera(_ checks: Checks, live: AVCaptureSession? = nil) async throws {
    try await perform { [self] in
      let session = capture!
      let device = (session.inputs[0] as! AVCaptureDeviceInput).device
      checks.that(session.isRunning && (live == nil || live === session), "wrong preview session")
      checks.that(device.position == (live == nil ? .back : .front), "wrong lens")
      checks.that(
        session.inputs.count == 2
          && (session.inputs.last as? AVCaptureDeviceInput)?.device.position == .unspecified
          && session.outputs.count == 2 && session.outputs.last is AVCaptureAudioDataOutput
          && session.outputs.last?.sampleBufferDelegate === self,
        "missing microphone")
      if live != nil {
        checks.that(
          session.sessionPreset == .inputPriority && device.activeFormat?.dimensions.width == 1280
            && device.activeVideoMinFrameDuration == CMTime(value: 1, timescale: 60)
            && device.activeVideoMaxFrameDuration == device.activeVideoMinFrameDuration,
          "lost camera format at commit")
        let video = session.outputs.first as! AVCaptureVideoDataOutput
        checks.that(video.sampleBufferDelegate === self, "missing movie delegate")
        checks.that(abs(movie!.video.transform.b - 1) < 0.001, "wrong turn for rotated buffers")
        video.sampleBufferDelegate?.captureOutput?(video, didOutput: try frame(0), from: video.link)
        try accept(packet(0), video: false)
      }
    }
  }

  func shortest(_ checks: Checks) async throws {
    try await perform { [self] in
      try accept(packet(-100), video: false)
      try accept(frame(-80), video: true)
      try accept(frame(-40), video: true)
      try accept(frame(0), video: true)
      checks.that(firstPicture?.presentationTimeStamp == ms(0), "kept a stale opening picture")
      try accept(packet(5), video: false)
      try accept(frame(100), video: true)
    }
  }

  func drain() async {
    await withCheckedContinuation { done in queue.async { done.resume() } }
  }

  func interrupt() async {
    await withCheckedContinuation { done in
      queue.async { [self] in
        NotificationCenter.default.post(
          name: AVCaptureSession.wasInterruptedNotification, object: capture)
        done.resume()
      }
    }
  }

  func sharesQueue(with other: MovieCapture) -> Bool { queue === other.queue }

  func enqueueSamples(_ checks: Checks) {
    queue.async { [self] in
      do {
        for t in [0, 100, 200] {
          try accept(frame(t), video: true)
          try accept(packet(t), video: false)
        }
      } catch {
        checks.that(false, "could not enqueue samples")
      }
    }
  }
}

extension ExactMediaModule {
  private func microphonePermission(_ call: CallContext) async throws -> Bool {
    await Task.yield()
    (self as? PreviewModule)?.onPrompt()
    return call.requestId != 3
  }

  static func probeCapture(_ checks: Checks) async throws {
    let host = ExactSDKHost()
    let provider = PreviewModule(context: ExactModuleContext())
    let sessions = ExactMediaAudioSessions.process
    func start(_ request: UInt64, limit: Int64? = nil, hd: Bool = false) async throws {
      let call = movieCall(request)
      host.begin(call) { true }
      host.bind(provider.context, call, grants: ["media.camera", "media.microphone"])
      defer { host.retire(request) }
      let args =
        hd
        ? ExactMedia_StartVideoRecordingArgs(
          facingMode: .environment, width: 1280, height: 720, frameRate: 60)
        : ExactMedia_StartVideoRecordingArgs(facingMode: .environment, maxDuration: limit)
      try await provider.startVideoRecording(context: call, args: args)
    }
    provider.live = AVCaptureSession()
    for (id, input) in [(2, "camera"), (3, "microphone")] {
      do {
        try await start(UInt64(id))
        checks.that(false, "recorded without \(input)")
      } catch {
        checks.that(
          error as? ModuleCallError == .permissionDenied(detail: "Allow \(input) access to record.")
            && !provider.busy,
          "wrong permission refusal")
      }
    }
    provider.live = nil
    func refused(_ message: String, _ work: () async throws -> Void) async {
      var notRecording = false
      do {
        try await work()
      } catch ModuleCallError.custom("NotRecording", _) {
        notRecording = true
      } catch {}
      checks.that(notRecording, message)
    }
    func stop() async throws {
      _ = try await provider.stopVideoRecording(context: movieCall(), args: .init())
    }
    func mute() async throws {
      try await provider.setVideoRecordingMuted(context: movieCall(), args: .init(muted: true))
    }
    for (name, operation) in [("mute", mute), ("stop", stop)] {
      let pending = Task { try await start(9) }
      while provider.opening == nil { await Task.yield() }
      await refused("wrong refusal during permission", operation)
      checks.that(provider.opening?.isCancelled != false, "\(name) left a start pending")
      let started: Void? = try? await pending.value
      checks.that(
        started == nil && !provider.busy, "\(name) during permission opened the microphone")
    }

    let cancelled = MovieCapture(queue: provider.queue)
    cancelled.cancel()
    let opened: Void? = try? await cancelled.start(orientation: .portrait)
    checks.that(opened == nil && sessions.holderCount == 0, "cancelled start opened the microphone")
    let invalid: Void? = try? await start(4)
    checks.that(
      invalid == nil && !provider.busy && sessions.holderCount == 0,
      "a missing clock left a capture active")
    try await start(5)
    await provider.movie?.drain()
    checks.that(!provider.busy && sessions.holderCount == 0, "timeout held the microphone")

    try await start(6)
    do {
      try await start(7)
      checks.that(false, "opened a second take")
    } catch {
      checks.that(error as? ModuleCallError == .busy(resource: "microphone"), "wrong busy refusal")
    }
    let take = try provider.current()
    await take.interrupt()
    await take.drain()
    checks.that(!provider.busy, "interruption held the microphone")
    checks.that((try? provider.current()) == nil, "an interrupted take stayed current")
    await refused("wrong refusal after interruption", mute)
    await refused("stop accepted an interrupted take", stop)
    try await start(8)
    let next = try provider.current()
    checks.that(next.sharesQueue(with: take), "restart could overtake teardown")
    checks.that(next !== take && sessions.holderCount == 1, "restart did not own the microphone")
    await refused("wrong queued mute refusal") { try await take.mute(true) }
    await refused("wrong queued stop refusal") { _ = try await take.finish(provider.session) }
    next.enqueueSamples(checks)
    let clip = try await provider.stopVideoRecording(context: movieCall(), args: .init())
    checks.that(clip.durationMs == 300 && clip.path != nil, "stop lost queued samples")
    checks.that(
      provider.movie == nil && !provider.busy && sessions.holderCount == 0,
      "stop held the microphone")
    try await provider.session.removeFile(clip.path!)
    for limit: Int64? in [200, nil] {
      try await start(11, limit: limit)
      let short = try provider.current()
      short.enqueueSamples(checks)
      if limit == nil { await short.interrupt() }
      await short.drain()
      checks.that(
        sessions.holderCount == 0 && provider.busy,
        "automatic stop lost the take or held the microphone")
      await refused("mute accepted a finished movie", mute)
      let saved = try await provider.stopVideoRecording(context: movieCall(), args: .init())
      checks.that(saved.durationMs == (limit ?? 300), "wrong duration after automatic stop")
      try await provider.session.removeFile(saved.path!)
    }
    let live = AVCaptureSession()
    let input = try AVCaptureDeviceInput(device: AVCaptureDevice(.front))
    let screen = AVCaptureVideoDataOutput()
    let shutter = Shutter()
    screen.link.videoOrientation = .landscapeRight
    screen.link.videoRotationAngle = 270
    live.addInput(input)
    live.addOutput(screen)
    screen.sampleBufferDelegate = shutter
    live.startRunning()
    provider.live = AVCaptureSession()
    provider.onPrompt = { provider.live = live }
    for stopView in [false, true] {
      let started: Void? = try? await start(12, hd: true)
      provider.onPrompt = {}
      checks.that(started != nil, "opened a stale lens after permission")
      let shared = try provider.current()
      try await shared.checkCamera(checks, live: live)
      checks.that(shutter.pictures == (stopView ? 2 : 1), "shutter lost its pictures")
      if stopView {
        live.stopRunning()
        await shared.drain()
        checks.that(sessions.holderCount == 0, "stopped preview held the microphone")
        await refused("mute accepted a closed preview", mute)
      }
      let partial = try await provider.stopVideoRecording(context: movieCall(), args: .init())
      checks.that(
        partial.durationMs > 0 && partial.width == 720 && partial.height == 1280,
        "wrong movie after preview stop")
      try await provider.session.removeFile(partial.path!)
      checks.that(
        live.isRunning == !stopView && live.inputs.count == 1 && live.inputs.first === input
          && live.outputs == [screen] && screen.sampleBufferDelegate === shutter
          && live.sessionPreset == .high && live.automaticallyConfiguresApplicationAudioSession,
        "preview was not restored")
    }
    live.startRunning()
    provider.onPrompt = {
      live.stopRunning()
      provider.live = nil
    }
    try await start(13, limit: 1)
    provider.onPrompt = {}
    let tiny = try provider.current()
    try await tiny.checkCamera(checks)
    try await tiny.shortest(checks)
    let brief = try? await provider.stopVideoRecording(context: movieCall(), args: .init())
    checks.that(brief?.durationMs == 1, "lost a short take to a late microphone")
    try await provider.session.removeFile(brief!.path!)
    try await start(10)
    let last = try provider.current()
    provider.destroy()
    await last.drain()
    checks.that(sessions.holderCount == 0, "destroy held the microphone")
  }
}
