import Foundation
import UniformTypeIdentifiers

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

struct LinkLiftStyle {
  enum Ground: UInt32 {
    case automatic, transparent, background, grouped, secondaryGrouped, tertiaryGrouped
  }

  let ground: Ground
  let inset: CGFloat?
  let radius: CGFloat

  init(_ offer: ExactSceneDragOffer) {
    ground = Ground(rawValue: offer.lift_ground) ?? .automatic
    inset = offer.lift_shape == 0 ? nil : CGFloat(offer.lift_inset)
    radius = CGFloat(offer.lift_radius)
  }

  // A collapsed inset has no outline. Never standardize a negative width
  // into a second rectangle on the other side of the source.
  func outline(in bounds: CGRect, limit: CGSize) -> (CGRect, CGFloat)? {
    guard let inset, inset.isFinite, radius.isFinite, radius >= 0,
      inset > -max(limit.width, limit.height),
      inset * 2 < min(bounds.width, bounds.height)
    else { return nil }
    let box = bounds.insetBy(dx: inset, dy: inset)
    return (box, min(radius, min(box.width, box.height) / 2))
  }
}

// Keep the bundle resource or a private copy with its advertised identity.
// Byte delivery can happen after the originating view has been recycled.
struct LinkPhoto: Sendable {
  let url: URL
  let path: String
  let size: Int
  let name: String
  let type: UTType
}

extension LinkPhoto {
  static func visible(_ name: String) -> Bool {
    !name.utf8.starts(with: ".".utf8)
      && !name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
      && !name.utf8.contains(where: { "/:\\".utf8.contains($0) })
      && name.rangeOfCharacter(from: .controlCharacters) == nil
  }

  init?(_ path: String, named title: String?, resources: URL) {
    let parts = path.split(separator: "/", omittingEmptySubsequences: false)
    guard parts.first == "assets", parts.count > 1,
      !path.contains("\0"), !path.contains("\\"),
      parts.allSatisfy({ !$0.isEmpty && $0 != "." && $0 != ".." })
    else { return nil }
    let file = resources.appendingPathComponent(path)
    let ext = file.pathExtension.lowercased()
    switch ext {
    case "jpg", "jpeg": type = .jpeg
    case "png": type = .png
    default: return nil
    }
    let root = resources.resolvingSymlinksInPath().appendingPathComponent("assets").path + "/"
    let resolved = file.resolvingSymlinksInPath()
    guard resolved.path.utf8.starts(with: root.utf8),
      let metadata = try? resolved.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey]),
      metadata.isRegularFile == true, let size = metadata.fileSize, size > 0
    else { return nil }
    url = resolved
    self.size = size
    self.path = path
    if let title {
      guard Self.visible(title) else { return nil }
      let suffix = (title as NSString).pathExtension.lowercased()
      let matches = suffix == ext || (type == .jpeg && ["jpg", "jpeg"].contains(suffix))
      name = matches ? title : title + "." + ext
      guard name.utf8.count <= 255 else { return nil }
    } else {
      name = file.lastPathComponent
    }
  }

  static func decode(_ bytes: Slice<UnsafeBufferPointer<UInt8>>) -> [String]? {
    if bytes.isEmpty { return [] }
    guard bytes.last == 10 else { return nil }
    var fields = [String]()
    for part in bytes.dropLast().split(separator: 10, omittingEmptySubsequences: false) {
      guard let value = String(bytes: part, encoding: .utf8)?.removingPercentEncoding else {
        return nil
      }
      fields.append(value)
    }
    return fields
  }
}

// Pictures belong to the formatted text. A receiver that asks only for
// image files must not mistake a landmark card for a photo collection.
struct LinkDocument: Sendable {
  private enum Part: Sendable {
    case markup(Substring)
    case image(Substring, LinkPhoto, Substring)
  }

  private let title: String
  private let parts: [Part]
  let types: [UTType]

