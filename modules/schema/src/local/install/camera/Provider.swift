@preconcurrency import AVFoundation
import ExactAppModules

import struct ExactModules.CallContext

#if os(macOS)
  import AppKit
  private typealias Photo = NSImage
#else
  import UIKit
  private typealias Photo = UIImage
#endif

final class CameraModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Feed.tag: Feed.factory { _, events in Feed(events: events) }]
  }

  func requestCamera(
    context call: CallContext, args: LocalCamera_RequestCameraArgs
  ) async throws -> Bool {
    try await context.request(.camera, for: call)
  }
}

private final class Surface: ExactNativeView {
  let preview = AVCaptureVideoPreviewLayer()
  #if os(macOS)
    let photo = CALayer()
    var image: Photo? {
      didSet { photo.contents = image?.cgImage(forProposedRect: nil, context: nil, hints: nil) }
    }
    let angle: CGFloat = 0

    override func layout() {
      super.layout()
      layoutPreview()
    }
  #else
    let photo = UIImageView()
    var image: Photo? {
      get { photo.image }
      set { photo.image = newValue }
    }
    var angle: CGFloat {
      switch window?.windowScene?.interfaceOrientation {
      case .landscapeLeft: 180
      case .landscapeRight: 0
      case .portraitUpsideDown: 270
      default: 90
      }
    }

    override func layoutSubviews() {
      super.layoutSubviews()
      layoutPreview()
    }
  #endif

  func layoutPreview() {
    CATransaction.begin()
    CATransaction.setDisableActions(true)
    preview.frame = bounds
    preview.connection?.align(angle)
    photo.frame = bounds
    #if os(macOS)
      photo.contentsGravity = .resizeAspectFill
      photo.masksToBounds = true
    #else
      photo.contentMode = .scaleAspectFill
      photo.clipsToBounds = true
    #endif
    CATransaction.commit()
  }
}

private final class Feed: LocalCamera_CameraPreview {
  private let queue = DispatchQueue(label: "camera.preview")
  private let surface = Surface()
  private let preview = CameraPreview<Capture>()
  private var observers: [NSObjectProtocol] = []
  override var view: ExactNativeView { surface }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    #if os(macOS)
      surface.wantsLayer = true
      surface.layer?.addSublayer(surface.preview)
      surface.layer?.addSublayer(surface.photo)
    #else
      surface.layer.addSublayer(surface.preview)
      surface.addSubview(surface.photo)
    #endif
    surface.preview.videoGravity = .resizeAspectFill
    #if os(iOS)
      preview.background = UIApplication.shared.applicationState == .background
      let center = NotificationCenter.default
      center.addObserver(
        self, selector: #selector(background), name: UIApplication.didEnterBackgroundNotification,
        object: nil)
      center.addObserver(
        self, selector: #selector(foreground), name: UIApplication.willEnterForegroundNotification,
        object: nil)
    #endif
  }

  @objc private func background() {
    preview.background = true
    pause()
  }

  @objc private func foreground() {
    preview.background = false
    resume()
  }

  override func update(_ props: Props) {
    guard preview.select(props.front) else { return }
    pause()
    DispatchQueue.main.async { [weak self] in self?.resume() }
  }

  @objc private func pause() {
    for observer in observers { NotificationCenter.default.removeObserver(observer) }
    observers.removeAll()
    surface.isHidden = true
    preview.camera?.stop()
    preview.close()
    surface.preview.session = nil
  }

  private func resume() {
    guard !preview.background else { return }
    surface.isHidden = false
    guard let camera = preview.open({ Capture(front: $0, queue: queue) }) else { return }
    guard AVCaptureDevice.authorizationStatus(for: .video) == .authorized else {
      pause()
      try? emitUnavailable("Camera unavailable")
      return
    }
    try? emitPhase(preview.state.rawValue)
    for name in [
      AVCaptureSession.wasInterruptedNotification, AVCaptureSession.runtimeErrorNotification,
    ] {
      let observer = NotificationCenter.default.addObserver(
        forName: name, object: camera.session, queue: .main
      ) {
        [weak self, weak camera] _ in
        MainActor.assumeIsolated {
          guard let self, let camera, self.preview.camera === camera else { return }
          self.pause()
          try? self.emitUnavailable("Camera unavailable")
        }
      }
      observers.append(observer)
    }
    surface.preview.session = camera.session
    camera.start { [weak self, weak camera] ok in
      guard let self, let camera, preview.camera === camera else { return }
      guard ok else {
        pause()
        try? emitUnavailable("Camera unavailable")
        return
      }
      surface.layoutPreview()
      guard preview.ready(camera) else { return }
      try? emitPhase(preview.state.rawValue)
    }
  }

  override func perform(_ command: Command) throws {
    switch command {
    case .shutter:
      guard let camera = preview.shutter() else { return }
      camera.shoot(angle: surface.angle) { [weak self, weak camera] data in
        guard let self, let camera, preview.camera === camera else { return }
        guard let data, let image = Photo(data: data), preview.hold(camera) else {
          pause()
          try? emitUnavailable("Camera unavailable")
          return
        }
        pause()
        surface.image = image
        surface.isHidden = false
        try? emitPhase(preview.state.rawValue)
      }
    case .retake:
      guard preview.retake() else { return }
      surface.image = nil
      resume()
    }
  }

  override func destroy() {
    NotificationCenter.default.removeObserver(self)
    pause()
    preview.destroy()
    surface.image = nil
  }
}
