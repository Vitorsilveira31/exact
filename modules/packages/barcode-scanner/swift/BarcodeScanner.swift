import AVFoundation
import ExactAppModules
import UIKit

final class ExactBarcodeScannerModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Scanner.tag: Scanner.factory { _, events in Scanner(events: events) }]
  }
}

/// What a camera reports, on the main actor.
enum CameraEvent {
  case started
  case found([Sighting])
  case failed(String)
}

private final class Scanner: ExactBarcodeScanner_BarcodeScanner {
  private let picture = Picture()
  private lazy var camera = ScannerCamera(preview: picture.preview)
  private var sightings = Sightings()
  private var active = false
  private var facing = FacingMode.environment
  private var torch = false
  /// The direction that was asked for, or nil.
  private var running: FacingMode?
  /// The camera that was started for it. Reports of any other camera are late.
  private var current: String?
  private var coordinator: NSObject?
  private var mirrored: Bool?
  private var failed = false
  /// Tells the answer of this start from the answer of an earlier one.
  private var start = 0

  override var view: ExactNativeView { picture }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    picture.moved = { [weak self] in self?.sync() }
    camera.report = { [weak self] camera, event in self?.receive(event, from: camera) }
  }

  override func update(_ props: Props) throws {
    active = props.active ?? true
    facing = props.facing ?? .environment
    torch = props.torch ?? false
    let formats = Set(props.formats ?? BarcodeFormat.allCases)
    // The camera may have failed because it can read none of the earlier formats.
    if failed, formats != sightings.formats { running = nil }
    sightings.formats = formats
    sync()
  }

  override func destroy() {
    active = false
    sync()
  }

  private func sync() {
    let wanted = active && picture.window != nil ? facing : nil
    guard wanted != running else {
      if current != nil { camera.set(formats: sightings.formats, torch: torch) }
      return
    }
    coordinator = nil
    mirrored = nil
    running = wanted
    current = nil
    failed = false
    start += 1
    guard let wanted else { return camera.stop() }
    Task { [weak self, start] in
      let allowed = await ScannerCamera.allowed()
      guard let self, start == self.start else { return }
      guard allowed else {
        return refuse(.denied, "Allow the camera for this app in Settings to scan a code.")
      }
      coordinator = camera.observeDirections(in: picture) { [weak self] backward, forward in
        guard let self, start == self.start else { return }
        let preferred = wanted == .environment ? backward : forward
        let available = preferred.isEmpty ? backward + forward : preferred
        guard let id = available.first else {
          return refuse(.missing, "This device has no camera.")
        }
        if let current, available.contains(current) {
          let mirror = forward.contains(current)
          if mirror != mirrored {
            mirrored = mirror
            camera.mirror(mirror)
          }
          return
        }
        mirrored = forward.contains(id)
        select(id)
      }
      guard coordinator == nil else { return }
      // A device that lacks this camera uses the other one.
      let cameras = ([wanted] + FacingMode.allCases).lazy.compactMap(ScannerCamera.id)
      guard let id = cameras.first else {
        return refuse(.missing, "This device has no camera.")
      }
      select(id)
    }
  }

  private func select(_ id: String) {
    current = id
    sightings.forget()
    camera.start(id, formats: sightings.formats, torch: torch)
  }

  private func receive(_ event: CameraEvent, from id: String) {
    guard id == current else { return }
    switch event {
    case .started:
      if let mirrored { camera.mirror(mirrored) }
      camera.follow(id)
    case .found(let codes): found(codes)
    case .failed(let message):
      failed = true
      refuse(.failed, message)
    }
  }

  private func found(_ codes: [Sighting]) {
    let shown = codes.filter { picture.bounds.contains(CGPoint(x: $0.box.midX, y: $0.box.midY)) }
    for code in sightings.arrivals(shown, at: ProcessInfo.processInfo.systemUptime) {
      try? emitDetect(code)
    }
  }

  private func refuse(_ reason: ScannerReason, _ message: String) {
    current = nil
    camera.stop()
    try? emitUnavailable(ScannerRefusal(reason: reason, message: message))
  }
}

private final class Picture: ExactNativeView {
  override class var layerClass: AnyClass { AVCaptureVideoPreviewLayer.self }
  var preview: AVCaptureVideoPreviewLayer { layer as! AVCaptureVideoPreviewLayer }
  var moved: (() -> Void)?

  override func didMoveToWindow() {
    super.didMoveToWindow()
    moved?()
  }

  @available(iOS, deprecated: 17, message: "ScannerCamera follows the rotation.")
  override func layoutSubviews() {
    super.layoutSubviews()
    if #available(iOS 17, *) { return }
    guard let connection = preview.connection, connection.isVideoOrientationSupported else {
      return
    }
    switch window?.windowScene?.interfaceOrientation {
    case .landscapeLeft: connection.videoOrientation = .landscapeLeft
    case .landscapeRight: connection.videoOrientation = .landscapeRight
    case .portraitUpsideDown: connection.videoOrientation = .portraitUpsideDown
    default: connection.videoOrientation = .portrait
    }
  }
}
