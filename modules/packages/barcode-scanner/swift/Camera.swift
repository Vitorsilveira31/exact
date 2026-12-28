@preconcurrency import AVFoundation
import ExactAppModules

#if os(iOS)
  import AVKit
  import UIKit
#endif

#if os(macOS)
  struct MacCameras {
    let devices: [(id: String, position: AVCaptureDevice.Position)]

    func id(_ facing: FacingMode) -> String? {
      let wanted: AVCaptureDevice.Position = facing == .user ? .front : .back
      if let match = devices.first(where: { $0.position == wanted }) { return match.id }
      // A webcam without a reported direction usually faces the viewer.
      guard facing == .user else { return nil }
      return devices.first { $0.position == .unspecified }?.id
    }
  }
#endif

/// The cameras of the device, by their unique IDs. Only `queue` starts, stops or configures the
/// session.
final class ScannerCamera: NSObject, AVCaptureMetadataOutputObjectsDelegate, @unchecked Sendable {
  @MainActor var report: ((String, CameraEvent) -> Void)?
  private let preview: AVCaptureVideoPreviewLayer
  private let queue = DispatchQueue(label: "exact.barcode-scanner")
  private let session = AVCaptureSession()
  private let output = AVCaptureMetadataOutput()
  private var device: AVCaptureDevice?
  private var formats: Set<BarcodeFormat> = []
  private var torch = false
  private var wanted = false
  @MainActor private var rotation: NSObject?
  @MainActor private var level: NSKeyValueObservation?

  @MainActor init(preview: AVCaptureVideoPreviewLayer) {
    self.preview = preview
    super.init()
    preview.session = session
    preview.videoGravity = .resizeAspectFill
    NotificationCenter.default.addObserver(
      self, selector: #selector(stopped), name: .AVCaptureSessionRuntimeError, object: session)
  }

  #if os(macOS)
    static func discover() -> MacCameras {
      var types: [AVCaptureDevice.DeviceType] = [.builtInWideAngleCamera]
      if #available(macOS 14, *) {
        types += [.external, .continuityCamera]
      } else {
        types.append(.externalUnknown)
      }
      let cameras = AVCaptureDevice.DiscoverySession(
        deviceTypes: types, mediaType: .video, position: .unspecified)
      return MacCameras(devices: cameras.devices.map { ($0.uniqueID, $0.position) })
    }
  #else
    static func id(_ facing: FacingMode) -> String? {
      let position: AVCaptureDevice.Position = facing == .user ? .front : .back
      return AVCaptureDevice.default(.builtInWideAngleCamera, for: .video, position: position)?
        .uniqueID
    }
  #endif

  /// Asks the first time, then answers at once.
  static func allowed() async -> Bool { await AVCaptureDevice.requestAccess(for: .video) }

  func set(formats: Set<BarcodeFormat>, torch: Bool) {
    queue.async { [self] in
      let changed = formats != self.formats
      self.formats = formats
      self.torch = torch
      guard session.isRunning else { return }
      if changed { search() }
      light()
    }
  }

