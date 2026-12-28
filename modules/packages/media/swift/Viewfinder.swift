@preconcurrency import AVFoundation
import ExactAppModules
import UIKit

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

private let unavailable = ModuleCallError.custom(
  code: "CameraUnavailable", message: "Wait for a live picture in one Viewfinder.")

final class PhotoProvider: PhotoBase {
  fileprivate weak var active: Finder?
  fileprivate var waiting = [Finder]()
  // A handoff must finish stopping one camera before starting the next.
  fileprivate lazy var frames = FrameQueue()

  override class var views: [String: ExactNativeFactory] {
    [Finder.tag: Finder.factory { owner, events in Finder(owner, events) }]
  }

  func movieSource() async throws -> (DispatchQueue, @Sendable () throws -> AVCaptureSession)? {
    // The view posts its start on the camera queue when its permission reply arrives.
    while let permission = active?.permission {
      await permission.value
      try Task.checkCancellation()
    }
    guard let active else { return nil }
    guard let lens = active.run else { throw unavailable }
    return (
      frames.queue,
      {
        guard lens.session.isRunning, !lens.session.isInterrupted else { throw unavailable }
        return lens.session
      }
    )
  }

  func takePhoto(context call: CallContext, args: ExactMedia_TakePhotoArgs) async throws -> String {
    guard !Task.isCancelled, call.foreground, let active else { throw unavailable }
    return try await active.capture()
  }
}

private final class Picture: UIImageView {
  private var geometry: NSKeyValueObservation?
  var moved: (() -> Void)?
  var preview: AVCaptureVideoPreviewLayer? {
    didSet {
      oldValue?.removeFromSuperlayer()
      if let preview {
        preview.videoGravity = .resizeAspectFill
        layer.addSublayer(preview)
        setNeedsLayout()
      }
    }
  }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    // A half turn changes the interface orientation without laying out the view.
    geometry = window?.windowScene?.observe(\.effectiveGeometry) { [weak self] _, _ in
      MainActor.assumeIsolated { self?.orient() }
    }
    moved?()
  }

  override func layoutSubviews() {
    super.layoutSubviews()
    preview?.frame = bounds
    orient()
  }

  private func orient() {
    guard let connection = preview?.connection else { return }
    switch window?.windowScene?.effectiveGeometry.interfaceOrientation {
    case .landscapeLeft: connection.videoOrientation = .landscapeLeft
    case .landscapeRight: connection.videoOrientation = .landscapeRight
    case .portraitUpsideDown: connection.videoOrientation = .portraitUpsideDown
    default: connection.videoOrientation = .portrait
    }
  }
}

private final class Finder: ExactMedia_Viewfinder {
  private weak var owner: PhotoProvider?
  private let picture = Picture()
  fileprivate var run: Lens?
  fileprivate var permission: Task<Void, Never>?
  private var active = false
  private var front = false
  private var photo: (id: String, image: UIImage)?
  private var denied = false
  private var taking = false
  override var view: ExactNativeView { picture }