  private static let tag = try? NSRegularExpression(
    pattern: #"<([a-zA-Z/!][^\s/>]*+)(?:[^>"'<]++|"[^"]*"|'[^']*')*>"#)
  private static let source = try? NSRegularExpression(
    pattern: #"(?i)"[^"]*"|'[^']*'|\s+src\s*=\s*("[^"]*"|'[^']*')"#)

  // Build the same list of usable pictures for eligibility and both
  // representations. Consume quoted attributes whole so an alt string
  // containing "src=" can never select a different resource.
  init?(title: String, html: String, photos: [LinkPhoto]) {
    guard let tag = Self.tag, let source = Self.source else { return nil }
    var output = [Part]()
    var remaining = 64 << 20
    var cursor = html.startIndex
    var hasText = false
    var hasImage = false
    for match in tag.matches(in: html, range: NSRange(html.startIndex..., in: html)) {
      guard let element = Range(match.range, in: html),
        let name = Range(match.range(at: 1), in: html)
      else { continue }
      let preceding = html[cursor..<element.lowerBound]
      if !preceding.isEmpty {
        output.append(.markup(preceding))
        hasText = hasText || preceding.contains(where: { !$0.isWhitespace })
      }
      cursor = element.upperBound
      guard html[name].lowercased() == "img" else {
        output.append(.markup(html[element]))
        continue
      }
      guard
        let attr = source.matches(in: html, range: match.range).first(where: {
          $0.range(at: 1).location != NSNotFound
        }), let quoted = Range(attr.range(at: 1), in: html)
      else { continue }
      let value = html.index(after: quoted.lowerBound)..<html.index(before: quoted.upperBound)
      let path = html[value].replacingOccurrences(of: "&quot;", with: "\"")
        .replacingOccurrences(of: "&#39;", with: "'")
        .replacingOccurrences(of: "&lt;", with: "<")
        .replacingOccurrences(of: "&gt;", with: ">")
        .replacingOccurrences(of: "&amp;", with: "&")
      guard let photo = photos.first(where: { $0.path.utf8.elementsEqual(path.utf8) }),
        photo.size <= min(32 << 20, remaining)
      else { continue }
      remaining -= photo.size
      hasImage = true
      output.append(
        .image(
          html[element.lowerBound..<value.lowerBound], photo,
          html[value.upperBound..<element.upperBound]))
    }
    let tail = html[cursor...]
    output.append(.markup(tail))
    hasText = hasText || tail.contains(where: { !$0.isWhitespace })
    guard !title.isEmpty || hasImage || hasText else { return nil }
    self.title = title
    parts = output
    types = hasImage ? [.flatRTFD, .html] : (hasText ? [.html] : [])
  }

  func render(_ type: UTType) -> Data? {
    let rich = type == .flatRTFD
    let text = NSMutableAttributedString(string: title)
    var result = ""
    for part in parts {
      switch part {
      case .markup(let markup):
        if !rich { result += markup }
      case .image(let prefix, let photo, let suffix):
        guard let data = try? Data(contentsOf: photo.url, options: .mappedIfSafe),
          data.count == photo.size
        else { continue }
        if rich {
          let attachment = NSTextAttachment(data: data, ofType: photo.type.identifier)
          if text.length > 0 { text.append(NSAttributedString(string: "\n")) }
          text.append(NSAttributedString(attachment: attachment))
        } else {
          result += prefix
          result += "data:" + (photo.type == .jpeg ? "image/jpeg" : "image/png") + ";base64,"
          result += data.base64EncodedString()
          result += suffix
        }
      }
    }
    if rich {
      return try? text.data(
        from: NSRange(location: 0, length: text.length),
        documentAttributes: [.documentType: NSAttributedString.DocumentType.rtfd])
    }
    return Data(result.utf8)
  }
}

struct LinkOffer {
  let style: LinkLiftStyle
  let photos: [LinkPhoto]
  let files: Bool
  let plain: String
  let html: Data
  let document: LinkDocument?
  let localTransfer: LocalLinkTransfer?
  let dragStart: Bool
  let dragEnd: UInt32

  init?(_ scene: Snapshot, _ id: UInt32, resources: URL? = Bundle.main.resourceURL) {
    guard let offer: ExactSceneDragOffer = scene.row(id, .dragoffer)
    else { return nil }
    var count = 0
    guard
      let base = exact_snapshot_side_text(
        scene.raw, SceneTable.dragoffer.rawValue, UInt64(id), &count)
    else { return nil }
    let bytes = UnsafeBufferPointer(start: base, count: count)
    let (a, b, c) = (Int(offer.plain_end), Int(offer.html_end), Int(offer.type_end))
    let (d, e) = (Int(offer.data_end), Int(offer.assets_end))
    guard a <= b, b <= c, c <= d, d <= e, e <= count,
      let plain = String(bytes: bytes[..<a], encoding: .utf8),
      let type = String(bytes: bytes[b..<c], encoding: .utf8),
      let data = String(bytes: bytes[c..<d], encoding: .utf8),
      let paths = LinkPhoto.decode(bytes[d..<e]),
      let names = LinkPhoto.decode(bytes[e..<count]),
      names.isEmpty || (d == 0 && names.count == paths.count && offer.has_pictures == 0),
      paths.isEmpty || !names.isEmpty || offer.has_pictures == 1
    else { return nil }
    files = !names.isEmpty
    let images: [LinkPhoto]
    if files {
      guard let collection = namedLinkFiles(paths, names, resources) else { return nil }
      images = collection
    } else {
      images =
        resources.map { root in
          paths.compactMap { LinkPhoto($0, named: nil, resources: root) }
        } ?? []
    }
    let confined = b == 0 && type.hasPrefix("x-exact/") && !files
    guard b > 0 || (files && !images.isEmpty) || confined,
      offer.moves == 0 || confined
    else { return nil }
    photos = images
    // Providers outlive the originating node and the borrowed scene bytes.
    self.plain = plain
    style = LinkLiftStyle(offer)
    dragStart = offer.drag_start != 0
    dragEnd = offer.drag_end
    html = Data(bytes[a..<b])
    if offer.has_pictures == 1 && !html.isEmpty {
      guard
        let card = LinkDocument(
          title: plain, html: String(decoding: html, as: UTF8.self),
          photos: images)
      else { return nil }
      document = card
    } else {
      document = nil
    }
    localTransfer =
      type.isEmpty
      ? nil
      : LocalLinkTransfer(
        type: type, data: data, origin: (scene.header.session, scene.header.generation),
        confined: confined, moves: offer.moves != 0)
  }
}

// The provider may outlive the gesture. Tie actions to the native drag session
// and resolve each callback against the same mounted generation.
@MainActor
final class LinkLift {
  private enum Phase { case prepared, dragging, ended }
  private var phase = Phase.prepared
  private let start: Bool
  private let end: Bool
  private let post: (SceneNativeEvent, Bool) -> Void

  init?(
    _ offer: LinkOffer, _ host: SessionView, _ scene: Snapshot, _ id: UInt32, _ generation: UInt32
  ) {
    let item = offer.localTransfer
    item?.owner = host
    let reports = offer.dragEnd == 2
    if reports { item?.reports = true }
    guard offer.dragStart || offer.dragEnd != 0 else { return nil }
    start = offer.dragStart
    end = offer.dragEnd != 0
    let owner = scene.header.session
    let epoch = scene.header.generation
    post = { [weak host] kind, copied in
      guard let host, let current = host.snapshot, current.header.session == owner,
        current.header.generation == epoch, current.node(id)?.generation == generation
      else { return }
      var value = ""
      if reports && kind == .dragend {
        // Only the engine can confirm a local drop. The system can confirm an export.
        let result: String
        if let item, item.ticket != 0 {
          result = String(item.ticket)
        } else {
          result = copied && item?.confined != true ? "copy" : "none"
        }
        value = "\(result)\n\(item?.type ?? "")"
      }
      host.postLinkDrag(id, generation, kind, current, value)
    }
  }

  func begin() {
    guard phase == .prepared else { return }
    phase = .dragging
    if start { post(.dragstart, false) }
  }

  func finish(copied: Bool = false) {
    let moved = phase == .dragging
    phase = .ended
    if moved && end { post(.dragend, copied) }
  }
}
