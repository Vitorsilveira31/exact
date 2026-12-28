import AVFoundation
import ExactAppModules
import ExactModules
import UIKit
import os

@MainActor final class TestScene: NSObject {
  var activationState = UIScene.ActivationState.foregroundActive
  @objc dynamic var effectiveGeometry = Geometry(.portrait)
  final class Geometry: NSObject {
    let interfaceOrientation: UIInterfaceOrientation
    init(_ orientation: UIInterfaceOrientation) { interfaceOrientation = orientation }
  }
}

final class TestWindow: UIWindow {
  let scene = TestScene()
}

extension UIWindow {
  var testScene: TestScene? { (self as? TestWindow)?.scene }
}

// Camera boundaries for a simulator without a lens. Deliver one landscape frame on the camera queue.
struct AVCaptureDevice {
  let position: AVFoundation.AVCaptureDevice.Position
  static let allowed = TaskLocal(wrappedValue: true)
  static func requestAccess(for type: AVMediaType) async -> Bool { allowed.get() }
  static func `default`(
    _ type: AVFoundation.AVCaptureDevice.DeviceType, for media: AVMediaType,
    position: AVFoundation.AVCaptureDevice.Position
  ) -> Self? { Self(position: position) }
}

struct AVCaptureDeviceInput {
  let device: AVCaptureDevice
  init(device: AVCaptureDevice) throws { self.device = device }
}

final class AVCaptureConnection {
  var isVideoMirroringSupported = true
  var automaticallyAdjustsVideoMirroring = true
  var isVideoMirrored = false
  var videoOrientation = AVCaptureVideoOrientation.portrait
}

struct CMSampleBuffer {
  let imageBuffer: CVPixelBuffer?
}

protocol AVCaptureVideoDataOutputSampleBufferDelegate: AnyObject {
  func captureOutput(
    _ output: AVCaptureOutput, didOutput sample: CMSampleBuffer,
    from connection: AVCaptureConnection)
}

class AVCaptureOutput {}

final class AVCaptureVideoDataOutput: AVCaptureOutput {
  var alwaysDiscardsLateVideoFrames = false
  private let video = AVCaptureConnection()
  func connection(with type: AVMediaType) -> AVCaptureConnection? { video }
  func setSampleBufferDelegate(
    _ delegate: AVCaptureVideoDataOutputSampleBufferDelegate, queue: DispatchQueue
  ) {
    dispatchPrecondition(condition: .onQueue(queue))
    precondition(video.videoOrientation == .landscapeRight && !video.isVideoMirrored)
    precondition(!video.automaticallyAdjustsVideoMirroring)
    var frame: CVPixelBuffer?
    CVPixelBufferCreate(nil, 640, 480, kCVPixelFormatType_32BGRA, nil, &frame)
    delegate.captureOutput(
      self, didOutput: CMSampleBuffer(imageBuffer: frame), from: video)
  }
}

final class AVCaptureSession: NSObject, @unchecked Sendable {
  private let running = OSAllocatedUnfairLock(initialState: false)
  var isRunning: Bool { running.withLock { $0 } }
  let isInterrupted = false
  let preview = AVCaptureConnection()
  func canAddInput(_ input: AVCaptureDeviceInput) -> Bool { true }
  func canAddOutput(_ output: AVCaptureOutput) -> Bool { true }
  func addInput(_ input: AVCaptureDeviceInput) {
    preview.isVideoMirrored = input.device.position == .front
  }
  func addOutput(_ output: AVCaptureOutput) {}
  func startRunning() { running.withLock { $0 = true } }
  func stopRunning() { running.withLock { $0 = false } }
}

final class AVCaptureVideoPreviewLayer: CALayer {
  let session: AVCaptureSession
  var connection: AVCaptureConnection? { session.preview }
  var videoGravity = AVLayerVideoGravity.resize
  init(session: AVCaptureSession) {
    self.session = session
    super.init()
  }
  required init?(coder: NSCoder) { fatalError() }
}

