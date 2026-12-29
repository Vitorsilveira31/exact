import CoreGraphics
import QuartzCore
import UIKit

/// Row-local hit target for a pressable node inside a rasterized row (`LLP 1238.000` Slice 2).
struct RowRasterHitRect {
  let rect: CGRect
  let node: UInt32
  let generation: UInt32
}

private let rasterDisabledActions: [String: CAAction] = [
  "position": NSNull(), "bounds": NSNull(), "frame": NSNull(), "contents": NSNull(),
  "contentsScale": NSNull(), "opaque": NSNull(), "onOrderIn": NSNull(), "onOrderOut": NSNull(),
]

/// Host view mounting a pre-rasterized list row `CGImage` (`LLP 1238.000` D3, `LLP 1250.002`).
final class RasterRowHostView: UIView {
  private var hitRects: [RowRasterHitRect] = []
  private var onTap: ((RowRasterHitRect) -> Void)?
  private var tapRecognizer: UITapGestureRecognizer?

  override init(frame: CGRect) {
    super.init(frame: frame)
    isUserInteractionEnabled = false
    isOpaque = false
    isAccessibilityElement = false
    accessibilityElementsHidden = true
    insetsLayoutMarginsFromSafeArea = false
    layer.contentsGravity = .resize
    layer.actions = rasterDisabledActions
  }

  override var canBecomeFocused: Bool { false }
  override var preferredFocusEnvironments: [any UIFocusEnvironment] { [] }

  required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }

  func install(
    image: CGImage,
    scale: CGFloat,
    frame: CGRect,
    isOpaque: Bool = false,
    hitRects: [RowRasterHitRect] = [],
    onTap: ((RowRasterHitRect) -> Void)? = nil
  ) {
    if self.frame != frame { self.frame = frame }
    self.hitRects = hitRects
    self.onTap = onTap
    if self.isOpaque != isOpaque {
      self.isOpaque = isOpaque
      layer.isOpaque = isOpaque
    }
    if layer.contentsScale != scale { layer.contentsScale = scale }
    if (layer.contents as AnyObject?) !== image { layer.contents = image }
    let interactive = !hitRects.isEmpty
    if isUserInteractionEnabled != interactive { isUserInteractionEnabled = interactive }
    if interactive && tapRecognizer == nil {
      let tap = UITapGestureRecognizer(target: self, action: #selector(handleConfirmedTap(_:)))
      tap.cancelsTouchesInView = false
      tap.delaysTouchesBegan = false
      addGestureRecognizer(tap)
      tapRecognizer = tap
    }
    tapRecognizer?.isEnabled = interactive
  }

  func clearForReuse() {
    if layer.contents != nil { layer.contents = nil }
    if !hitRects.isEmpty { hitRects.removeAll(keepingCapacity: true) }
    onTap = nil
    if isUserInteractionEnabled { isUserInteractionEnabled = false }
    tapRecognizer?.isEnabled = false
  }

  override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
    guard !hitRects.isEmpty else { return false }
    return hitRects.contains { $0.rect.contains(point) }
  }

  @objc private func handleConfirmedTap(_ recognizer: UITapGestureRecognizer) {
    guard recognizer.state == .ended, let onTap else { return }
    let loc = recognizer.location(in: self)
    if let hit = hitRects.last(where: { $0.rect.contains(loc) }) {
      onTap(hit)
    }
  }
}

/// Pending asset/remote image warm request captured for an eligible rasterized row.
struct RowRasterPendingAsset: Equatable {
  var area: CGFloat { pixels.width * pixels.height }
  let nodeId: UInt32
  let nodeGeneration: UInt32
  let kind: UInt32
  let name: String
  let pixels: CGSize
  let fit: UInt32
  let scale: CGFloat
  let mode: RowRasterImageContentMode
  let cornerRadius: CGFloat
}

typealias RowRasterReply = Result<(CGImage?, CGSize), Error>

extension RowRasterHost {
  final class WarmTicket {
    let asset: RowRasterPendingAsset
    var handle: (NSString, UUID)?
    init(_ asset: RowRasterPendingAsset) { self.asset = asset }

    func cancel(_ view: SessionView) {
      if let (key, ticket) = handle { rowRasterCancelAsset(view, key, ticket) }
    }
  }

  func cancelWarmAssets(_ rowId: UInt32, view: SessionView) {
    guard let tickets = warmingAssets.removeValue(forKey: rowId) else { return }
    for ticket in tickets.values { ticket.cancel(view) }
  }

