#![cfg(target_os = "macos")]

//! Automated end-to-end iOS Simulator test for `LLP 1238.000` (`RowRasterHost.swift`,
//! `RowRasterShelf.swift`, `RowRasterPainter.swift`, `SessionView`, and the flat accessibility list):
//! compiles the real Apple Swift session + row-raster sources against an in-memory `Session.h`
//! C fixture and verifies on iOS Simulator:
//! 1. Fail-closed eligibility (`1238.000/fail-closed-eligibility`): static `.box`+`.text` and
//!    pressable-card rows admit; `editable`, `href` side-table, and `gesture` side-table rows
//!    stay on native `RowRecycle` views.
//! 2. Atomic off-main swap + non-interactive static `RasterRowHostView` + per-descendant
//!    accessibility projection & object identity (`1238.000/atomic-handoff-and-a11y`).
//! 3. Synchronous stale-tile native restore before revision acknowledgement when a tiled row
//!    mutates (`1238.000/presentation-epoch-and-stale-restore`).
//! 4. Native order, input gates and deferred rows across a resize, a move and a lost scroll owner.
//! 5. Clean teardown via `SessionView.dispose()`.

use exact_apple_tool::{
    build::{emit_row_raster_list_links, link_moments},
    root, Result,
};
use std::{
    fs,
    path::{Path, PathBuf},
    process::Command,
};

const STUB_C: &str = concat!(
    include_str!("row_raster/Scene.c"),
    include_str!("support/snapshot_grid.c")
);

const HARNESS_SWIFT: &str = r#"
import Foundation
import UIKit

@_silgen_name("test_change_revision")
func test_change_revision() -> UInt64
@_silgen_name("test_changes")
func test_changes() -> UInt32
@_silgen_name("test_latest")
func test_latest() -> Double
@_silgen_name("test_renew_scroll")
func test_renew_scroll()
@_silgen_name("test_scroll_ends")
func test_scroll_ends() -> UInt32
@_silgen_name("test_scroll_offset")
func test_scroll_offset() -> Double
@_silgen_name("test_resting_offset")
func test_resting_offset() -> Double

final class TestScroll: CompletionScroll {
  override var animatingOffset: Bool { requestedAnimation }
  var requests: [(name: String, reply: (RowRasterReply) -> Void)] = []
  var cancelled: [String] = []
  var backedOff: String?
  var sizes: [String] = []
  var failures = 0
  var reads = 0
  var listGesture = false
  var simulatedTrack = false
  override var isTracking: Bool { simulatedTrack }
  var simulatedDrag = false
  override var isDragging: Bool { simulatedDrag }
}

@MainActor func listGestureHook(_ view: SessionView, _ id: UInt32, _ generation: UInt32) -> Bool {
  generation == 1 && (view.views[id] as? TestScroll)?.listGesture == true
}

@_silgen_name("test_scene_reset")
func test_scene_reset(_ children: UInt32)
@_silgen_name("test_scene_set_node")
func test_scene_set_node(
  _ id: UInt32, _ gen: UInt32, _ kind: UInt32, _ flags: UInt32,
  _ x: Float, _ y: Float, _ w: Float, _ h: Float,
  _ parent: Int64, _ role: UInt32, _ text: UnsafePointer<CChar>?
)
@_silgen_name("test_scene_move")
func test_scene_move(_ id: UInt32, _ parent: Int64)
@_silgen_name("test_scene_set_rank")
func test_scene_set_rank(_ id: UInt32, _ table: UInt32)
@_silgen_name("test_scene_set_side")
func test_scene_set_side(_ id: UInt32, _ table: UInt32)
@_silgen_name("test_scene_set_paint")
func test_scene_set_paint(_ id: UInt32, _ table: UInt32, _ background: UInt32, _ patternTable: UInt32)
@_silgen_name("test_scene_commit_revision")
func test_scene_commit_revision(
  _ revision: UInt64, _ whole: UInt32, _ touched: UnsafePointer<UInt32>?, _ count: Int
)
@_silgen_name("test_scene_ack_calls")
func test_scene_ack_calls() -> UInt32
@_silgen_name("test_scene_last_ack_revision")
func test_scene_last_ack_revision() -> UInt64

func check(_ cond: Bool, _ msg: String) {
  if !cond {
    fputs("FAIL: \(msg)\n", stderr)
    exit(2)
  }
}

func setNode(
  _ id: UInt32, gen: UInt32 = 1, kind: SceneKind, flags: UInt32 = 0,
  frame: CGRect, parent: Int64, role: SceneRole = .none, text: String? = nil
) {
  if let text {
    text.withCString { cstr in
      test_scene_set_node(
        id, gen, kind.rawValue, flags,
        Float(frame.minX), Float(frame.minY), Float(frame.width), Float(frame.height),
        parent, role.rawValue, cstr
      )
    }
  } else {
    test_scene_set_node(
      id, gen, kind.rawValue, flags,
      Float(frame.minX), Float(frame.minY), Float(frame.width), Float(frame.height),
      parent, role.rawValue, nil
    )
  }
}

func rowRasterNeedsImageView(_ view: SessionView, _ snapshot: Snapshot, _ id: UInt32) -> Bool {
  id == 6
}

func rowRasterPendingAsset(
  _ view: SessionView, _ scene: Snapshot, _ id: UInt32, _ generation: UInt32, _ rect: CGRect,
  _ scale: CGFloat
) -> RowRasterPendingAsset? {
  guard scene.node(id)?.kind == imageKind else { return nil }
  (view.views[2] as? TestScroll)?.reads += 1
  let name = scene.text(id)
  let local = name.hasPrefix("assets/") || name.hasPrefix("app:/")
  return RowRasterPendingAsset(nodeId: id, nodeGeneration: generation,
    kind: local ? 1 : 0, name: name, pixels: rect.size, fit: 3,
    scale: scale, mode: .aspectFill, cornerRadius: 0)
}

func rowRasterWarmAsset(
  _ view: SessionView, _ asset: RowRasterPendingAsset, onScreen: Bool,
  _ done: @escaping (RowRasterReply) -> Void
) -> (NSString, UUID)? {
  (view.views[2] as! TestScroll).requests.append((asset.name, done))
  return (asset.name as NSString, UUID())
}

func rowRasterCancelAsset(_ view: SessionView, _ key: NSString, _ ticket: UUID) {
  (view.views[2] as! TestScroll).cancelled.append(key as String)
}

func rowRasterBackedOff(_ view: SessionView, _ asset: RowRasterPendingAsset) -> Bool {
  (view.views[2] as! TestScroll).backedOff == asset.name
}

func rowRasterReportNaturalSize(_ view: SessionView, _ asset: RowRasterPendingAsset, _ size: CGSize) {
  (view.views[2] as! TestScroll).sizes.append(asset.name)
}

func rowRasterReportFailure(_ view: SessionView, _ asset: RowRasterPendingAsset, _ error: Error) {
  (view.views[2] as! TestScroll).failures += 1
}

func collectRasterHostViews(in root: UIView) -> [RasterRowHostView] {
  var result: [RasterRowHostView] = []
  func walk(_ v: UIView) {
    if let r = v as? RasterRowHostView, !r.isHidden { result.append(r) }
    for child in v.subviews { walk(child) }
  }
  walk(root)
  return result
}

// The list contains a pressable, so select the flat presenter's caption filter.
func hasButtonCaptions(_: Snapshot) -> Bool { true }

@main
struct RowRasterHostSimTests {
  enum Change { case swap, whole, restore }