final class CIContext: Sendable {
  static let created = Notification.Name("RendererCreated")
  private let context = CoreImage.CIContext()
  init() { NotificationCenter.default.post(name: Self.created, object: nil) }
  func createCGImage(_ image: CIImage, from frame: CGRect) -> CGImage? {
    context.createCGImage(image, from: frame)
  }
}

@main @MainActor struct Frames {
  static func main() async throws {
    let renderers = OSAllocatedUnfairLock(initialState: 0)
    let observer = NotificationCenter.default.addObserver(
      forName: CIContext.created, object: nil, queue: nil
    ) { _ in renderers.withLock { $0 += 1 } }
    defer { NotificationCenter.default.removeObserver(observer) }
    var events = [String]()
    let sink = ExactNativeEvents(
      emit: { _, text in
        let event = try! JSONSerialization.jsonObject(with: Data(text.utf8)) as! [String: Any]
        precondition(event["exact:event"] as? String == "unavailable")
        events.append((event["args"] as! [String])[0])
      }, onIntrinsicSize: { _ in })
    let module = PhotoProvider(context: ExactModuleContext())
    let finder = try PhotoProvider.views.values.first!.create(
      module: module, props: [:], events: sink)
    let picture = finder.view as! UIImageView
    let window = TestWindow(frame: CGRect(x: 0, y: 0, width: 300, height: 400))
    let scene = window.scene
    picture.frame = window.bounds
    AVCaptureDevice.allowed.withValue(false) { window.addSubview(picture) }
    defer { finder.destroy() }
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app,
      userActivation: true, foreground: true)
    func preview(_ view: UIView = picture) -> AVCaptureVideoPreviewLayer? {
      view.layer.sublayers?.compactMap { $0 as? AVCaptureVideoPreviewLayer }.first
    }
    func until(_ condition: () -> Bool) async throws {
      let deadline = ContinuousClock.now + .seconds(10)
      while !condition() && ContinuousClock.now < deadline {
        try await Task.sleep(for: .milliseconds(50))
      }
    }
    var failures = [String]()
    func check(_ condition: Bool, _ message: String) {
      if !condition { failures.append(message) }
    }
    func shutterError() async throws -> String {
      do {
        _ = try await module.takePhoto(context: call, args: ExactMedia_TakePhotoArgs())
        return "captured"
      } catch ModuleCallError.permissionDenied {
        return "PermissionDenied"
      } catch ModuleCallError.custom("CameraUnavailable", _) {
        return "CameraUnavailable"
      }
    }
    func nextTurn() async {
      await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
    }
    try await until { !events.isEmpty }
    check(events == ["denied"], "permission event")
    check(try await shutterError() == "PermissionDenied", "permission error")
    events.removeAll()
    try finder.setProps(["active": "false"])
    check(try await shutterError() == "CameraUnavailable", "inactive camera")