  func rebalanceWarmAssetPriorities(view: SessionView, scroll: UIScrollView) {
    guard let scene = view.snapshot, scroll.bounds.height > 0 else { return }
    let scrollId = UInt32(clamping: scroll.tag)
    let visible = scroll.bounds.insetBy(dx: 0, dy: -40)
    for (rowId, tickets) in warmingAssets where activeTiles[rowId]?.owner.scrollId == scrollId {
      guard let row = scene.node(rowId) else { continue }
      for ticket in tickets.values {
        if let (key, id) = ticket.handle {
          rowRasterUpdateAssetPriority(view, key, id, onScreen: visible.intersects(row.frame))
        }
      }
    }
  }

  func flushDeferredAssetRepaints(view: SessionView, scroll: UIScrollView? = nil) {
    guard !deferredAssetRepaints.isEmpty, let scene = view.snapshot else { return }
    for (id, entry) in deferredAssetRepaints {
      let sid = entry.owner.scrollId
      if let scroll, view.views[sid] !== scroll { continue }
      guard activeTiles[id]?.owner == entry.owner, entry.owner.matches(id, scene),
        let node = scene.node(id), let port = view.views[sid] as? UIScrollView
      else {
        deferredAssetRepaints[id] = nil
        continue
      }
      let velocity = currentScrollVelocity(sid)
      guard velocity < 10_000, port.bounds.height > 0,
        port.bounds.insetBy(dx: 0, dy: -port.bounds.height / 2).intersects(node.frame)
      else { continue }
      if case .raster(let key) = entry.wait {
        // A completed tile can fill the overscan band without taking the redraw slot.
        if shelf.cachedImage(for: key) == nil {
          guard port.bounds.intersects(node.frame), !uncachedRedraw, !shelf.isRendering(key)
          else { continue }
        }
      } else {
        // A worker finishing in another list cannot open this row's fetch window.
        guard scroll != nil else { continue }
        if case .remote = entry.wait, velocity >= 1_500,
          isFarOffscreen(rowFrame: node.frame, scroll: port)
        {
          continue
        }
      }
      repaintTileAfterWarm(id, view, scene)
    }
  }

  func repaintTileAfterWarm(_ id: UInt32, _ view: SessionView, _ scene: Snapshot) {
    deferredAssetRepaints[id] = nil
    guard let node = scene.node(id), let tile = activeTiles[id], tile.owner.matches(id, scene),
      let fresh = captureRowIfEligible(
        rowId: id, rowNode: node, view: view, snapshot: scene, scale: currentScale(view))
    else { return }
    if fresh.snapshot.key == tile.key {
      scheduleAssetWarm(fresh, view: view)
    } else if let cached = shelf.cachedImage(for: fresh.snapshot.key) {
      installTile(fresh, cached, view, scene)
    } else {
      // A cache hit can resolve siblings before their loads start.
      retireResolved(fresh, view)
      enqueueReplacement(fresh)
    }
  }

  func enqueueReplacement(_ row: CapturedRow) {
    if !enqueueRaster(row) {
      deferredAssetRepaints[row.id] = (row.owner, .raster(row.snapshot.key))
    }
  }

  func retireResolved(_ row: CapturedRow, _ view: SessionView) {
    guard let tickets = warmingAssets[row.id] else { return }
    for (id, ticket) in tickets where !row.pendingAssets.contains(ticket.asset) {
      warmingAssets[row.id]?[id] = nil
      ticket.cancel(view)
    }
    if warmingAssets[row.id]?.isEmpty == true { warmingAssets[row.id] = nil }
  }