  @MainActor func observeDirections(
    in view: ExactNativeView, change: @escaping @MainActor ([String], [String]) -> Void
  ) -> NSObject? {
    // The iOS 27.0 and 27.1 SDKs share a compiler. AVKit 1360.76 adds direction maps.
    #if os(iOS) && canImport(AVKit, _version: 1360.76)
      if #available(iOS 27.1, *) {
        // The direction map excludes the virtual front camera.
        return AVCaptureDeviceDirectionCoordinator(
          view: view,
          deviceTypes: [
            .builtInWideAngleCamera, .builtInInnerUltraWideCamera, .builtInOuterUltraWideCamera,
          ]
        ) { map in
          change(
            map.backwardFacingDeviceDescriptors.map(\.uniqueID),
            map.forwardFacingDeviceDescriptors.map(\.uniqueID))
        }
      }
    #endif
    return nil
  }

  @MainActor func mirror(_ enabled: Bool) {
    guard let connection = preview.connection, connection.isVideoMirroringSupported else { return }
    connection.automaticallyAdjustsVideoMirroring = false
    connection.isVideoMirrored = enabled
  }

  /// Takes the place of the camera that runs.
  func start(_ id: String, formats: Set<BarcodeFormat>, torch: Bool) {
    queue.async { [self] in
      (self.formats, self.torch, wanted) = (formats, torch, true)
      do {
        try configure(id)
        run()
        DispatchQueue.main.async { self.report?(id, .started) }
      } catch { fail(id, error.localizedDescription) }
    }
  }

  func stop() {
    queue.async { [self] in
      wanted = false
      if session.isRunning { session.stopRunning() }
    }
  }

  private func configure(_ id: String) throws {
    guard device?.uniqueID != id else { return }
    guard let camera = AVCaptureDevice(uniqueID: id) else { throw AVError(.deviceNotConnected) }
    let input = try AVCaptureDeviceInput(device: camera)
    session.beginConfiguration()
    defer { session.commitConfiguration() }
    session.inputs.forEach(session.removeInput)
    device = nil
    guard session.canAddInput(input) else { throw AVError(.sessionNotRunning) }
    session.addInput(input)
    if session.outputs.isEmpty {
      guard session.canAddOutput(output) else { throw AVError(.sessionNotRunning) }
      session.addOutput(output)
      output.setMetadataObjectsDelegate(self, queue: .main)
    }
    device = camera
  }

  private func run() {
    session.startRunning()
    search()
    light()
  }

  /// Each camera has kinds of its own, so a change of camera sets them again.
  private func search() {
    let types = ScannerFormats.types(of: formats, among: output.availableMetadataObjectTypes)
    output.metadataObjectTypes = types
    guard types.isEmpty, !formats.isEmpty, let device else { return }
    fail(device.uniqueID, "This camera cannot read this kind of code.")
  }

  /// The torch goes out when the session stops, so each start sets it again.
  private func light() {
    guard let device, device.hasTorch, device.isTorchAvailable, device.isTorchActive != torch,
      (try? device.lockForConfiguration()) != nil
    else { return }
    device.torchMode = torch ? .on : .off
    device.unlockForConfiguration()
  }

  private func fail(_ id: String, _ message: String) {
    DispatchQueue.main.async { self.report?(id, .failed(message)) }
  }

  @objc private func stopped(_ note: Notification) {
    let error = note.userInfo?[AVCaptureSessionErrorKey] as? AVError ?? AVError(.unknown)
    queue.async { [self] in
      guard wanted, let device else { return }
      #if os(iOS)
        // After the media services restart, the session keeps its configuration.
        if error.code == .mediaServicesWereReset { return run() }
      #endif
      fail(device.uniqueID, error.localizedDescription)
    }
  }

  /// Keeps the picture upright, also when the device turns by 180 degrees without a layout.
  /// The view does it on iOS 16.
  @MainActor func follow(_ id: String) {
    guard #available(iOS 17, macOS 14, *) else { return preview.setNeedsLayout() }
    guard let camera = AVCaptureDevice(uniqueID: id) else { return }
    let coordinator = AVCaptureDevice.RotationCoordinator(device: camera, previewLayer: preview)
    level = coordinator.observe(
      \.videoRotationAngleForHorizonLevelPreview, options: .initial
    ) { [weak self] coordinator, _ in
      let angle = coordinator.videoRotationAngleForHorizonLevelPreview
      guard let connection = self?.preview.connection,
        connection.isVideoRotationAngleSupported(angle)
      else { return }
      connection.videoRotationAngle = angle
    }
    rotation = coordinator
  }

  func metadataOutput(
    _ output: AVCaptureMetadataOutput, didOutput objects: [AVMetadataObject],
    from connection: AVCaptureConnection
  ) {
    let input = connection.inputPorts.first?.input as? AVCaptureDeviceInput
    guard let id = input?.device.uniqueID else { return }
    let codes = objects.compactMap { object -> Sighting? in
      guard let format = ScannerFormats.names[object.type],
        let code = preview.transformedMetadataObject(for: object)
          as? AVMetadataMachineReadableCodeObject,
        let value = code.stringValue
      else { return nil }
      return Sighting(format: format, value: value, box: code.bounds, corners: code.corners)
    }
    // The delegate queue is the main queue.
    MainActor.assumeIsolated { report?(id, .found(codes)) }
  }
}
