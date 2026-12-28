import AVFoundation

// Substitute the camera hardware. The provider configures the session and uses a real MP4 writer.
final class AVCaptureDevice {
  typealias Position = AVFoundation.AVCaptureDevice.Position
  struct RotationCoordinator {
    let device: AVCaptureDevice
    let previewLayer: CALayer?
    var videoRotationAngleForHorizonLevelCapture: CGFloat { device.position == .front ? 0 : 90 }
  }
  struct Rate {
    let minFrameRate = 15.0
    let maxFrameRate: Double
    var minFrameDuration: CMTime { CMTime(value: 1, timescale: Int32(maxFrameRate)) }
    var maxFrameDuration: CMTime { CMTime(value: 1, timescale: 15) }
  }
  final class Format {
    let dimensions: CMVideoDimensions
    let videoSupportedFrameRateRanges: [Rate]
    init(dimensions: CMVideoDimensions, videoSupportedFrameRateRanges: [Rate]) {
      self.dimensions = dimensions
      self.videoSupportedFrameRateRanges = videoSupportedFrameRateRanges
    }
    var formatDescription: Format { self }
    var unsupportedCaptureOutputClasses: [AnyClass] { [] }
  }
  let formats = [
    Format(
      dimensions: .init(width: 640, height: 480),
      videoSupportedFrameRateRanges: [Rate(maxFrameRate: 30)]),
    Format(
      dimensions: .init(width: 1280, height: 720),
      videoSupportedFrameRateRanges: [Rate(maxFrameRate: 60)]),
  ]
  let position: Position
  weak var session: AVCaptureSession?
  var activeFormat: Format? {
    didSet {
      if activeFormat !== oldValue { session?.sessionPreset = .inputPriority }
    }
  }
  var activeVideoMinFrameDuration = CMTime.invalid
  var activeVideoMaxFrameDuration = CMTime.invalid
  init(_ position: Position) { self.position = position }
  func lockForConfiguration() throws {}
  func unlockForConfiguration() {}
  static func `default`(
    _ type: AVFoundation.AVCaptureDevice.DeviceType, for media: AVMediaType, position: Position
  ) -> AVCaptureDevice? { AVCaptureDevice(position) }
  static func `default`(for media: AVMediaType) -> AVCaptureDevice? {
    media == .audio ? AVCaptureDevice(.unspecified) : nil
  }
}

final class AVCaptureDeviceInput {
  let device: AVCaptureDevice
  init(device: AVCaptureDevice) throws { self.device = device }
}

final class AVCaptureConnection: NSObject {
  var videoRotationAngle: CGFloat = 0
  var videoOrientation = AVCaptureVideoOrientation.portrait
}

@objc protocol AVCaptureVideoDataOutputSampleBufferDelegate: AnyObject {
  @objc optional func captureOutput(
    _ output: AVCaptureOutput, didOutput sample: CMSampleBuffer,
    from connection: AVCaptureConnection)
}
protocol AVCaptureAudioDataOutputSampleBufferDelegate {}

class AVCaptureOutput: NSObject {
  weak var sampleBufferDelegate: AVCaptureVideoDataOutputSampleBufferDelegate?
  func setSampleBufferDelegate(
    _ delegate: AVCaptureVideoDataOutputSampleBufferDelegate?, queue: DispatchQueue
  ) {
    dispatchPrecondition(condition: .onQueue(queue))
    sampleBufferDelegate = delegate
  }
}
final class AVCaptureVideoDataOutput: AVCaptureOutput {
  let link = AVCaptureConnection()
  func connection(with type: AVMediaType) -> AVCaptureConnection? { link }
}
final class AVCaptureAudioDataOutput: AVCaptureOutput {}

final class AVCaptureSession: NSObject, @unchecked Sendable {
  static let wasInterruptedNotification = AVFoundation.AVCaptureSession.wasInterruptedNotification
  static let runtimeErrorNotification = AVFoundation.AVCaptureSession.runtimeErrorNotification
  static let didStopRunningNotification = AVFoundation.AVCaptureSession.didStopRunningNotification

  var inputs: [AnyObject] = []
  var outputs: [AVCaptureOutput] = []
  var sessionPreset = AVFoundation.AVCaptureSession.Preset.high
  var automaticallyConfiguresApplicationAudioSession = true
  var isRunning = false
  func beginConfiguration() {}
  func commitConfiguration() {
    guard sessionPreset == .high, let input = inputs.first as? AVCaptureDeviceInput else { return }
    input.device.activeVideoMinFrameDuration = CMTime(value: 1, timescale: 30)
    input.device.activeVideoMaxFrameDuration = input.device.activeVideoMinFrameDuration
  }
  func canSetSessionPreset(_ preset: AVFoundation.AVCaptureSession.Preset) -> Bool { true }
  func canAddInput(_ input: AVCaptureDeviceInput) -> Bool { true }
  func canAddOutput(_ output: AVCaptureOutput) -> Bool { true }
  func addInput(_ input: AVCaptureDeviceInput) {
    inputs.append(input)
    input.device.session = self
  }
  func removeInput(_ input: AVCaptureDeviceInput) { inputs.removeAll { $0 === input } }
  func addOutput(_ output: AVCaptureOutput) { outputs.append(output) }
  func removeOutput(_ output: AVCaptureOutput) { outputs.removeAll { $0 === output } }
  func startRunning() { isRunning = true }
  func stopRunning() {
    isRunning = false
    NotificationCenter.default.post(name: Self.didStopRunningNotification, object: self)
  }
}