  init(_ owner: PhotoProvider, _ events: ExactNativeEvents) {
    self.owner = owner
    super.init(events: events)
    picture.contentMode = .scaleAspectFill
    picture.clipsToBounds = true
    picture.moved = { [weak self] in self?.sync() }
    for name in [UIScene.didEnterBackgroundNotification, UIScene.didActivateNotification] {
      NotificationCenter.default.addObserver(
        self, selector: #selector(sync), name: name, object: nil)
    }
  }

  override func update(_ props: Props) throws {
    active = props.active ?? true
    front = props.facingMode == .user
    if let src = props.src, !src.isEmpty {
      guard let photo, photo.id == src else {
        picture.image = nil
        self.photo = nil
        active = false
        sync()
        return try emitUnavailable("expired")
      }
      picture.image = photo.image
    } else if picture.image != nil {
      picture.image = nil
      photo = nil
    }
    sync()
  }

  override func destroy() {
    NotificationCenter.default.removeObserver(self)
    active = false
    sync()
    photo = nil
    picture.image = nil
  }

  @objc private func sync() {
    let state = picture.window?.windowScene?.activationState
    let visible = state == .foregroundActive || state == .foregroundInactive
    let wanted = active && visible && picture.image == nil
    if wanted, run?.front == front { return }
    stop()
    guard wanted, let owner else { return release() }
    if let current = owner.active, current !== self {
      if !owner.waiting.contains(where: { $0 === self }) {
        owner.waiting.append(self)
        try? emitUnavailable("busy")
      }
      return
    }
    owner.active = self
    let lens = Lens(front: front, frames: owner.frames)
    run = lens
    permission = Task { [weak self, lens] in
      let allowed = await AVCaptureDevice.requestAccess(for: .video)
      guard let self, run === lens else { return }
      permission = nil
      denied = !allowed
      guard allowed else {
        try? emitUnavailable("denied")
        return
      }
      picture.preview = lens.preview
      lens.start { [weak self, weak lens] reason in
        guard let self, let lens, run === lens, picture.preview != nil else { return }
        if let reason {
          stop()
          release()
          try? emitUnavailable(reason)
          return
        }
        picture.setNeedsLayout()
      }
    }
  }

  private func stop() {
    permission = nil
    picture.preview = nil
    run?.stop()
    run = nil
  }

  private func release() {
    guard let owner else { return }
    owner.waiting.removeAll { $0 === self }
    guard owner.active === self else { return }
    owner.active = nil
    // The same turn may still bind the shutter result for review.
    if picture.image == nil, let id = photo?.id {
      DispatchQueue.main.async { [weak self] in
        guard let self, run == nil, picture.image == nil, photo?.id == id else { return }
        photo = nil
      }
    }
    while owner.active == nil, !owner.waiting.isEmpty {
      owner.waiting.removeFirst().sync()
    }
  }

  func capture() async throws -> String {
    if denied { throw ModuleCallError.permissionDenied(detail: "Allow camera access in Settings.") }
    guard !taking, let run, let preview = picture.preview?.connection else { throw unavailable }
    taking = true
    defer { taking = false }
    let orientation = preview.videoOrientation
    let mirrored = preview.isVideoMirrored
    guard let image = await run.still(), self.run === run,
      picture.preview?.connection === preview, preview.videoOrientation == orientation,
      !Task.isCancelled
    else { throw unavailable }
    // Video data output delivers landscape-right pixels. Match the preview, including its mirror.
    let turn: UIImage.Orientation
    switch orientation {
    case .portrait: turn = mirrored ? .leftMirrored : .right
    case .portraitUpsideDown: turn = mirrored ? .rightMirrored : .left
    case .landscapeLeft: turn = mirrored ? .downMirrored : .down
    default: turn = mirrored ? .upMirrored : .up
    }
    let id = UUID().uuidString
    photo = (id, UIImage(cgImage: image, scale: 1, orientation: turn))
    return id
  }
}

/// The camera queue creates the renderer on the first shot and reuses it across retakes.
private final class FrameQueue: @unchecked Sendable {
  let queue = DispatchQueue(label: "exact.viewfinder")
  lazy var context = CIContext()
}

/// Each run owns its output and last frame on the camera queue. A switch retires both together.
private final class Lens: NSObject, AVCaptureVideoDataOutputSampleBufferDelegate,
  @unchecked Sendable
{
  let front: Bool
  let session = AVCaptureSession()
  // Releasing the layer reconfigures the session. Keep it until the camera queue has stopped.
  @MainActor private(set) lazy var preview: AVCaptureVideoPreviewLayer? =
    AVCaptureVideoPreviewLayer(session: session)
  private let frames: FrameQueue
  private var queue: DispatchQueue { frames.queue }
  private var failure: NSObjectProtocol?
  private var latest: CVPixelBuffer?

  init(front: Bool, frames: FrameQueue) {
    self.front = front
    self.frames = frames
  }

  func start(_ report: @escaping @MainActor @Sendable (String?) -> Void) {
    queue.async { [self] in
      guard
        let device = AVCaptureDevice.default(
          .builtInWideAngleCamera, for: .video, position: front ? .front : .back)
      else { return DispatchQueue.main.async { report("missing") } }
      let output = AVCaptureVideoDataOutput()
      guard let input = try? AVCaptureDeviceInput(device: device),
        session.canAddInput(input), session.canAddOutput(output)
      else { return DispatchQueue.main.async { report("failed") } }
      session.addInput(input)
      session.addOutput(output)
      guard let connection = output.connection(with: .video) else {
        return DispatchQueue.main.async { report("failed") }
      }
      connection.videoOrientation = .landscapeRight
      if connection.isVideoMirroringSupported {
        connection.automaticallyAdjustsVideoMirroring = false
        connection.isVideoMirrored = false
      }
      output.alwaysDiscardsLateVideoFrames = true
      output.setSampleBufferDelegate(self, queue: queue)
      failure = NotificationCenter.default.addObserver(
        forName: .AVCaptureSessionRuntimeError, object: session, queue: nil
      ) { _ in
        DispatchQueue.main.async { report("failed") }
      }
      session.startRunning()
      let ready = session.isRunning
      DispatchQueue.main.async { report(ready ? nil : "failed") }
    }
  }

  func captureOutput(
    _ output: AVCaptureOutput, didOutput sample: CMSampleBuffer,
    from connection: AVCaptureConnection
  ) {
    latest = sample.imageBuffer
  }

  func still() async -> CGImage? {
    await withCheckedContinuation { reply in
      queue.async { [self] in
        guard session.isRunning, !session.isInterrupted, let latest else {
          return reply.resume(returning: nil)
        }
        let image = CIImage(cvPixelBuffer: latest)
        reply.resume(returning: frames.context.createCGImage(image, from: image.extent))
      }
    }
  }

  func stop() {
    queue.async { [self] in
      if let failure {
        NotificationCenter.default.removeObserver(failure)
        self.failure = nil
      }
      if session.isRunning || session.isInterrupted { session.stopRunning() }
      latest = nil
      DispatchQueue.main.async { self.preview = nil }
    }
  }
}
