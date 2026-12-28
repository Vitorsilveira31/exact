@preconcurrency import AVFoundation
@_spi(Recorder) import ExactAppModules
import ExactModules
import UIKit
import os

private let notRecording = ModuleCallError.custom(
  code: "NotRecording", message: "Start a video recording first.")

@MainActor protocol MoviePreview {
  func movieSource() async throws -> (DispatchQueue, @Sendable () throws -> AVCaptureSession)?
}

class ExactMediaModule: MovieBase, ExactMediaVideoSlice {
  nonisolated let packageId = "@exact/media"
  nonisolated let sliceName = "video"

  func destroy(sessionId: UInt64) async {
    if self.sessionId == sessionId { destroy() }
  }

  private let queue = DispatchQueue(label: "media.movie")
  private var movie: MovieCapture?
  private var finishing = false
  private var opening: Task<Void, Error>?

  override var busy: Bool {
    opening != nil || finishing || movie?.discarded == false || super.busy
  }

  func startVideoRecording(
    context call: CallContext, args: ExactMedia_StartVideoRecordingArgs
  ) async throws {
    guard !busy else {
      throw ModuleCallError.busy(resource: "microphone")
    }
    sessionId = call.sessionId
    let start = Task { [self] in
      guard try await context.request(.camera, for: call) else {
        throw ModuleCallError.permissionDenied(detail: "Allow camera access to record.")
      }
      guard try await context.request(.microphone, for: call) else {
        throw ModuleCallError.permissionDenied(detail: "Allow microphone access to record.")
      }
      try context.register(session, for: call)
      var orientation = UIInterfaceOrientation.unknown
      if #unavailable(iOS 17) {
        orientation = try await context.present(call) { owner, reply in
          reply.send(owner.viewIfLoaded?.window?.windowScene?.interfaceOrientation ?? .portrait)
          return {}
        }
      }
      // The view can switch cameras or disappear while a permission sheet is up.
      let source = try await (self as? MoviePreview)?.movieSource()
      try Task.checkCancellation()
      let take = MovieCapture(queue: source?.0 ?? queue, options: args, preview: source?.1)
      movie = take
      try await withTaskCancellationHandler {
        try await take.start(orientation: orientation)
      } onCancel: {
        take.cancel()
      }
      try Task.checkCancellation()
    }
    opening = start
    defer { opening = nil }
    do {
      try await withTaskCancellationHandler {
        try await start.value
      } onCancel: {
        start.cancel()
      }
      try Task.checkCancellation()
    } catch {
      self.movie?.cancel()
      movie = nil
      throw error
    }
  }

  private func current() throws -> MovieCapture {
    guard let movie, !movie.discarded, opening == nil, !finishing else {
      throw notRecording
    }
    return movie
  }

  func setVideoRecordingMuted(
    context: CallContext, args: ExactMedia_SetVideoRecordingMutedArgs
  ) async throws {
    if args.muted { opening?.cancel() }
    try await current().mute(args.muted)
  }

  func stopVideoRecording(
    context: CallContext, args: ExactMedia_StopVideoRecordingArgs
  ) async throws -> RecordingOutput {
    opening?.cancel()
    let take = try current()
    finishing = true
    defer {
      finishing = false
      movie = nil
    }
    return try await take.finish(session)
  }

  override func destroy() {
    opening?.cancel()
    movie?.cancel()
    movie = nil
    super.destroy()
  }
}