  @MainActor
  static func checkRestoration(_ window: UIWindow, _ change: Change) {
    test_scene_reset(SceneArray.children.rawValue)
    let view = SessionView(frame: window.bounds, identity: 1, openAtCreation: false)
    view.session = exact_session_create(nil, 0, 1, 390, 844, 17, measureText, nil)
    window.addSubview(view)
    defer { view.dispose() }
    setNode(1, kind: .box, frame: view.bounds, parent: -1)
    let animations = UIView.areAnimationsEnabled
    UIView.setAnimationsEnabled(false)
    defer { UIView.setAnimationsEnabled(animations) }
    let scene = view.snapshot!
    let host = RowRasterHost.ensure(on: view)
    func pane(_ id: UInt32) -> UIScrollView {
      let scroll = PlatformScroll(frame: CGRect(x: 0, y: 0, width: 300, height: 100))
      #if APPEARANCE
        scroll.host = view
        if #available(iOS 26, *) {
          scroll.topEdgeEffect.style = .soft
          scroll.topEdgeEffect.isHidden = false
        }
      #endif
      setNode(id, kind: .scroll, flags: SceneFlag.scrolls, frame: scroll.frame, parent: 1)
      scroll.contentInsetAdjustmentBehavior = .never
      scroll.tag = Int(id)
      scroll.contentSize.height = 2000
      view.views[id] = scroll
      view.addSubview(scroll)
      return scroll
    }
    let first = pane(3), second = pane(4)
    let row = CGRect(x: 0, y: 240, width: 300, height: 60)
    let button = CGRect(x: 10, y: 10, width: 100, height: 30)
    func nativeButton(_ id: UInt32, parent: Int64 = 3) {
      setNode(id, kind: .pressable, flags: SceneFlag.pressable,
        frame: CGRect(x: 0, y: 240, width: id == 29 ? 80 : 40, height: 60), parent: parent)
      test_scene_set_side(id, SceneTable.gesture.rawValue)
      view.update(id)
      view.mount(id, ordering: false)
    }
    nativeButton(29)
    setNode(22, kind: .box, frame: row, parent: 3)
    setNode(23, kind: .text, frame: button, parent: 22, text: "Moved")
    for id: UInt32 in [24, 25, 26] {
      let flags = SceneFlag.pressable | (id == 26 ? SceneFlag.disabled : 0)
      setNode(id, kind: .pressable, flags: flags, frame: button, parent: 22)
    }
    #if APPEARANCE
      if change != .whole {
        test_scene_set_rank(25, SceneTable.paintorder.rawValue)
        view.paintOrderNodes.insert(25)
      }
      nativeButton(32)
    #else
      setNode(31, kind: .box, frame: view.bounds, parent: 3)
      view.update(31)
      nativeButton(32, parent: 31)
    #endif
    func prepare(_ ids: Set<UInt32>, moved: [UInt32] = []) -> Set<UInt32> {
      var touched = ids, gates = ids
      var geometry = moved, replaced = [UInt32](), reordered = [UInt32](), moves = moved
      RowRasterHost.prepareApply(view, snapshot: scene, touched: &touched, gates: &gates,
        geometry: &geometry, replaced: &replaced, reordered: &reordered, moved: &moves, removed: [])
      check(gates == touched, "restored controls need input gates")
      return touched
    }
    // Stay in this turn so no worker can fill a missing row.
    check(prepare([22]).isEmpty && host.activeTiles[22] == nil, "expected deferred row")
    #if APPEARANCE
      let edge = CALayer()
      if #available(iOS 26, *) {
        _ = view.preparePaintOrder(scene, changed: nil)
        check(view.applyPaintOrder(29, scene) == 0, "a deferred child lowered a visible control")
        if change != .restore {
          test_scene_set_rank(32, SceneTable.paintorder.rawValue)
          view.paintOrderNodes.insert(32)
          _ = view.preparePaintOrder(scene, changed: [3])
          view.applyPaintOrder(29, scene)
        }
        first.layer.insertSublayer(edge, at: 0)
      }
    #endif
    first.contentOffset.y = 1500
    _ = prepare([])
    first.contentOffset = .zero
    first.frame.size.height = 320
    check(first.contentOffset == .zero, "growing the viewport changed its origin")
    RowRasterHost.finishApply(view, snapshot: scene)
    check(host.activeTiles[22]?.view.superview === first, "viewport growth left a blank row")

    #if APPEARANCE
      if #available(iOS 26, *) {
        let tile = host.activeTiles[22]!.view
        let layers = first.layer.sublayers!
        _ = view.preparePaintOrder(scene, changed: [3])
        let depth: CGFloat = change == .restore ? 0 : -1
        check(view.applyPaintOrder(29, scene) == depth && tile.layer.zPosition == depth,
          "a tile must share the depth of its unpositioned sibling")
        check(layers.firstIndex(of: tile.layer)! < layers.firstIndex(of: edge)!
          && layers.firstIndex(of: view.views[32]!.layer)! < layers.firstIndex(of: edge)!,
          "row content covered the soft edge")
      }
    #endif
    first.frame.size.height = 255
    check(first.hitTest(CGPoint(x: 60, y: 260), with: nil) == nil, "hit outside the viewport")
    first.frame.size.height = 320
    let point = CGPoint(x: 30, y: 260)
    check(view.views[32] != nil && first.hitTest(point, with: nil) === view.views[32],
      "a tile covered the following native control")
    check(first.hitTest(CGPoint(x: 60, y: 260), with: nil) === host.activeTiles[22]?.view,
      "the preceding control covered the tile")

    if change != .restore {
      #if APPEARANCE
        test_scene_set_rank(32, 0)
        if change == .whole {
          let tile = host.activeTiles[22]!.view
          setNode(3, kind: .scroll, flags: SceneFlag.scrolls, frame: first.frame, parent: 1)
          let ids = scene.all
          test_scene_commit_revision(1, 1, ids, ids.count)
          view.take()
          check(host.activeTiles[22]?.view === tile && tile.layer.zPosition == 0
            && first.hitTest(CGPoint(x: 60, y: 260), with: nil) === tile,
            "a whole snapshot left a retained tile behind its predecessor")
          return
        }
        view.paintOrderNodes.remove(32)
      #endif
      // A side-table change can replace the view during update, after raster preparation.
      let old = UIButton(frame: view.views[32]!.frame)
      old.tag = 32
      view.views[32]?.removeFromSuperview()
      first.addSubview(old)
      view.views[32] = old
      test_scene_commit_revision(1, 0, [32], 1)
      view.take()
      check(view.views[32] is PlatformControl && view.views[32] !== old
        && host.activeTiles[22]?.view.layer.zPosition == 0
        && first.hitTest(point, with: nil) === view.views[32],
        "the tile intercepted a tap on the replacement control")
      return
    }

    #if APPEARANCE
      first.layer.insertSublayer(edge, at: 0)
    #endif
    test_scene_set_side(23, SceneTable.href.rawValue)
    view.overrideUserInterfaceStyle =
      view.traitCollection.userInterfaceStyle == .dark ? .light : .dark
    if #available(iOS 17, *) { view.updateTraitsIfNeeded() }
    RowRasterHost.refreshTraits(view)
    #if APPEARANCE
      check(first.subviews.map(\.tag).filter { (22...32).contains($0) } == [29, 22, 32]
        && view.views[22]?.layer.zPosition == 0 && view.views[25]?.superview === view.views[22],
        "the restored child's rank escaped the row")
      check(view.views[25]?.layer.zPosition == 1, "lost the child's rank inside the row")
      if #available(iOS 26, *) {
        let layers = first.layer.sublayers!
        check(layers.firstIndex(of: view.views[22]!.layer)! < layers.firstIndex(of: edge)!,
          "the restored native row covered the soft edge")
      }
      test_scene_set_rank(25, 0)
      view.paintOrderNodes.remove(25)
    #else
      check(first.subviews.map(\.tag).filter { (23...32).contains($0) } == [29, 23, 24, 25, 26, 32],
        "native fallback must keep the controls between their neighbors")
    #endif
    check(view.views[25] != nil && first.hitTest(CGPoint(x: 60, y: 260), with: nil) === view.views[25],
      "the disabled sibling intercepted a restored control")
    test_scene_set_side(23, 0)
    check(prepare([23]).isEmpty && host.activeTiles[22] != nil, "the row must tile again")

    #if APPEARANCE
      applyBoxEdges(second, 8)
      nativeButton(36, parent: 4)
    #endif
    setNode(27, kind: .box, frame: row.offsetBy(dx: 0, dy: 400), parent: 3)
    setNode(28, kind: .text, frame: button, parent: 27, text: "Deferred")
    check(prepare([27]).isEmpty && host.activeTiles[27] == nil, "second row should wait")
    test_scene_move(27, 4)
    check(prepare([], moved: [27]).isEmpty, "a move between panes mounted native views")
    first.contentOffset.y = 600
    RowRasterHost.materializeApproachingRows(view, scroll: first)
    check(host.activeTiles[27] == nil, "the old pane claimed a moved row")
    #if APPEARANCE
      nativeButton(37, parent: 4)
    #endif
    second.contentOffset.y = 600
    RowRasterHost.materializeApproachingRows(view, scroll: second)
    #if APPEARANCE
      let target = boxEdgeContent(second)
      let tile = host.activeTiles[27]!.view
      check(target.subviews.filter { $0 === tile || $0.tag == 36 || $0.tag == 37 }
          == [view.views[36]!, tile, view.views[37]!], "tile order inside a wrapped scroll view")
      test_scene_set_side(28, SceneTable.href.rawValue)
      view.overrideUserInterfaceStyle = .unspecified
      if #available(iOS 17, *) { view.updateTraitsIfNeeded() }
      RowRasterHost.refreshTraits(view)
      check(target.subviews.map(\.tag).filter { [36, 27, 37].contains($0) } == [36, 27, 37],
        "fallback ignored the scroll view's content container")
      test_scene_move(37, 1)
      view.remove(37)
      test_scene_set_side(28, 0)
      check(prepare([27]).isEmpty, "the moved row must tile again")
    #else
      check(host.activeTiles[27]?.view.superview === second, "the new pane lost its row")
    #endif
    test_scene_move(27, 1)
    check(prepare([], moved: [27]) == [27, 28] && host.activeTiles[27] == nil,
      "a row leaving its scroll view must restore its label")

    setNode(33, kind: .box, frame: row, parent: 4)
    setNode(34, kind: .text, frame: button, parent: 33, text: "Unchanged")
    setNode(35, kind: .text, frame: button, parent: 33, text: "Promoted")
    check(prepare([33]).isEmpty && host.activeTiles[33] == nil, "expected offscreen siblings")
    test_scene_move(35, -1)
    check(prepare([33]) == [35], "retiled siblings must leave the promoted label native")
    test_scene_move(33, 1)
    check(prepare([], moved: [33]) == [33, 34], "lost a child of a deferred row")

    let shelf = host.shelf
    let resting = shelf.maxBytes / 4
    let filler = RowRasterKey(contentDigest: 0, envEpoch: shelf.envEpoch,
      widthPx: 4, heightPx: Int32(resting / 16 + 1))
    shelf.storeRendered(key: filler, image: host.activeTiles[22]!.view.layer.contents as! CGImage)
    check(shelf.residentBytes > resting, "expected a shelf above its resting budget")
    RowRasterHost.setScrollerActive(view, scrollId: 3, active: true)
    setNode(3, kind: .box, frame: view.bounds, parent: 1)
    test_scene_commit_revision(1, 0, [3], 1)
    view.take()
    check(host.activeTiles[22] == nil && (view.views[23] as? UILabel)?.text == "Moved",
      "removing only the scroll flag lost the unchanged label")
    check(!shelf.isScrolling && shelf.residentBytes <= resting,
      "losing the last scroll owner must return the shelf to its resting budget")
    guard let top = view.views[25], let parent = top.superview else {
      return check(false, "missing restored control")
    }
    check(parent.subviews.map(\.tag).filter { (23...26).contains($0) } == [23, 24, 25, 26],
      "the restored children lost their sibling order")
    check((view.views[26] as? UIControl)?.isEnabled == false
      && view.views[26]?.isUserInteractionEnabled == false, "disabled control accepted input")
    check(parent.hitTest(top.center, with: nil) === top, "the wrong sibling intercepted the tap")
  }

  @MainActor
  static func checkPhotoReplacements(_ view: SessionView, _ image: CGImage) {
    let host = RowRasterHost.ensure(on: view)
    let scene = view.snapshot!
    let scroll = TestScroll(frame: view.bounds)
    scroll.tag = 2
    let saved = view.views[2]
    view.views[2] = scroll
    defer { view.views[2] = saved }
    func reply(_ name: String, _ result: RowRasterReply) {
      guard let request = scroll.requests.last(where: { $0.name == name }) else {
        return check(false, "no request for \(name)")
      }
      request.reply(result)
    }
    func mount(_ id: UInt32) -> RowRasterHost.CapturedRow {
      let row = host.captureRowIfEligible(rowId: id, rowNode: scene.node(id)!, view: view,
        snapshot: scene, scale: host.currentScale(view))!
      host.installTile(row, image, view, scene)
      return row
    }

    let box = CGRect(x: 0, y: 0, width: 120, height: 80)
    setNode(14, kind: .box, frame: box, parent: 2)
    test_scene_set_paint(14, SceneTable.paint.rawValue, 0x010203ff, 0)
    test_scene_set_node(15, 1, imageKind, 0, 0, 0, 80, 80, 14, 0, "old")
    test_scene_set_node(16, 1, imageKind, 0, 80, 0, 40, 40, 14, 0, "assets/missing")
    _ = mount(14)
    let sibling = host.warmingAssets[14]?[16]
    test_scene_set_node(15, 1, imageKind, 0, 0, 0, 80, 80, 14, 0, "new")
    let pair = mount(14)
    check(sibling != nil && host.warmingAssets[14]?[16] === sibling &&
      scroll.cancelled == ["old"] && scroll.requests.count == 3,
      "replacing one photo cancelled or restarted its sibling")

    reply("assets/missing", .failure(URLError(.fileDoesNotExist)))
    host.scheduleAssetWarm(pair, view: view)
    check(host.outcomes[16]?.retryAfter == .infinity && scroll.requests.count == 3,
      "a missing local image did not wait for a new request")
    scroll.backedOff = "new"
    reply("new", .failure(URLError(.timedOut)))
    host.scheduleAssetWarm(pair, view: view)
    check(scroll.requests.count == 3, "the row retried during transport backoff")
    scroll.backedOff = nil
    host.scheduleAssetWarm(pair, view: view)
    check(scroll.requests.count == 4 && host.warmingAssets[14]?[15] != nil,
      "the row did not resume when transport backoff ended")

    setNode(17, kind: .box, frame: box.offsetBy(dx: 0, dy: 80), parent: 2)
    test_scene_set_paint(17, SceneTable.paint.rawValue, 0x010203ff, 0)
    test_scene_set_node(18, 1, imageKind, 0, 0, 0, 60, 60, 17, 0, "other")
    let other = mount(17)
    // Charge the remaining bytes with one pinned key without allocating a screen-sized image.
    let shelf = host.shelf
    shelf.trimUnpinnedForRefill(neededBytes: shelf.maxBytes)
    let filler = RowRasterKey(contentDigest: 0, envEpoch: shelf.envEpoch,
      widthPx: 4, heightPx: Int32((shelf.maxBytes - shelf.totalChargedBytes) / 16))
    shelf.storeRendered(key: filler, image: image)
    shelf.pin(filler)
    check(shelf.maxBytes - shelf.totalChargedBytes < 16, "the shelf has room for another tile")
    let ready = RowRasterReply.success((image, box.size))
    reply("new", ready)
    reply("other", ready)
    check(host.uncachedRedraw && host.deferredAssetRepaints[14] == nil &&
      host.deferredAssetRepaints[17] != nil && host.activeTiles[17]?.key == other.snapshot.key,
      "a full shelf must allow exactly one visible replacement")
    func waitForRedraw() {
      let deadline = Date().addingTimeInterval(10)
      while host.uncachedRedraw {
        check(Date() < deadline, "a visible replacement did not finish")
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    waitForRedraw()
    for (row, node) in [(UInt32(14), UInt32(15)), (17, 18)] {
      let tile = host.activeTiles[row]!
      check(tile.decodedImages[node]?.image === image && shelf.cachedImage(for: tile.key) == nil,
        "row \(row) did not replace its placeholder outside the full shelf")
    }
    test_scene_set_node(16, 1, imageKind, 0, 80, 0, 40, 40, 14, 0, "assets/found")
    _ = mount(14)
    check(scroll.requests.count == 6 && host.warmingAssets[14]?[16] != nil,
      "the previous local failure blocked a new source")
    reply("assets/found", .failure(URLError(.cancelled)))

    test_scene_set_node(16, 1, imageKind, 0, 80, 0, 40, 40, 14, 0, "app:/tmp/photo.png")
    let file = mount(14)
    reply("app:/tmp/photo.png", .failure(URLError(.fileDoesNotExist)))
    host.scheduleAssetWarm(file, view: view)
    check(host.warmingAssets[14]?[16] != nil, "a failed read blocked a new file at the same path")
    reply("app:/tmp/photo.png", ready)

    // Another row can publish a shared tile while the file occupies the redraw slot.
    test_scene_set_node(18, 1, imageKind, 0, 0, 0, 60, 60, 17, 0, "shared")
    _ = mount(17)
    reply("shared", ready)
    guard case .raster(let key) = host.deferredAssetRepaints[17]?.wait else {
      return check(false, "expected a second row waiting for a tile")
    }
    shelf.unpin(filler)
    shelf.storeRendered(key: key, image: image)
    host.flushDeferredAssetRepaints(view: view)
    check(host.uncachedRedraw && host.activeTiles[17]?.key == key,
      "a cached tile waited for an unrelated redraw")
    waitForRedraw()
    check(host.activeTiles[14]?.decodedImages.count == 2, "loading an app file lost a sibling")
  }

  @MainActor
  static func main() {
    test_scene_reset(SceneArray.children.rawValue)

    // Root (1) -> Scrolling List (2, flags = SceneFlag.scrolls) -> 5 rows:
    //   Row 10: eligible static box + text (11)
    //   Row 20: eligible pressable card box + text (21)
    //   Row 30: disqualified editable text (31, SceneFlag.editable)
    //   Row 40: disqualified by SceneTable.href on child (41)
    //   Row 50: disqualified by SceneTable.gesture on child (51)
    //   Row 60: eligible box painted in a literal pair + text (61)
    //   Row 62: disqualified by the same pair marked as the accent + text (63)
    //   Row 52: disqualified text (53) that takes a context click
    setNode(1, kind: .box, frame: CGRect(x: 0, y: 0, width: 390, height: 844), parent: -1)
    setNode(
      2, kind: .box, flags: SceneFlag.scrolls | SceneFlag.scrollChanges | SceneFlag.scrollCompletion,
      frame: CGRect(x: 0, y: 0, width: 390, height: 844), parent: 1
    )

    setNode(10, kind: .box, frame: CGRect(x: 0, y: 0, width: 390, height: 72),
      parent: 2, role: .listitem)
    setNode(
      11, kind: .text, frame: CGRect(x: 16, y: 20, width: 358, height: 24),
      parent: 10, role: .text, text: "Static Row Title"
    )

    setNode(
      20, kind: .pressable, flags: SceneFlag.pressable | SceneFlag.focusable,
      frame: CGRect(x: 0, y: 72, width: 390, height: 72), parent: 2,
      role: .button, text: "Pressable Card"
    )
    setNode(
      21, kind: .text, frame: CGRect(x: 16, y: 92, width: 358, height: 24),
      parent: 20, role: .text, text: "Pressable Card"
    )

    setNode(30, kind: .box, frame: CGRect(x: 0, y: 144, width: 390, height: 72), parent: 2)
    setNode(
      31, kind: .text, flags: SceneFlag.editable,
      frame: CGRect(x: 16, y: 164, width: 358, height: 24),
      parent: 30, role: .text, text: "Editable Field"
    )

    setNode(40, kind: .box, frame: CGRect(x: 0, y: 216, width: 390, height: 72), parent: 2)
    setNode(
      41, kind: .text, frame: CGRect(x: 16, y: 236, width: 358, height: 24),
      parent: 40, role: .text, text: "Link Row"
    )
    test_scene_set_side(41, SceneTable.href.rawValue)

    setNode(50, kind: .box, frame: CGRect(x: 0, y: 288, width: 390, height: 72), parent: 2)
    setNode(
      51, kind: .text, frame: CGRect(x: 16, y: 308, width: 358, height: 24),
      parent: 50, role: .text, text: "Swipe Row"
    )
    test_scene_set_side(51, SceneTable.gesture.rawValue)

    setNode(60, kind: .box, frame: CGRect(x: 0, y: 360, width: 390, height: 72), parent: 2)
    setNode(
      61, kind: .text, frame: CGRect(x: 16, y: 380, width: 358, height: 24),
      parent: 60, role: .text, text: "Literal Fill"
    )
    test_scene_set_paint(60, SceneTable.paint.rawValue, 0x0088ffff, 0)

    setNode(62, kind: .box, frame: CGRect(x: 0, y: 432, width: 390, height: 72), parent: 2)
    setNode(
      63, kind: .text, frame: CGRect(x: 16, y: 452, width: 358, height: 24),
      parent: 62, role: .text, text: "Accent Fill"
    )
    test_scene_set_paint(62, SceneTable.paint.rawValue, 0x0088ffff, SceneTable.borderpattern.rawValue)

    setNode(52, kind: .box, frame: CGRect(x: 0, y: 504, width: 390, height: 72), parent: 2)
    setNode(
      53, kind: .text, flags: SceneFlag.nativeContextMenu,
      frame: CGRect(x: 16, y: 524, width: 358, height: 24),
      parent: 52, role: .text, text: "Context Row"
    )

    setNode(3, kind: .box, flags: SceneFlag.scrolls | SceneFlag.scrollChanges, frame: .zero, parent: 1)
    setNode(4, kind: .box, flags: SceneFlag.scrolls, frame: .zero, parent: 1)
    let allNodes: [UInt32] = [1, 2, 10, 11, 20, 21, 30, 31, 40, 41, 50, 51, 60, 61, 62, 63, 52, 53, 3, 4]
    allNodes.withUnsafeBufferPointer { ptr in
      test_scene_commit_revision(1, 1, ptr.baseAddress, ptr.count)
    }

    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let view = SessionView(frame: window.bounds, identity: 1, openAtCreation: false)
    view.session = exact_session_create(nil, 0, 1, 390, 844, 17, measureText, nil)
    window.addSubview(view)
    view.take()

    // Immediately after Revision 1 apply (before frame-commit acknowledgement & before async raster):
    // all rows have complete native projections!
    check(view.views[11] is UILabel, "row 10 text must be native before async raster finishes")
    check(view.views[21] is UILabel, "row 20 text must be native before async raster finishes")
    check(view.views[31] is UILabel, "row 30 editable text must be native")

    func waitForTiles(_ revision: UInt64) {
      let deadline = Date().addingTimeInterval(10)
      while test_scene_last_ack_revision() != revision || collectRasterHostViews(in: view).count != 3 {
        check(Date() < deadline, "waiting for three tiles and acknowledgement of revision \(revision)")
        _ = RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    waitForTiles(1)
    check(test_scene_ack_calls() == 1 && test_scene_last_ack_revision() == 1, "revision 1 must ack, got calls=\(test_scene_ack_calls()) rev=\(test_scene_last_ack_revision())")

    // A literal paint can rasterize. The sparse accent row requires a live view.
    let tiles = collectRasterHostViews(in: view)
    check(tiles.count == 3, "expected exactly 3 rasterized rows (10, 20 & 60), got \(tiles.count)")
    check(view.views[60] == nil && view.views[61] == nil, "literal painted row 60 must rasterize")
    check(view.views[63] is UILabel, "accent row 62 must stay native to follow UIKit's tint")
    check(view.views[10] == nil && view.views[11] == nil, "row 10 native views must be removed after tile install")
    check(view.views[20] == nil && view.views[21] == nil, "row 20 native views must be removed after tile install")
    check(view.views[31] is UILabel, "disqualified editable row 30 MUST stay native")
    check(view.views[53] is UILabel, "row 52 with a context click must stay native")
    check(view.views[41] is UILabel, "disqualified side-table row 40 MUST stay native")
    check(view.views[51] is UILabel, "disqualified side-table row 50 MUST stay native")

    // 2. Non-interactive static tile vs interactive pressable card tile.
    let staticTile = tiles.first { abs($0.frame.minY - 0) < 1 }
    let pressableTile = tiles.first { abs($0.frame.minY - 72) < 1 }
    check(staticTile != nil && pressableTile != nil, "expected tiles at y=0 and y=72")
    check(staticTile!.layer.contents != nil, "static tile must have CGImage contents")
    check(!staticTile!.isUserInteractionEnabled, "static tile MUST be non-interactive (touches pass to UIScrollView)")
    check(!staticTile!.point(inside: CGPoint(x: 20, y: 20), with: nil), "static tile point(inside:) must return false")
    check(pressableTile!.layer.contents != nil, "pressable tile must have CGImage contents")
    check(pressableTile!.isUserInteractionEnabled, "pressable card tile must accept taps on committed hit rects")
    check(pressableTile!.point(inside: CGPoint(x: 20, y: 20), with: nil), "pressable tile must hit inside card bounds")

    func tileStops() -> [UIAccessibilityElement] {
      (view.accessibilityElements ?? []).compactMap { $0 as? UIAccessibilityElement }
        .filter { $0.isAccessibilityElement }
    }
    // UIKit can release the array before it queries an element.
    weak var previous: UIAccessibilityElement?
    autoreleasepool {
      previous = tileStops().first
    }
    check(previous != nil, "the tiled row must retain its text element between accessibility reads")
    let stops = tileStops()
    check(stops.map { $0.accessibilityLabel } == ["Static Row Title", "Pressable Card", "Literal Fill"],
      "the tiled list must expose the text and button once each without an empty row stop")
    check(stops.map { $0.accessibilityIdentifier } == ["11", "20", "61"],
      "the button must speak its own caption after the static text")
    check(previous === stops.first, "a second read must return the same text element")
    let automation = view.accessibleContent(nil, forAutomation: true)
    check(automation.contains { ($0 as? UIAccessibilityElement)?.accessibilityIdentifier == "21" },
      "automation must still expose the button's text node")

    // Start a literal tile offscreen, then restore its accent row in the same
    // main-thread turn, before the worker can install the tile.
    let saved = view.views[2]
    let scroll = TestScroll(frame: window.bounds)
    scroll.contentSize = CGSize(width: 390, height: 3000)
    scroll.tag = 2
    view.views[2] = scroll
    scroll.contentOffset.y = 1200
    test_scene_set_paint(62, SceneTable.paint.rawValue, 0x0088ffff, 0)
    var touched: Set<UInt32> = [62], gates = Set<UInt32>()
    var geometry = [UInt32](), replaced = [UInt32](), reordered = [UInt32](), moved = [UInt32]()
    RowRasterHost.prepareApply(view, snapshot: view.snapshot!, touched: &touched, gates: &gates,
      geometry: &geometry, replaced: &replaced, reordered: &reordered, moved: &moved, removed: [])
    check(touched.isEmpty && view.views[63] == nil && collectRasterHostViews(in: view).count == 3,
      "the offscreen literal row must await its tile")
    view.views[2] = saved
    scroll.contentOffset.y = 0
    test_scene_set_paint(62, SceneTable.paint.rawValue, 0x0088ffff, SceneTable.borderpattern.rawValue)

    // 4. Synchronous stale-tile native restore BEFORE revision acknowledgement when Row 10 mutates!
    setNode(
      11, gen: 1, kind: .text, frame: CGRect(x: 16, y: 20, width: 358, height: 24),
      parent: 10, role: .text, text: "Updated Row Title"
    )
    let touchedRev2: [UInt32] = [11, 62]
    touchedRev2.withUnsafeBufferPointer { ptr in
      test_scene_commit_revision(2, 0, ptr.baseAddress, ptr.count)
    }
    view.take()

    // IMMEDIATELY upon view.take() returning — BEFORE frame-commit acknowledgement (ack_calls still 1)!
    // Row 10 MUST be restored natively with zero blank frame!
    check(test_scene_ack_calls() == 1, "stale native restore must happen strictly BEFORE revision 2 acknowledgement")
    check((view.views[63] as? UILabel)?.text == "Accent Fill",
      "switching a pending row to the accent must restore its unchanged label")
    let restoredLabel = view.views[11] as? UILabel
    check(restoredLabel != nil, "mutated tiled row MUST synchronously restore native UILabel before acknowledgement")
    check(restoredLabel?.text == "Updated Row Title", "restored UILabel must show updated text, got \(String(describing: restoredLabel?.text))")
    let tilesImmediate = collectRasterHostViews(in: view)
    check(tilesImmediate.count == 2, "stale row 10 tile must be retired synchronously while untouched rows 20 & 60 stay tiled; got \(tilesImmediate.count)")

    waitForTiles(2)
    check(test_scene_ack_calls() == 2 && test_scene_last_ack_revision() == 2, "revision 2 must ack")
    let tilesAfterReRaster = collectRasterHostViews(in: view)
    check(tilesAfterReRaster.count == 3, "updated row 10 must re-rasterize off-main")
    let updated = tileStops().first
    check(updated === stops[0] && updated?.accessibilityLabel == "Updated Row Title",
      "repainting the same generation must refresh its label and preserve its element")
    setNode(11, gen: 2, kind: .text, frame: CGRect(x: 16, y: 20, width: 358, height: 24),
      parent: 10, role: .text, text: "Next Row Title")
    let replacement = tileStops().first
    check(replacement !== stops[0] && replacement?.accessibilityLabel == "Next Row Title",
      "a new generation must get a new accessibility element")

    view.views[2] = scroll
    let before = test_scroll_ends()
    func move(_ y: CGFloat) {
      scroll.contentOffset.y = y
      view.scrollViewDidScroll(scroll)
      view.flushReports()
    }
    view.reports.retire(2)
    scroll.contentInset.top = 40
    move(0)
    check(test_scroll_ends() == before && test_scroll_offset() == 40,
      "raw zero lies 40 points from the adjusted start without completing a jump")
    view.reports.applying = true
    move(-40)
    view.reports.applying = false
    let topEnds = test_scroll_ends()
    scroll.contentInset.top = 65
    move(-65)
    check(test_scroll_offset() == 0 && test_scroll_ends() == topEnds,
      "preserving the adjusted origin must leave scrollTop at zero")
    view.reports.retire(2)
    scroll.contentInset.top = 0
    view.reports.applying = true
    move(30)
    view.reports.applying = false
    view.scrollViewWillBeginDragging(scroll)
    scroll.simulatedDrag = true
    move(220)
    check(test_scroll_offset() == 220, "scroll must not expose a projected offset")
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: true)
    view.flushReports()
    check(test_scroll_ends() == before, "layout and liftoff before deceleration cannot settle")
    view.scrollViewDidEndDecelerating(scroll)
    view.flushReports()
    view.scrollViewDidEndDecelerating(scroll)
    view.flushReports()
    check(test_scroll_ends() == before + 1, "one completion after momentum")
    view.scrollViewWillBeginDragging(scroll)
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    view.flushReports()
    check(test_scroll_ends() == before + 1, "no movement cannot settle")
    scroll.simulatedDrag = true
    move(310)
    view.scrollViewDidEndDecelerating(scroll)
    view.flushReports()
    check(test_scroll_ends() == before + 1, "a new drag interrupted deceleration")
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    view.flushReports()
    check(test_scroll_ends() == before + 2, "the new drag ended without momentum")
    move(400)
    check(test_scroll_ends() == before + 3, "one completion for a direct jump")
    scroll.requestedAnimation = true
    move(420)
    scroll.scrollRectToVisible(CGRect(x: 4, y: 430, width: 10, height: 20), animated: true)
    move(430)
    check(test_scroll_ends() == before + 3, "a visible reveal must not interrupt an animation")
    view.scrollViewDidEndScrollingAnimation(scroll)
    view.flushReports()
    check(test_scroll_ends() == before + 4, "an animation ends on the delegate callback")
    scroll.simulatedDrag = true
    move(500)
    view.resetRecycledScroll(2, scroll)
    scroll.simulatedDrag = false
    view.scrollViewDidEndDecelerating(scroll)
    view.flushReports()
    check(test_scroll_ends() == before + 4, "the replacement cannot inherit a completion")
    move(scroll.contentSize.height - scroll.bounds.height)
    let landed = test_scroll_ends()
    scroll.bounds.size.height += 100
    move(scroll.contentSize.height - scroll.bounds.height)
    check(test_scroll_ends() == landed, "clamping to a shorter range outside apply is not a jump")
    scroll.contentInset.top = 40
    view.scrollViewDidScroll(scroll)
    view.flushReports()
    check(test_scroll_ends() == landed, "inset adjustments outside apply cannot settle")
    scroll.contentSize.height += 500
    move(425)
    check(test_scroll_ends() == landed + 1, "a distinct jump after growth must finish")
    move(scroll.contentSize.height - scroll.bounds.height)
    view.scrollViewWillBeginDragging(scroll)
    scroll.simulatedDrag = true
    let held = test_scroll_ends()
    scroll.bounds.size.height += 80
    move(scroll.contentSize.height - scroll.bounds.height)
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    view.flushReports()
    let stationary = test_scroll_ends() == held

    let jumps = test_scroll_ends()
    scroll.contentOffset.y = 210
    view.scrollViewDidScroll(scroll)
    scroll.requestedAnimation = true
    move(250)
    let firstJump = test_scroll_ends() == jumps + 1 && test_resting_offset() == 250
    move(290)
    view.scrollViewDidEndScrollingAnimation(scroll)
    view.flushReports()
    let lastJump = test_scroll_ends() == jumps + 2 && test_resting_offset() == 330
    check(stationary && firstJump && lastJump,
      "resize while tracking: \(stationary), jump before animation: \(firstJump), animation end: \(lastJump)")
    let changes = TestScroll(frame: window.bounds)
    let prefetch = TestScroll(frame: window.bounds)
    let originals = (view.views[3], view.views[4])
    for (id, scroller) in [(3, changes), (4, prefetch)] {
      scroller.tag = id
      scroller.contentSize = scroll.contentSize
      view.views[UInt32(id)] = scroller
      view.scrollViewWillBeginDragging(scroller)
    }
    for initial in [UIScrollView(frame: window.bounds), TestScroll(frame: window.bounds)] {
      initial.tag = 4
      initial.contentSize = scroll.contentSize
      view.reports.retire(4)
      view.views[4] = initial
      view.recordMountedScrollOrigins([4])
      initial.contentOffset.y = CGFloat(mainAxis(initial).maximum)
      view.scrollViewDidScroll(initial)
      check(view.reports.pending[4]?.view === initial,
        "the first reach-only jump must stay pending until the scene can retire it")
    }
    view.reports.retire(4)
    view.views[4] = prefetch
    prefetch.bounds.size.height = 200
    prefetch.contentSize.height = 1280
    prefetch.contentOffset.y = 400
    prefetch.simulatedDrag = true
    view.scrollViewWillBeginDragging(prefetch)
    changes.simulatedDrag = true
    let start = test_changes()
    changes.contentOffset.y = 100
    view.scrollViewDidScroll(changes)
    let firstPending = test_changes() == start
    prefetch.listGesture = true
    prefetch.contentOffset.y = 550
    view.scrollViewDidScroll(prefetch)
    check(view.reports.pending[4]?.offset == 550,
      "a 150-point drag must not expire a deferred anchor in a 200-point viewport")
    prefetch.simulatedDrag = false
    prefetch.contentOffset.y = 400
    view.scrollViewDidScroll(prefetch)
    check(view.reports.pending[4]?.offset == 400, "the final drag sample must still be physical")
    prefetch.listGesture = false
    prefetch.requestedAnimation = true
    prefetch.contentOffset.y = 550
    view.scrollViewDidScroll(prefetch)
    check(view.reports.pending[4]?.offset == 720, "an animated prefetch lost its lead")
    prefetch.requestedAnimation = false
    prefetch.simulatedDrag = true
    prefetch.contentOffset.y = 400
    view.scrollViewDidScroll(prefetch)
    check(view.reports.pending[4]?.offset == 230, "an unrelated drag lost its lead")
    prefetch.simulatedDrag = false
    let stillPending = test_changes() == start
    scroll.contentOffset.y = 340
    view.scrollViewDidScroll(scroll)
    view.scrollViewWillBeginDragging(scroll)
    let separateJump = test_changes() == start && test_scroll_ends() == jumps + 3
    changes.contentOffset.y = 200
    view.scrollViewDidScroll(changes)
    view.flushReports()
    check(firstPending && stillPending && separateJump && test_changes() == start + 1 && test_latest() == 200,
      "expected one authored offset at 200 despite prefetch, got \(test_changes() - start)")
    view.reports.applying = true
    prefetch.contentOffset.y = 550
    view.scrollViewDidScroll(prefetch)
    view.reports.applying = false
    check(view.reports.pending[4]?.offset == 550,
      "a placement must queue its physical position until the host answers")
    view.flushReports()
    scroll.contentInset.top = 100
    move(64.0 / 3)
    let fractional = test_scroll_ends()
    scroll.contentInset.top = 0
    move(64.0 / 3)
    check(test_scroll_ends() == fractional, "removing an inset at a fractional origin cannot finish a scroll")
    // Step one physical pixel from the offset UIKit actually reached.
    move(scroll.contentOffset.y + 1 / window.traitCollection.displayScale)
    check(test_scroll_ends() == fractional + 1, "a fractional jump must still finish")
    scroll.simulatedTrack = true
    move(130)
    scroll.simulatedTrack = false
    let trackedJump = test_scroll_ends() == fractional + 2
    view.scrollViewWillBeginDragging(scroll)
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    view.flushReports()
    check(trackedJump && test_scroll_ends() == fractional + 2,
      "a jump under a resting touch must finish before another gesture")
    let prior = test_scroll_ends()
    view.scrollViewWillBeginDragging(scroll)
    scroll.simulatedDrag = true
    scroll.contentOffset.y = 120
    view.scrollViewDidScroll(scroll)
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    let lifted = test_scroll_ends() == prior + 1 && test_resting_offset() == 120
    move(200)
    check(lifted && test_scroll_ends() == prior + 2 && test_resting_offset() == 200,
      "a direct jump before the run-loop wait cannot replace the lift position")
    scroll.contentOffset.y = 245
    view.scrollViewDidScroll(scroll)
    move(265)
    check(test_scroll_ends() == prior + 3 && test_resting_offset() == 265,
      "consecutive direct jumps without an end callback coalesce to the last offset")
    changes.simulatedDrag = false
    view.scrollViewDidEndDragging(changes, willDecelerate: false)
    view.flushReports()
    let firstChange = test_changes()
    changes.contentOffset.y = 245
    view.scrollViewDidScroll(changes)
    view.scrollViewWillBeginDragging(scroll)
    scroll.simulatedDrag = true
    scroll.contentOffset.y = 365
    view.scrollViewDidScroll(scroll)
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    check(test_changes() == firstChange + 1 && test_latest() == 245,
      "a change-only jump cannot wait behind another scroller's take")
    move(0)
    let atTop = test_scroll_ends()
    scroll.scrollRectToVisible(CGRect(x: 0, y: -120, width: 10, height: 20), animated: true)
    move(90)
    check(test_scroll_ends() == atTop + 1 && test_resting_offset() == 90,
      "an unreachable reveal must not strand the next jump")
    let beforeTop = test_scroll_ends()
    check(view.scrollViewShouldScrollToTop(scroll), "allow the status bar gesture")
    move(310)
    view.scrollViewWillBeginDragging(scroll)
    scroll.simulatedDrag = true
    move(295)
    scroll.simulatedDrag = false
    view.scrollViewDidEndDragging(scroll, willDecelerate: false)
    move(320)
    check(test_scroll_ends() == beforeTop + 2 && test_resting_offset() == 320,
      "an interrupted scroll to top cannot keep later jumps active")
    view.reports.retire(2)
    scroll.bounds.size = CGSize(width: 320, height: 600)
    scroll.contentSize = CGSize(width: 500, height: 450)
    scroll.contentOffset = CGPoint(x: 100, y: 0)
    view.scrollViewDidScroll(scroll)
    view.flushReports()
    let horizontal = test_scroll_ends()
    scroll.bounds.size = CGSize(width: 600, height: 320)
    scroll.contentOffset = .zero
    view.scrollViewDidScroll(scroll)
    view.flushReports()
    check(test_scroll_ends() == horizontal, "axis change settled a stationary view")
    move(80)
    check(test_scroll_ends() == horizontal + 1 && test_resting_offset() == 80,
      "a jump on the new axis must complete")
    scroll.contentSize.height = 2000
    view.reports.retire(2)
    scroll.bounds.size = CGSize(width: 320, height: 400)
    scroll.contentSize = CGSize(width: 320, height: 200)
    scroll.contentInset.top = 40
    move(0)
    let short = test_scroll_ends()
    scroll.contentSize.height = 800
    move(0)
    check(test_scroll_ends() == short && test_scroll_offset() == 40,
      "range expansion at raw zero cannot finish a scroll")
    move(15)
    check(test_scroll_ends() == short + 1 && test_resting_offset() == 55,
      "a real jump after range expansion must finish")
    func jumpToInsetStart() -> Bool {
      let count = test_scroll_ends()
      move(-40)
      move(-40)
      return test_scroll_ends() == count + 1 && test_resting_offset() == 0
    }
    view.reports.retire(2)
    view.resetRecycledScroll(8, scroll)
    view.adoptRecycledViews([(2, scroll, nil)])
    let recycledJump = jumpToInsetStart()
    test_renew_scroll()
    view.resetRenewedViews([2])
    let renewedJump = jumpToInsetStart()
    check(recycledJump && renewedJump,
      "first jump to inset start after adoption \(recycledJump) and renewal \(renewedJump)")
    for start: CGFloat in [0, -40] {
      view.reports.retire(2)
      let fresh = TestScroll(frame: window.bounds)
      fresh.contentSize = CGSize(width: 390, height: 3000)
      fresh.contentInset.top = 40
      fresh.contentOffset.y = start
      fresh.tag = 2
      view.views[2] = fresh
      view.recordMountedScrollOrigins([2])
      let first = test_scroll_ends()
      fresh.contentOffset.y = -40 - start
      view.scrollViewDidScroll(fresh)
      view.flushReports()
      view.scrollViewDidScroll(fresh)
      view.flushReports()
      check(test_scroll_ends() == first + 1 && test_resting_offset() == Double(-start),
        "a first jump from raw \(start) must finish once")
    }
    view.reports.retire(2)
    view.views[2] = scroll
    view.recordMountedScrollOrigins([2])
    let lastFrame = test_scroll_ends()
    scroll.requestedAnimation = true
    move(100)
    scroll.requestedAnimation = false
    scroll.contentOffset.y = 120
    view.scrollViewDidScroll(scroll)
    view.scrollViewDidEndScrollingAnimation(scroll)
    let atRest = test_scroll_ends() == lastFrame + 1 && test_resting_offset() == 160
    move(180)
    check(atRest && test_scroll_ends() == lastFrame + 2 && test_resting_offset() == 220,
      "an inactive final frame must settle before a jump in the same turn")
    let retiredEnds = test_scroll_ends()
    scroll.contentOffset.y = 390
    view.scrollViewDidScroll(scroll)
    check(view.reports.pending[2]?.completed == true, "missing jump before replacement")
    test_scene_commit_revision(3, 0, nil, 0)
    view.reports.applying = true
    view.scrollViewDidScroll(scroll)
    view.reports.applying = false
    view.flushReports()
    check(test_scroll_ends() == retiredEnds, "layout cannot inherit a jump after revision change")
    changes.simulatedDrag = true
    changes.contentOffset.y = 280
    view.scrollViewDidScroll(changes)
    test_scene_commit_revision(4, 0, nil, 0)
    changes.contentOffset.y = 290
    view.flushReports()
    check(test_change_revision() == 4 && test_latest() == 290,
      "read the held view again after a new scene replaces the measured one")
    let delivered = test_changes()
    changes.contentOffset.y = 320
    view.scrollViewDidScroll(changes)
    setNode(3, gen: 2, kind: .box, flags: SceneFlag.scrolls | SceneFlag.scrollChanges, frame: .zero, parent: 1)
    test_scene_commit_revision(5, 0, nil, 0)
    view.flushReports()
    check(test_changes() == delivered, "a recycled view cannot inherit an active offset")
    (view.views[3], view.views[4]) = originals
    view.views[2] = saved

    // A new image policy can keep the node generation while invalidating the old pixels.
    let host = RowRasterHost.ensure(on: view)
    let scene = view.snapshot!
    let rect = CGRect(x: 0, y: 0, width: 80, height: 80)
    setNode(5, kind: .box, frame: rect, parent: 2)
    test_scene_set_node(6, 1, imageKind, 0, 0, 0, 80, 80, 5, 0, nil)
    let thumb = UIGraphicsImageRenderer(size: CGSize(width: 8, height: 8)).image { $0.fill(rect) }
    let policy = rowRasterPendingAsset(view, scene, 6, 1, rect, 1)!
    host.warmDecodedImages[5] = [6: (policy, thumb.cgImage!)]
    let captured = host.captureRowIfEligible(
      rowId: 5, rowNode: scene.node(5)!, view: view, snapshot: scene, scale: 1)
    check(captured == nil, "cache-only row reused a smaller bitmap after a resize")

    setNode(12, kind: .box, frame: rect, parent: 2)
    test_scene_set_paint(12, SceneTable.paint.rawValue, 0x010203ff, 0)
    func capturePhoto(_ name: String) -> RowRasterHost.CapturedRow {
      test_scene_set_node(13, 1, imageKind, 0, 0, 0, 80, 80, 12, 0, name)
      return host.captureRowIfEligible(rowId: 12, rowNode: scene.node(12)!, view: view,
        snapshot: scene, scale: host.currentScale(view))!
    }
    let first = capturePhoto("first")
    check(first.pendingAssets.first?.name == "first", "missing first request")
    host.warmDecodedImages[12] = [13: (first.pendingAssets[0], thumb.cgImage!)]
    let second = capturePhoto("second")
    check(second.pendingAssets.first?.name == "second" && second.decodedImages.isEmpty,
      "a new source inherited the previous bitmap at the same generation")

    view.views[2] = scroll
    scroll.contentSize.height = 2000
    func fling() {
      let now = CACurrentMediaTime()
      scroll.contentOffset.y = 200
      RowRasterHost.materializeApproachingRows(view, scroll: scroll, at: now - 0.004)
      scroll.contentOffset.y = 0
      RowRasterHost.materializeApproachingRows(view, scroll: scroll, at: now)
    }
    RowRasterHost.setScrollerActive(view, scrollId: 3, active: true)
    RowRasterHost.setScrollerActive(view, scrollId: 2, active: true)
    fling()
    host.installTile(second, thumb.cgImage!, view, scene)
    check(scroll.requests.isEmpty && host.deferredAssetRepaints[12] != nil, "fling lost a photo")
    RowRasterHost.setScrollerActive(view, scrollId: 2, active: false)
    check(scroll.requests.count == 1 && host.shelf.isScrolling, "another scroll blocked the photo")
    RowRasterHost.setScrollerActive(view, scrollId: 3, active: false)
    let failed = RowRasterReply.failure(URLError(.cannotDecodeContentData))
    let ready = RowRasterReply.success((thumb.cgImage!, rect.size))
    scroll.requests[0].reply(failed)
    host.scheduleAssetWarm(second, view: view)
    check(scroll.failures == 1 && scroll.requests.count == 1 && host.warmingAssets[12] == nil,
      "a failed decode held a slot or retried immediately")
    host.outcomes[13]?.retryAfter = 0
    host.scheduleAssetWarm(second, view: view)
    scroll.requests[0].reply(ready)
    check(scroll.requests.count == 2 && scroll.sizes.isEmpty, "a retired request reported a size")

    let third = capturePhoto("third")
    host.installTile(third, thumb.cgImage!, view, scene)
    scroll.requests[1].reply(failed)
    check(scroll.requests.count == 3 && scroll.failures == 1, "a replaced source reported failure")
    host.warmDecodedImages[12] = [13: (third.pendingAssets[0], thumb.cgImage!)]
    let shared = capturePhoto("third")
    host.warmDecodedImages[12] = nil
    guard case .admitted(let job) = host.shelf.reserve(node: 20, nodeGeneration: 1, key: shared.snapshot.key)
    else { return check(false, "another row could not reserve the shared tile") }
    scroll.requests[2].reply(ready)
    let reads = scroll.reads
    host.flushDeferredAssetRepaints(view: view, scroll: scroll)
    check(scroll.reads == reads && host.deferredAssetRepaints[12] != nil,
      "a visible row recaptured a shared tile still being rendered")
    scroll.contentOffset.y = rect.maxY + 10
    host.shelf.finishWorker(stamp: job, image: thumb.cgImage!, currentNodeGeneration: 1)
    host.flushDeferredAssetRepaints(view: view)
    check(host.activeTiles[12]?.key == shared.snapshot.key && scroll.sizes == ["third"],
      "the completed tile did not replace the placeholder in overscan")
    scroll.contentOffset.y = 0

    // Keep the second list’s last slow sample fresh through the first list’s stop callback.
    let slow = TestScroll(frame: scroll.frame)
    slow.tag = 3
    let priorScroll = view.views[3]
    view.views[3] = slow
    slow.contentSize.height = 2000
    let deadline = Date().addingTimeInterval(10)
    let sampleTime = CACurrentMediaTime() + deadline.timeIntervalSinceNow
    for (index, y) in [0, 12, 13, 14, 15, 16].enumerated() {
      slow.contentOffset.y = CGFloat(y)
      RowRasterHost.materializeApproachingRows(view, scroll: slow,
        at: sampleTime + 0.02 * Double(index))
    }
    let crawl = host.currentScrollVelocity(3)
    check(crawl > 0 && crawl < 100, "expected a slow programmatic scroll")
    fling()
    host.installTile(capturePhoto("fourth"), thumb.cgImage!, view, scene)
    check(host.outcomes[13] == nil && scroll.requests.count == 3, "replacement kept an old size")
    while scroll.requests.count == 3 {
      check(Date() < deadline, "programmatic scrolling stranded a visible photo")
      _ = RunLoop.main.run(mode: .default, before: deadline)
    }
    check(host.currentScrollVelocity(3) == crawl, "a slow scroll settled while still moving")
    RowRasterHost.setScrollerActive(view, scrollId: 3, active: false)
    view.views[3] = priorScroll
    setNode(12, kind: .box, frame: rect, parent: 3)
    scroll.requests[3].reply(ready)
    check(scroll.sizes == ["third"] && host.warmingAssets[12] == nil,
      "a moved row accepted its former owner's reply")
    host.reportSize(view, policy, rect.size)
    test_scene_set_node(6, 1, imageKind, 0, 0, 0, 80, 80, 5, 0, "native")
    touched = [6]
    RowRasterHost.prepareApply(view, snapshot: scene, touched: &touched, gates: &gates,
      geometry: &geometry, replaced: &replaced, reordered: &reordered, moved: &moved, removed: [])
    check(host.outcomes[6] == nil, "a native image retained the old source in its size report")
    view.views[2] = saved

    setNode(7, kind: .box, frame: rect, parent: 2)
    test_scene_set_paint(7, SceneTable.paint.rawValue, 0x0102_03ff, 0)
    setNode(8, kind: .text, frame: rect, parent: 7, role: .text, text: "Contrast")
    test_scene_set_side(8, SceneTable.textcolour.rawValue)
    for raised in [true, false] {
      let red = CGFloat(contrastPair(view, raised: raised).0 >> 24)
      let tile = host.captureRowIfEligible(
        rowId: 7, rowNode: scene.node(7)!, view: view, snapshot: scene, scale: 1)
      guard case .styledBox(_, let fill, _, _, _, _, _)? = tile?.snapshot.items.first else {
        check(false, "a row with a background has no box")
        return
      }
      check(fill?.r == red / 255, "a tile missed the contrast")
      guard case .styledText(_, _, _, _, let ink)? = tile?.snapshot.items.last else {
        check(false, "missing row text")
        return
      }
      check(ink.r == red / 255, "row ink missed the contrast")
    }

    checkPhotoReplacements(view, thumb.cgImage!)

    // 5. Dispose tears down RowRasterHost cleanly.
    view.dispose()
    check(RowRasterHost.attached(to: view) == nil, "SessionView.dispose must detach RowRasterHost")
    check(collectRasterHostViews(in: view).isEmpty, "dispose must remove all RasterRowHostView subviews")

    checkRestoration(window, .swap)
    #if APPEARANCE
      checkRestoration(window, .whole)
    #endif
    checkRestoration(window, .restore)
    print("ROW_RASTER_HOST_SIM_TESTS_PASSED")
  }
}
"#;

fn build_simulator_binary(dir: &Path, appearance: bool) -> Result<PathBuf> {
    let scene_swift = dir.join("Scene.swift");
    let links_swift = dir.join("Links.swift");
    let bridge_h = dir.join("Bridge.h");
    let app_swift_copy = dir.join("AppNoMain.swift");
    let stub_c = dir.join("Stub.c");
    let stub_o = dir.join("Stub.o");
    let harness_swift = dir.join("Harness.swift");
    let bin = dir.join("row_raster_host_sim");

    fs::write(&scene_swift, exact_scene::NATIVE_SWIFT).map_err(|e| e.to_string())?;
    fs::write(dir.join("Scene.h"), exact_scene::NATIVE_C_HEADER).map_err(|e| e.to_string())?;
    fs::write(&links_swift, emit_row_raster_list_links(true, appearance))
        .map_err(|e| e.to_string())?;
    fs::write(&bridge_h, "#include \"Session.h\"\n#include \"Clock.h\"\n")
        .map_err(|e| e.to_string())?;
    let app_src =
        fs::read_to_string(root().join("apple/swift/App.swift")).map_err(|e| e.to_string())?;
    fs::write(&app_swift_copy, app_src.replacen("@main\n", "", 1)).map_err(|e| e.to_string())?;
    fs::write(&stub_c, STUB_C).map_err(|e| e.to_string())?;
    fs::write(
        &harness_swift,
        HARNESS_SWIFT.replace(
            "imageKind",
            &(exact_scene_images::Kind::Image as u32).to_string(),
        ),
    )
    .map_err(|e| e.to_string())?;
    fs::write(dir.join("hello.plan"), b"stub").map_err(|e| e.to_string())?;

    let sdk_out = Command::new("xcrun")
        .args(["--sdk", "iphonesimulator", "--show-sdk-path"])
        .output()
        .map_err(|e| e.to_string())?;
    let sdk = String::from_utf8_lossy(&sdk_out.stdout).trim().to_owned();
    let arch = if cfg!(target_arch = "aarch64") {
        "arm64-apple-ios16.0-simulator"
    } else {
        "x86_64-apple-ios16.0-simulator"
    };

    let cc = Command::new("xcrun")
        .args([
            "--sdk",
            "iphonesimulator",
            "clang",
            "-O2",
            "-isysroot",
            &sdk,
            "-target",
            arch,
            "-I",
        ])
        .arg(root().join("apple/include"))
        .arg("-I")
        .arg(dir)
        .args([
            "-c",
            stub_c.to_str().unwrap(),
            "-o",
            stub_o.to_str().unwrap(),
        ])
        .output()
        .map_err(|e| e.to_string())?;
    if !cc.status.success() {
        return Err(format!("clang failed:\n{}", String::from_utf8_lossy(&cc.stderr)).into());
    }

    let mut sources = vec![
        scene_swift,
        links_swift,
        app_swift_copy,
        root().join("apple/swift/Applier.swift"),
        root().join("apple/swift/ApplierTake.swift"),
        root().join("apple/swift/ApplierApply.swift"),
        root().join("apple/swift/ApplierMount.swift"),
        root().join("apple/swift/Snapshot.swift"),
        root().join("apple/scene/SceneReads.swift"),
        root().join("apple/swift/Reports.swift"),
        root().join("apple/swift/RowRecycle.swift"),
        root().join("apple/row-raster/RowRasterShelf.swift"),
        root().join("apple/row-raster/RowRasterPainter.swift"),
        root().join("apple/row-raster/RasterRowHostView.swift"),
        root().join("apple/row-raster/RowRasterHost.swift"),
        root().join("apple/accent/SystemBackground.swift"),
        root().join("apple/tool/tests/RaisedContrast.swift"),
        harness_swift,
    ];
    let mut flags = vec!["-D", "REPORTS", "-D", "SCROLL"];
    if appearance {
        flags.extend(["-D", "APPEARANCE"]);
        sources.extend([
            root().join("apple/swift/Style.swift"),
            root().join("apple/appearance/SessionAppearance.swift"),
            root().join("apple/image-pipeline/BoxEdges.swift"),
            root().join("apple/image-pipeline/EdgeBands.swift"),
        ]);
    }
    link_moments(dir, &mut sources).map_err(|e| e.to_string())?;

    let swiftc = Command::new("xcrun")
        .args([
            "--sdk",
            "iphonesimulator",
            "swiftc",
            "-O",
            "-parse-as-library",
            "-swift-version",
            "5",
            "-sdk",
            &sdk,
            "-target",
            arch,
            "-I",
        ])
        .arg(root().join("apple/include"))
        .arg("-I")
        .arg(dir)
        .arg("-import-objc-header")
        .arg(&bridge_h)
        .arg("-module-cache-path")
        .arg(root().join("target/swift-cache"))
        .args(flags)
        .args(&sources)
        .arg(&stub_o)
        .args(["-o", bin.to_str().unwrap()])
        .output()
        .map_err(|e| e.to_string())?;
    if !swiftc.status.success() {
        return Err(format!(
            "swiftc failed:\n{}",
            String::from_utf8_lossy(&swiftc.stderr)
        )
        .into());
    }
    Ok(bin)
}

#[test]
#[ignore = "runs its harness on a dedicated iOS simulator"]
fn row_raster_host_eligibility_swap_a11y_and_stale_restore_hold_on_simulator() -> Result<()> {
    let sim = exact_apple_tool::simulator::Simulator::named("row-raster")?;
    for appearance in [true, false] {
        eprintln!("Testing on {} with appearance={appearance}", sim.id);
        let tmp = tempfile::tempdir().map_err(|e| e.to_string())?;
        let bin = build_simulator_binary(tmp.path(), appearance)?;

        let run = sim.run_probe(&bin)?;
        let stdout = String::from_utf8_lossy(&run.stdout);
        let stderr = String::from_utf8_lossy(&run.stderr);
        assert!(
            run.status.success(),
            "row_raster_host_sim failed:\nstdout:\n{stdout}\nstderr:\n{stderr}"
        );
        assert!(
            stdout.contains("ROW_RASTER_HOST_SIM_TESTS_PASSED"),
            "missing pass sentinel:\n{stdout}"
        );
    }
    Ok(())
}
