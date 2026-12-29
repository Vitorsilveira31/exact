/// AppKit aligns the title but places the symbol against the full bezel. Ask for the
/// image rect of a fitted button at the same alignment, including the native gap.
class MacCaptionCell: NSButtonCell {
  override func imageRect(forBounds bounds: NSRect) -> NSRect {
    guard image != nil, !title.isEmpty else { return super.imageRect(forBounds: bounds) }
    let spare = max(0, bounds.width - cellSize.width)
    var fitted = bounds
    fitted.origin.x += spare * (alignment == .left ? 0 : alignment == .right ? 1 : 0.5)
    fitted.size.width -= spare
    return super.imageRect(forBounds: fitted)
  }
}

func macSymbolWeight(_ snapshot: Snapshot, _ id: UInt32) -> NSFont.Weight {
  let text: ExactSceneTextStyle? = snapshot.row(id, .textstyle)
  let weight = text?.weight ?? 0
  return weight == 0 ? .regular : macTextWeight(weight)
}

/// A cell does not tell its image the direction, so a chevron would point the wrong way.
private func macRightToLeft(_ symbol: NSImage) -> NSImage {
  let turned = NSImage(size: symbol.size, flipped: false) { rect in
    symbol.draw(
      in: rect, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true,
      hints: [
        .userInterfaceLayoutDirection: NSUserInterfaceLayoutDirection.rightToLeft.rawValue
      ])
    return true
  }
  (turned.isTemplate, turned.alignmentRect) = (symbol.isTemplate, symbol.alignmentRect)
  return turned
}

@MainActor func configureMacButtonSymbol(
  _ view: MacButtonFace, _ id: UInt32?, leading: Bool, _ snapshot: Snapshot, _ host: SessionView
) {
  let cell = view.cell
  // A symbol can change or disappear independently of the title and bezel.
  let hadImage = cell.image != nil
  if id != nil || hadImage { view.invalidateDisplay() }
  guard let id, let node = snapshot.node(id) else {
    _ = macReplacingSymbol(view, cell, nil, nil, 0, 0, nil)
    _ = macButtonSpinner(view, "")
    cell.image = nil
    cell.imagePosition = .noImage
    view.alignCaption()
    if hadImage { view.fitBezel() }
    view.reported = nil
    return
  }
  let row: ExactSceneImageSource? = snapshot.row(id, .imagesource)
  let source = row?.kind == 2 ? snapshot.sideText(id, .imagesource) : ""
  let points = CGFloat(
    snapshot.font(id) ?? Float(NSFont.systemFontSize(for: cell.controlSize)))
  var config = NSImage.SymbolConfiguration(
    pointSize: points, weight: macSymbolWeight(snapshot, id))
  let style: ExactSceneImageStyle? = snapshot.row(id, .imagestyle)
  let tint = style.flatMap { $0.tint == 1 ? macCaptionColor($0.light, $0.dark) : nil }
  if let paint = symbolPaint(style, tint) {
    config = config.applying(paint)
  } else if let tint {
    config = config.applying(.init(paletteColors: [tint]))
  }
  let spinner = macButtonSpinner(view, source)
  defer { placeMacButtonSpinner(view) }
  var resolved: String?
  let image =
    source.isEmpty
    ? nil
    : spinner ?? macTemplateIcon(source, points, tint: tint)
      ?? symbolNamed(source) { candidate in
        resolved = candidate
        return macSymbol(candidate, symbolValue(style), nil)?
          .withSymbolConfiguration(config)
      }
  cell.image = image.map { view.isRtl && resolved != nil ? macRightToLeft($0) : $0 }
  // The room of the glyph depends on the image position and the bezel, which are set below.
  defer {
    _ = macReplacingSymbol(
      view, cell, image, (style?.symbol_rendering ?? 0) & 4 != 0 ? resolved : nil, id,
      node.generation, nil, value: symbolValue(style))
  }
  if cell.image == nil {
    cell.imagePosition = .noImage
  } else if cell.title.isEmpty {
    cell.imagePosition = .imageOnly
  } else {
    switch view.faceSpec.imagePlacement {
    case 1: cell.imagePosition = .imageLeading
    case 2: cell.imagePosition = .imageTrailing
    // The face is not flipped, so AppKit's "above" is under the title.
    case 3: cell.imagePosition = .imageBelow
    case 4: cell.imagePosition = .imageAbove
    default: cell.imagePosition = leading ? .imageLeading : .imageTrailing
    }
  }

  // Setting imagePosition resets the alignment, including when the image moves above the title.
  view.alignCaption()

  // A chosen button draws its own fill in the room of the bezel that it replaces.
  let bordered = cell.isBordered
  if view.selectedBezel { cell.isBordered = true }
  defer { cell.isBordered = bordered }
  if view.faceSpec.circle {
    // The push bezel gives the control height. The circular bezel measures the glyph.
    cell.isBordered = true
    cell.bezelStyle = .push
  } else {
    view.fitBezel()
  }
  // The symbol belongs to the cell. Its intrinsic box includes the title and
  // platform spacing, independent of the frame that Core eventually assigns.
  // Keep the requested name even if AppKit has no glyph. A late clear
  // must never erase a newer symbol's measurement.
  var size = cell.image == nil ? .zero : cell.cellSize
  if let difference = view.faceSpec.circlePaddingDifference, cell.image != nil {
    // Layout adds the padding on each axis. Reserve the difference on the shorter axis.
    size.width = size.height + CGFloat(max(0, -difference))
    size.height += CGFloat(max(0, difference))
    cell.bezelStyle = .circular
  } else if let image = cell.image, cell.bezelStyle == .flexiblePush {
    // AppKit sizes a symbol by its alignment rect. Keep the cell's padding
    // around the full image unless the title already reserves that height.
    let title = cell.titleRect(forBounds: NSRect(origin: .zero, size: size))
    size.height += max(0, image.size.height - max(title.height, image.alignmentRect.height))
  }
  let measured = (id, node.generation, source, size)
  if let previous = view.reported, previous == measured { return }
  guard cell.image == nil || (size.width > 0 && size.height > 0) else { return }
  view.reported = measured
  let record = ExactSceneNaturalImageSize(
    session: snapshot.header.session, revision: snapshot.header.revision, node: id,
    generation: node.generation, width: Float(size.width), height: Float(size.height),
    source_offset: 0, source_count: 0)
  macWindowImages(host).report(record, source: source, to: host, caption: true)
}