  func scheduleAssetWarm(_ row: CapturedRow, view: SessionView) {
    let rowId = row.id
    retireResolved(row, view)
    guard !row.pendingAssets.isEmpty, let scene = view.snapshot,
      let node = scene.node(rowId), row.owner.matches(rowId, scene)
    else { return }
    let owner = row.owner
    let scroll = view.views[owner.scrollId] as? UIScrollView
    let onScreen = !isFarOffscreen(rowFrame: node.frame, scroll: scroll)
    let velocity = currentScrollVelocity(owner.scrollId)
    let skipRemote = (!onScreen && velocity >= 1_500) || velocity >= 10_000
    if case .remote = deferredAssetRepaints[rowId]?.wait { deferredAssetRepaints[rowId] = nil }
    // Publish all tickets before a synchronous cache hit can repaint this row.
    var starts: [WarmTicket] = []
    for asset in row.pendingAssets where warmingAssets[rowId]?[asset.nodeId] == nil {
      if let prior = outcomes[asset.nodeId], prior.asset == asset, let until = prior.retryAfter,
        until > CACurrentMediaTime() || rowRasterBackedOff(view, asset)
      {
        continue
      }
      if skipRemote && asset.kind == 0 {
        deferredAssetRepaints[rowId] = (owner, .remote)
        continue
      }
      let ticket = WarmTicket(asset)
      warmingAssets[rowId, default: [:]][asset.nodeId] = ticket
      starts.append(ticket)
    }
    // Give large visible photos first choice of the available connections.
    starts.sort { $0.asset.area > $1.asset.area }
    for ticket in starts {
      let asset = ticket.asset
      guard warmingAssets[rowId]?[asset.nodeId] === ticket else { continue }
      ticket.handle = rowRasterWarmAsset(view, asset, onScreen: onScreen) {
        [weak self, weak view, weak ticket] result in
        guard let self, let ticket, self.warmingAssets[rowId]?[asset.nodeId] === ticket else {
          return
        }
        self.warmingAssets[rowId]?[asset.nodeId] = nil
        if self.warmingAssets[rowId]?.isEmpty == true { self.warmingAssets[rowId] = nil }
        guard let view, let scene = view.snapshot, self.activeTiles[rowId]?.owner == owner,
          owner.matches(rowId, scene), self.isCurrent(asset, view, scene)
        else { return }
        self.receive(result, for: asset, rowId: rowId, owner: owner, view: view, scene: scene)
      }
    }
  }

  func reportSize(_ view: SessionView, _ asset: RowRasterPendingAsset, _ size: CGSize) {
    if let previous = outcomes[asset.nodeId], previous.asset == asset, previous.retryAfter == nil {
      return
    }
    outcomes[asset.nodeId] = (asset, nil)
    rowRasterReportNaturalSize(view, asset, size)
  }

  private func receive(
    _ result: RowRasterReply, for asset: RowRasterPendingAsset, rowId: UInt32, owner: RowOwner,
    view: SessionView, scene: Snapshot
  ) {
    switch result {
    case .failure(let error):
      guard (error as NSError).code != NSURLErrorCancelled else { return }
      let until: Double
      if asset.kind == 1 {
        // An app can write a new file at the same path between requests.
        until = asset.name.utf8.starts(with: "app:/".utf8) ? 0 : .infinity
      } else {
        // A corrupt HTTP 200 has no transport backoff. Limit it to one try per two seconds.
        until = rowRasterBackedOff(view, asset) ? 0 : CACurrentMediaTime() + 2
      }
      outcomes[asset.nodeId] = (asset, until)
      rowRasterReportFailure(view, asset, error)
    case .success(let (image, natural)):
      guard let image, let node = scene.node(rowId) else { return }
      warmDecodedImages[rowId, default: [:]][asset.nodeId] = (asset, image)
      reportSize(view, asset, natural)
      if let port = view.views[owner.scrollId] as? UIScrollView, port.bounds.height > 0,
        !port.bounds.insetBy(dx: 0, dy: -port.bounds.height / 2).intersects(node.frame)
          || currentScrollVelocity(owner.scrollId) >= 10_000
      {
        deferredAssetRepaints[rowId] = (owner, .viewport)
      } else {
        repaintTileAfterWarm(rowId, view, scene)
      }
    }
  }
}

@inline(__always)
private func rowRasterBackedOff<T: UIView>(_: T, _: RowRasterPendingAsset) -> Bool { false }

@inline(__always)
private func rowRasterReportFailure<T: UIView>(_: T, _: RowRasterPendingAsset, _: Error) {}

@inline(__always)
private func rowRasterWarmAsset<T: UIView>(
  _: T, _: RowRasterPendingAsset, onScreen _: Bool, _: @escaping (RowRasterReply) -> Void
) -> (NSString, UUID)? { nil }

@inline(__always)
private func rowRasterUpdateAssetPriority<T: UIView>(
  _: T, _: NSString, _: UUID, onScreen _: Bool
) {}

@inline(__always)
private func rowRasterCancelAsset<T: UIView>(_: T, _: NSString, _: UUID) {}
