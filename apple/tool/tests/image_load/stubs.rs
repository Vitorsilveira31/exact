pub(super) const COMMON_STUBS_SWIFT: &str = r#"
import Foundation
import UIKit

enum SceneTable: UInt32 { case imagesource = 1, imagestyle = 2, textstyle = 3 }
struct ExactSceneTextStyle { var weight: UInt32 }
enum SceneFlag {
  static let imageLazy: UInt32 = 1 << 0
  static let layoutRtl: UInt32 = 1 << 1
}

struct ExactSceneHeader {
  var session: UInt64 = 1
  var revision: UInt64 = 1
  var generation: UInt64 = 1
}

struct ExactSceneNode {
  var node: UInt32
  var generation: UInt32
  var flags: UInt32 = 0
  var frame: CGRect = CGRect(x: 0, y: 0, width: 40, height: 40)
  var x: CGFloat { frame.minX }
  var y: CGFloat { frame.minY }
}

struct ExactSceneImageSource {
  var kind: UInt32
}

struct ExactSceneImageStyle {
  var fit: UInt32 = 0
  var extend: UInt32 = 0
  var tint: UInt32 = 0
  var light: UInt32 = 0
  var dark: UInt32 = 0
  var symbol_rendering: UInt32 = 0
  var symbol_ink: UInt32 = 0
  var palette_count: UInt32 = 0
  var palette_1_light: UInt32 = 0
  var palette_1_dark: UInt32 = 0
  var palette_1_role: UInt32 = 0
  var palette_2_light: UInt32 = 0
  var palette_2_dark: UInt32 = 0
  var palette_2_role: UInt32 = 0
  var palette_3_light: UInt32 = 0
  var palette_3_dark: UInt32 = 0
  var palette_3_role: UInt32 = 0
}

struct ExactSceneNaturalImageSize {
  var session: UInt64
  var revision: UInt64
  var node: UInt32
  var generation: UInt32
  var width: Float
  var height: Float
  var source_offset: UInt32
  var source_count: UInt32
}

func stringBytes(_ read: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?) -> String {
  var count = 0
  guard let ptr = read(&count), count > 0 else { return "" }
  return String(decoding: UnsafeBufferPointer(start: ptr, count: count), as: UTF8.self)
}

func exact_images_snapshot_source(
  _ raw: UnsafeRawPointer?, _ id: UInt32, _ count: UnsafeMutablePointer<Int>?
) -> UnsafePointer<UInt8>? {
  guard let raw else {
    count?.pointee = 0
    return nil
  }
  let snap = Unmanaged<Snapshot>.fromOpaque(raw).takeUnretainedValue()
  guard let bytes = snap.sourceBytes[id], !bytes.isEmpty else {
    count?.pointee = 0
    return nil
  }
  count?.pointee = bytes.count
  return bytes.withUnsafeBufferPointer { $0.baseAddress }
}

func exact_images_sizes(
  _ session: UnsafeMutableRawPointer?,
  _ rows: UnsafePointer<ExactSceneNaturalImageSize>?,
  _ count: Int,
  _ arena: UnsafePointer<UInt8>?,
  _ arenaCount: Int
) -> Bool {
  guard let session, let rows, count > 0 else { return true }
  let host = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  var batch: [(UInt32, Float, Float, String)] = []
  for i in 0..<count {
    let r = rows[i]
    let src: String
    if let arena, r.source_count > 0, Int(r.source_offset + r.source_count) <= arenaCount {
      src = String(
        decoding: UnsafeBufferPointer(
          start: arena.advanced(by: Int(r.source_offset)), count: Int(r.source_count)),
        as: UTF8.self)
    } else {
      src = ""
    }
    batch.append((r.node, r.width, r.height, src))
  }
  host.sizeReports.append(batch)
  return true
}

func listSymbolConfiguration(_ snapshot: Snapshot, _ id: UInt32) -> UIImage.SymbolConfiguration? { nil }

@MainActor func sceneHit(_ view: UIView, _ point: CGPoint, _ event: UIEvent?) -> UIView? {
  view.hitTest(point, with: event)
}

final class Snapshot {
  var raw: UnsafeMutableRawPointer { Unmanaged.passUnretained(self).toOpaque() }
  var header = ExactSceneHeader()
  var nodes: [UInt32: ExactSceneNode] = [:]
  var styles: [UInt32: ExactSceneImageStyle] = [:]
  var imageSources: [UInt32: ExactSceneImageSource] = [:]
  var sourceBytes: [UInt32: [UInt8]] = [:]
  var names: [UInt32: String] = [:]
  var fonts: [UInt32: UIFont] = [:]
  var onlyWeight = false
  func font(_ id: UInt32) -> Float? { onlyWeight ? nil : fonts[id].map { Float($0.pointSize) } }

  func setSource(_ id: UInt32, kind: UInt32, source: String) {
    imageSources[id] = ExactSceneImageSource(kind: kind)
    sourceBytes[id] = Array(source.utf8)
  }

  func node(_ id: UInt32) -> ExactSceneNode? { nodes[id] }
  var parents: [UInt32: Int64] = [:]
  func parent(_ id: UInt32) -> Int64 { parents[id] ?? -1 }
  func pixelRect(_ box: CGRect, in parent: Int64) -> CGRect { box }
  func name(_ id: UInt32) -> String { names[id] ?? "" }
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    switch table {
    case .imagesource: return imageSources[id] as? T
    case .imagestyle: return styles[id] as? T
    case .textstyle: return onlyWeight ? ExactSceneTextStyle(weight: 900) as? T : nil
    }
  }
}

final class SessionView: UIView {
  func platformFont(_ id: UInt32) -> UIFont {
    snapshot?.fonts[id] ?? .systemFont(ofSize: 17)
  }
  func symbolImage(_ key: String) -> UIImage? {
    UIImage(systemName: key, compatibleWith: traitCollection)
  }
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
  var acknowledgement: CFRunLoopObserver? = nil
  var contentRect = CGRect(x: 0, y: 0, width: 390, height: 844)
  let imageLoader = ImageLoader()
  var pendingImageSizes: [UInt32: (ExactSceneNaturalImageSize, String)] = [:]
  var imageSizePosted = false
  var buttonFaceSizePending = false
  var flushingButtonFaceSizes = false
  var sizeReports: [[(UInt32, Float, Float, String)]] = []
  var refusals: [String] = []

  func startNearbyImages(_ scroll: UIScrollView, _ delta: Double) {}
  func renewNearbyImages() {}
  func configureImageMountProbe(_ view: SceneImageView) {}
  func sessionError() -> String { "" }
  func refuse(_ msg: String) { refusals.append(msg) }
  func take() {}
}

extension SceneImageView {
  @inline(__always) func notifyImageMountRemoved(cancelled: Bool) {}
  @inline(__always) func notifyImageMountRequested(from: CGSize, to: CGSize, replacing: Bool) {}
  @inline(__always) func clearImageScopeTint() {}
}
"#;