func flushMacButtonSizes(_ host: SessionView) {
  (host.imageLoaderStorage as? MacWindowImages)?.flushCaptions(host)
}

func macWindowImages(_ host: SessionView) -> MacWindowImages {
  if let existing = host.imageLoaderStorage as? MacWindowImages { return existing }
  let images = MacWindowImages()
  #if DEVELOPMENT
    let args = ProcessInfo.processInfo.arguments
    if let idx = args.firstIndex(of: "--transport-origin"), idx + 1 < args.count {
      images.loader.originOverride = args[idx + 1]
    }
  #endif
  host.imageLoaderStorage = images
  return images
}

@MainActor func trimMacImageCaches(_ host: SessionView) {
  (host.imageLoaderStorage as? MacWindowImages)?.trimForIdle()
}

final class MacWindowImages {
  let loader = MacImageLoader()
  private var pendingSizes: [UInt32: (ExactSceneNaturalImageSize, String)] = [:]

  var hasPendingLoads: Bool { loader.hasPendingLoads || !pendingSizes.isEmpty }

  @MainActor func trimForIdle() {
    compactMacDict(&pendingSizes, floor: 32)
    loader.trimForIdle()
  }

  private var captionPending = false
  private var flushingCaptions = false

  // A symbol is already measured during apply. Submit that batch immediately
  // after acknowledgement so the first display uses the native width.
  func flushCaptions(_ host: SessionView) {
    guard captionPending, !flushingCaptions else { return }
    captionPending = false
    flushingCaptions = true
    defer { flushingCaptions = false }
    flushSizes(host)
  }

  // Cached images can finish inside apply(). Wait until the scene is mounted
  // and send all the rows from that turn in one batch.
  func report(
    _ record: ExactSceneNaturalImageSize, source: String, to host: SessionView,
    caption: Bool = false
  ) {
    let schedule = pendingSizes.isEmpty
    pendingSizes[record.node] = (record, source)
    if caption && !flushingCaptions {
      captionPending = true
    } else if schedule {
      DispatchQueue.main.async { [weak self, weak host] in self?.flushImages(host) }
    }
  }

  private func flushImages(_ host: SessionView?) {
    if let host, !reportAppLists(host, above: pendingSizes.keys) { return retry(host) }
    flushSizes(host)
  }

  private func retry(_ host: SessionView?) {
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(1)) { [weak self, weak host] in
      self?.flushImages(host)
    }
  }

  private func flushSizes(_ host: SessionView?) {
    guard let host, !host.retired, let session = host.session, let snapshot = host.snapshot else {
      pendingSizes.removeAll()
      return
    }
    var records: [ExactSceneNaturalImageSize] = []
    var arena: [UInt8] = []
    for (record, source) in pendingSizes.values {
      guard record.session == snapshot.header.session,
        snapshot.node(record.node)?.generation == record.generation
      else { continue }
      var row = record
      row.source_offset = UInt32(arena.count)
      row.source_count = UInt32(source.utf8.count)
      arena.append(contentsOf: source.utf8)
      records.append(row)
    }
    if records.isEmpty {
      pendingSizes.removeAll()
      return
    }
    let result = records.withUnsafeBufferPointer { rows in
      arena.withUnsafeBufferPointer { postMacImageSizes(session, rows, $0) }
    }
    if result < 0 { return retry(host) }
    pendingSizes.removeAll(keepingCapacity: true)
    if result == 0 {
      host.presentRefusal(host.sessionError())
    } else if !macCoreOffMain {
      host.take()
    }
  }
}

@inline(__always) private func symbolValue<T>(_ style: T?) -> UInt32 { 0 }
@inline(__always) private func symbolPaint<T>(_ style: T?, _ tint: NSColor?) -> NSImage
  .SymbolConfiguration?
{ nil }