// Separate delegates isolate late samples. The provider queue orders teardown before restart.
private final class MovieCapture: NSObject, @unchecked Sendable,
  AVCaptureAudioDataOutputSampleBufferDelegate, AVCaptureVideoDataOutputSampleBufferDelegate
{
  private let queue: DispatchQueue
  private let url = FileManager.default.temporaryDirectory.appendingPathComponent("\(UUID()).mp4")
  private let cancelled = OSAllocatedUnfairLock(initialState: false)
  var discarded: Bool { cancelled.withLock { $0 } }

  private let options: ExactMedia_StartVideoRecordingArgs
  private let preview: (@Sendable () throws -> AVCaptureSession)?
  private var restore: (() -> Void)?
  private var still: AVCaptureVideoDataOutputSampleBufferDelegate?
  private var firstPicture: CMSampleBuffer?
  private var deadline: CMTime?
  private var limit: Int64 {
    min(
      options.maxDuration ?? ExactMediaSession.maxRecordingDurationMs,
      ExactMediaSession.maxRecordingDurationMs)
  }
  private var capture: AVCaptureSession?
  private var movie: MovieWriter?
  private var observers: [NSObjectProtocol] = []
  private let failed = ModuleCallError.declaredRefusal(
    reason: "Start again with a camera and a microphone in the foreground.")

  private var now: CMTime { capture?.synchronizationClock?.time ?? .invalid }

  init(
    queue: DispatchQueue, options: ExactMedia_StartVideoRecordingArgs = .init(),
    preview: (@Sendable () throws -> AVCaptureSession)? = nil
  ) {
    self.options = options
    self.preview = preview
    self.queue = queue
  }

  private func perform(_ work: @escaping @Sendable () throws -> Void) async throws {
    try await withCheckedThrowingContinuation { done in
      queue.async { [self] in
        do {
          try work()
          done.resume()
        } catch {
          if capture != nil { discard() }
          done.resume(throwing: error)
        }
      }
    }
  }

  func start(orientation: UIInterfaceOrientation) async throws {
    try await perform { [self] in
      guard !discarded else { throw CancellationError() }
      let session = try preview?() ?? AVCaptureSession()
      capture = session
      try ExactMediaAudioSessions.process.acquire(holder: ObjectIdentifier(self))
      for name in [
        AVCaptureSession.wasInterruptedNotification, AVCaptureSession.runtimeErrorNotification,
        AVCaptureSession.didStopRunningNotification,
      ] {
        observers.append(
          NotificationCenter.default.addObserver(forName: name, object: session, queue: nil) {
            [weak self] _ in
            self?.queue.async { [weak self] in self?.end() }
          })
      }
      guard !discarded else { throw CancellationError() }
      try configure(session, orientation: orientation)
      try movie?.sound.setMuted(false, at: now)
      // A camera that never delivers its first picture must still release the microphone.
      queue.asyncAfter(deadline: .now() + .milliseconds(max(1000, Int(limit)))) { [weak self] in
        if self?.deadline == nil { self?.end() }
      }
    }
  }

  private func configure(_ session: AVCaptureSession, orientation: UIInterfaceOrientation) throws {
    session.beginConfiguration()
    let prior = session.sessionPreset
    let automatic = session.automaticallyConfiguresApplicationAudioSession
    let live = session.inputs.first as? AVCaptureDeviceInput
    let screen = session.outputs.first as? AVCaptureVideoDataOutput
    let delegate = screen?.sampleBufferDelegate
    let audio = AVCaptureAudioDataOutput()
    var microphone: AVCaptureDeviceInput?
    if preview != nil {
      still = delegate
      restore = { [queue] in
        session.beginConfiguration()
        if let microphone { session.removeInput(microphone) }
        if session.outputs.contains(audio) { session.removeOutput(audio) }
        screen?.setSampleBufferDelegate(delegate, queue: queue)
        session.automaticallyConfiguresApplicationAudioSession = automatic
        if session.canSetSessionPreset(prior) { session.sessionPreset = prior }
        session.commitConfiguration()
      }
    }
    do {
      session.automaticallyConfiguresApplicationAudioSession = false
      let position: AVCaptureDevice.Position = options.facingMode == .environment ? .back : .front
      guard
        let camera = live?.device ?? AVCaptureDevice.default(
          .builtInWideAngleCamera, for: .video, position: position)
          ?? AVCaptureDevice.default(for: .video),
        let mic = AVCaptureDevice.default(for: .audio)
      else { throw failed }
      for device in live == nil ? [camera, mic] : [mic] {
        let input = try AVCaptureDeviceInput(device: device)
        guard session.canAddInput(input) else { throw failed }
        session.addInput(input)
        if device === mic { microphone = input }
      }
      let video = screen ?? AVCaptureVideoDataOutput()
      for output in screen == nil ? [video, audio] as [AVCaptureOutput] : [audio] {
        guard session.canAddOutput(output) else { throw failed }
        session.addOutput(output)
      }
      session.sessionPreset = .inputPriority
      let mode = try select(camera)
      video.setSampleBufferDelegate(self, queue: queue)
      audio.setSampleBufferDelegate(self, queue: queue)
      let writer = try MovieWriter(url: url, width: mode.width, height: mode.height)
      guard let connection = video.connection(with: .video) else { throw failed }
      let degrees: CGFloat
      if #available(iOS 17, *) {
        let rotation = AVCaptureDevice.RotationCoordinator(device: camera, previewLayer: nil)
        // The viewfinder may already turn the sensor buffers to landscape.
        degrees = rotation.videoRotationAngleForHorizonLevelCapture - connection.videoRotationAngle
      } else {
        connection.videoOrientation = .landscapeRight
        switch orientation {
        case .landscapeLeft: degrees = 180
        case .landscapeRight: degrees = 0
        case .portraitUpsideDown: degrees = 270
        default: degrees = 90
        }
      }
      writer.video.transform = CGAffineTransform(rotationAngle: degrees * .pi / 180)
      movie = writer
      session.commitConfiguration()
    } catch {
      session.commitConfiguration()
      throw error
    }
    guard !discarded else { throw CancellationError() }
    if preview == nil { session.startRunning() }
    guard session.isRunning, !discarded else { throw failed }
  }

  private func select(_ camera: AVCaptureDevice) throws -> MovieMode {
    var best: (MovieMode, AVCaptureDevice.Format, CMTime)?
    for format in camera.formats {
      let size = format.formatDescription.dimensions
      guard size.width <= 4096, size.height <= 2160,
        !format.unsupportedCaptureOutputClasses.contains(where: {
          $0 == AVCaptureVideoDataOutput.self
        })
      else { continue }
      for range in format.videoSupportedFrameRateRanges {
        let mode = MovieMode(
          options, width: size.width, height: size.height,
          minimum: range.minFrameRate, maximum: range.maxFrameRate)
        if let best, best.0.distance <= mode.distance { continue }
        let duration = CMTime(seconds: 1 / mode.rate, preferredTimescale: 1_000_000_000)
        best = (mode, format, max(range.minFrameDuration, min(range.maxFrameDuration, duration)))
      }
    }
    guard let (mode, format, duration) = best else { throw failed }
    try camera.lockForConfiguration()
    defer { camera.unlockForConfiguration() }
    camera.activeFormat = format
    camera.activeVideoMinFrameDuration = duration
    camera.activeVideoMaxFrameDuration = duration
    return mode
  }

  func captureOutput(
    _ output: AVCaptureOutput, didOutput sample: CMSampleBuffer,
    from connection: AVCaptureConnection
  ) {
    do {
      let video = output is AVCaptureVideoDataOutput
      if video { still?.captureOutput?(output, didOutput: sample, from: connection) }
      try accept(sample, video: video)
    } catch {
      discard()
    }
  }

  private func accept(_ sample: CMSampleBuffer, video: Bool) throws {
    guard capture != nil, let movie else { return }
    // Hold one picture until sound reaches it. A short limit can expire between
    // the first picture and the first microphone packet.
    let time = sample.presentationTimeStamp
    if movie.firstFrame == nil {
      if video {
        firstPicture = sample
        return
      }
      guard let picture = firstPicture, time >= picture.presentationTimeStamp else { return }
      firstPicture = nil
      try movie.append(picture, video: true, at: now, start: time)
    }
    if let end = deadline, time >= end {
      return self.end(at: end)
    }
    try movie.append(sample, video: video, at: now)
    if deadline == nil, let start = movie.firstFrame {
      let end = start + CMTime(value: limit, timescale: 1000)
      deadline = end
      queue.asyncAfter(deadline: .now() + .milliseconds(Int(limit))) { [weak self] in
        self?.end(at: end)
      }
    }
  }

  private func end(at time: CMTime? = nil) {
    guard capture != nil else { return }
    guard let movie, movie.firstFrame != nil else { return discard() }
    close()
    movie.seal(at: time)
  }

  func mute(_ muted: Bool) async throws {
    try await perform { [self] in
      guard capture != nil, let movie, !discarded else { throw notRecording }
      try movie.sound.setMuted(muted, at: now)
    }
  }

  private func close() {
    for observer in observers { NotificationCenter.default.removeObserver(observer) }
    observers.removeAll()
    guard let capture else { return }
    if preview == nil { capture.stopRunning() }
    restore?()
    restore = nil
    still = nil
    firstPicture = nil
    self.capture = nil
    ExactMediaAudioSessions.process.release(holder: ObjectIdentifier(self))
  }

  func cancel() {
    cancelled.withLock { cancelled in
      guard !cancelled else { return }
      queue.async { [self] in discard() }
      cancelled = true
    }
  }

  private func discard() {
    cancelled.withLock { $0 = true }
    guard capture != nil || movie != nil else { return }
    close()
    if movie?.writer.status == .writing { movie?.writer.cancelWriting() }
    movie = nil
    try? FileManager.default.removeItem(at: url)
  }

  func finish(_ session: ExactMediaSession) async throws -> RecordingOutput {
    let encoder: MovieWriter = try await withCheckedThrowingContinuation { done in
      queue.async { [self] in
        guard let movie, !discarded else { return done.resume(throwing: notRecording) }
        close()
        self.movie = nil
        done.resume(returning: movie)
      }
    }
    return try await encoder.finish(in: session)
  }
}