    let cases: [(String, UIInterfaceOrientation, UIImage.Orientation)] = [
      ("environment", .landscapeRight, .up), ("user", .landscapeRight, .upMirrored),
      ("environment", .portrait, .right), ("user", .portrait, .leftMirrored),
    ]
    for (facing, orientation, expected) in cases {
      try finder.setProps(["facingMode": facing])
      let source = try await module.movieSource()
      if let (queue, session) = source {
        let ready = await withCheckedContinuation { reply in
          queue.async { reply.resume(returning: (try? session()) != nil) }
        }
        check(ready, "recorder arrived before preview permission")
      }
      try await until { preview()?.session.isRunning == true }
      guard let live = preview() else { fatalError("no preview") }
      check(try source?.1() === live.session, "recording must use the preview camera")
      picture.layoutIfNeeded()
      check(live.frame == picture.bounds && live.videoGravity == .resizeAspectFill, "preview crop")
      scene.effectiveGeometry = .init(.landscapeLeft)
      picture.setNeedsLayout()
      picture.layoutIfNeeded()
      check(live.connection?.videoOrientation == .landscapeLeft, "first orientation")
      scene.effectiveGeometry = .init(.landscapeRight)
      check(live.connection?.videoOrientation == .landscapeRight, "half turn")
      check(live.connection?.isVideoMirrored == (facing == "user"), "preview mirror")
      scene.effectiveGeometry = .init(orientation)
      if orientation == .landscapeRight && facing == "environment" {
        let cancelled = Task {
          try await module.takePhoto(context: call, args: ExactMedia_TakePhotoArgs())
        }
        cancelled.cancel()
        let result = try? await cancelled.value
        check(result == nil && renderers.withLock { $0 } == 0, "cancelled shutter rendered")
      }
      let id = try await module.takePhoto(context: call, args: ExactMedia_TakePhotoArgs())
      if facing == "user" {
        try finder.setProps(["active": "false"])
        try finder.setProps(["active": "false", "src": id])
      } else {
        try finder.setProps(["src": id])
        try finder.setProps(["src": id, "active": "false"])
      }
      await nextTurn()
      try await until { !live.session.isRunning }
      check(preview() == nil && !live.session.isRunning, "review kept camera")
      check((try? source?.1()) == nil, "a stale recording start can still use the camera")
      check(picture.contentMode == .scaleAspectFill && picture.clipsToBounds, "still crop")
      check(picture.image?.imageOrientation == expected, "orientation or mirror")
      check(picture.image?.cgImage?.width == 640 && picture.image?.cgImage?.height == 480, "frame")
      if facing == "user" {
        try finder.setProps(["src": "expired"])
        check(events == ["expired"] && picture.image == nil, "stale picture")
        events.removeAll()
      }
      try finder.setProps(["active": "false"])
      check(picture.image == nil && preview() == nil, "discard")
      try finder.setProps(["src": id])
      check(events == ["expired"], "reused token")
      events.removeAll()
    }
    check(renderers.withLock { $0 } == 1, "retakes must reuse the renderer")
    try finder.setProps([:])
    try await until { preview()?.session.isRunning == true }
    let unused = try await module.takePhoto(context: call, args: ExactMedia_TakePhotoArgs())
    try finder.setProps(["active": "false", "src": ""])
    await nextTurn()
    try finder.setProps(["src": unused])
    check(events == ["expired"] && picture.image == nil, "unreviewed picture survived stop")
    events.removeAll()
    try finder.setProps([:])
    try await until { preview()?.session.isRunning == true }
    let first = preview()!.session
    scene.activationState = .background
    NotificationCenter.default.post(name: UIScene.didEnterBackgroundNotification, object: nil)
    try await until { !first.isRunning }
    check(preview() == nil && !first.isRunning, "camera in background")
    scene.activationState = .foregroundActive
    NotificationCenter.default.post(name: UIScene.didActivateNotification, object: nil)
    try await until { preview()?.session.isRunning == true }
    let second = preview()!.session
    NotificationCenter.default.post(name: .AVCaptureSessionRuntimeError, object: first)
    await Task {}.value
    check(events.isEmpty && second.isRunning, "late error")
    NotificationCenter.default.post(name: .AVCaptureSessionRuntimeError, object: second)
    try await until { !second.isRunning }
    check(events == ["failed"] && preview() == nil && !second.isRunning, "runtime error")
    check(try await shutterError() == "CameraUnavailable", "failed camera")
    events.removeAll()
    try finder.setProps([:])
    try await until { preview()?.session.isRunning == true }
    check(preview()?.session.isRunning == true, "same lens retry")

    let other = try PhotoProvider.views.values.first!.create(
      module: module, props: [:], events: sink)
    defer { other.destroy() }
    window.addSubview(other.view)
    check(events == ["busy"] && preview(other.view) == nil, "second preview")
    events.removeAll()
    try finder.setProps(["active": "false"])
    try await until { preview(other.view)?.session.isRunning == true }
    check(preview(other.view)?.session.isRunning == true && events.isEmpty, "busy recovery")
    if let live = preview(other.view)?.session {
      try finder.setProps([:])
      check(events == ["busy"], "retry while occupied")
      events.removeAll()
      NotificationCenter.default.post(name: .AVCaptureSessionRuntimeError, object: live)
      try await until { preview()?.session.isRunning == true }
      check(
        events == ["failed"] && !live.isRunning && preview()?.session.isRunning == true,
        "handoff on failure")
    }
    print(failures.isEmpty ? "passed" : failures.joined(separator: ", "))
  }
}
