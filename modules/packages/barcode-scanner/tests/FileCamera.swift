import CoreGraphics
import CoreImage
import ExactAppModules

#if os(macOS)
  import AppKit
  import AVFoundation
#else
  import UIKit
#endif

/// Stands in for the camera. A picture is an image, drawn over the view point for pixel.
@MainActor final class FileCamera {
  static var allows = true
  /// Holds back the answer about the permission.
  static var asking = false
  static var cameras = FacingMode.allCases
  static var last: FileCamera?

  var directions: (([String], [String]) -> Void)?
  var tracksDirections = false

  var report: ((String, CameraEvent) -> Void)?
  private(set) var running = false
  private(set) var torch = false
  /// The camera that was started last.
  private(set) var id = ""
  /// What the view asked for, in order.
  var calls: [String] = []

  init(preview: CALayer) { Self.last = self }

  #if os(macOS)
    static func discover() -> MacCameras {
      MacCameras(devices: cameras.map { ($0.rawValue, $0 == .user ? .unspecified : .back) })
    }
  #else
    static func id(_ facing: FacingMode) -> String? {
      cameras.contains(facing) ? facing.rawValue : nil
    }
  #endif

  static func allowed() async -> Bool {
    while asking { try? await Task.sleep(for: .milliseconds(10)) }
    return allows
  }

  @MainActor func observeDirections(
    in view: ExactNativeView, change: @escaping @MainActor ([String], [String]) -> Void
  ) -> NSObject? {
    guard tracksDirections else { return nil }
    directions = change
    return NSObject()
  }

  func mirror(_ enabled: Bool) { calls.append("mirror \(enabled)") }

  func start(_ id: String, formats: Set<BarcodeFormat>, torch: Bool) {
    (self.id, self.torch, running) = (id, torch, true)
    calls.append("start \(id)")
  }

  func set(formats: Set<BarcodeFormat>, torch: Bool) {
    self.torch = torch
    calls.append("set")
  }

  func stop() {
    running = false
    calls.append("stop")
  }

  func follow(_ id: String) { calls.append("follow \(id)") }

  /// The preview layer mirrors the coordinates of the front camera and keeps the order of corners.
  func show(_ image: CIImage, mirrored: Bool = false) {
    let (width, height) = (image.extent.width, image.extent.height)
    // Core Image has its origin at the bottom left.
    func flip(_ p: CGPoint) -> CGPoint {
      CGPoint(x: mirrored ? width - p.x : p.x, y: height - p.y)
    }
    let codes = CIDetector(ofType: CIDetectorTypeQRCode, context: nil)?.features(in: image) ?? []
    let sightings = codes.compactMap { feature -> Sighting? in
      guard let code = feature as? CIQRCodeFeature, let value = code.messageString else {
        return nil
      }
      let box = code.bounds
      return Sighting(
        format: .qrCode, value: value,
        box: CGRect(
          x: mirrored ? width - box.maxX : box.minX, y: height - box.maxY, width: box.width,
          height: box.height),
        corners: [code.topLeft, code.bottomLeft, code.bottomRight, code.topRight].map(flip))
    }
    report?(id, .found(sightings))
  }
}
