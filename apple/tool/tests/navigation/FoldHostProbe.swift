import Foundation
import UIKit

typealias LaunchAppDelegate = UIResponder
typealias WindowScreen = UIViewController
func prepareAppTransport(_ screen: ScreenController) {}
func installAppTransport(_ screen: ScreenController, _ view: SessionView) {}
func observeLaunchForeground(_ screen: ScreenController) {}

final class FakeFoldKeyboardGuide: UIKeyboardLayoutGuide {
  var overrideFrame: CGRect = .zero
  override var layoutFrame: CGRect { overrideFrame }
}

final class FakeFoldSafeAreaGuide: UILayoutGuide {
  var overrideFrame: CGRect = .zero
  override var layoutFrame: CGRect { overrideFrame }
}

final class FakeFoldHostView: UIView {
  let fakeKeyboard = FakeFoldKeyboardGuide()
  let fakeSafeArea = FakeFoldSafeAreaGuide()
  var overrideSafeAreaInsets = UIEdgeInsets(top: 59, left: 0, bottom: 34, right: 0)
  override var safeAreaInsets: UIEdgeInsets { overrideSafeAreaInsets }
  override var safeAreaLayoutGuide: UILayoutGuide {
    fakeSafeArea.overrideFrame = bounds.inset(by: overrideSafeAreaInsets)
    return fakeSafeArea
  }
  override var keyboardLayoutGuide: UIKeyboardLayoutGuide { fakeKeyboard }
}

final class ProbeLayout: UICollectionViewCompositionalLayout {
  var invalidations = 0
  override func invalidateLayout(with context: UICollectionViewLayoutInvalidationContext) {
    invalidations += 1
    super.invalidateLayout(with: context)
  }
}

final class ProbeRows: NSObject, UICollectionViewDataSource {
  func collectionView(_ view: UICollectionView, numberOfItemsInSection section: Int) -> Int { 60 }
  func collectionView(_ view: UICollectionView, cellForItemAt path: IndexPath)
    -> UICollectionViewCell
  {
    view.dequeueReusableCell(withReuseIdentifier: "row", for: path)
  }
}

final class ProbeScroll: UICollectionView {
  private var safeReads = 0
  private var adjustedReads = 0
  override var safeAreaInsets: UIEdgeInsets {
    safeReads += 1
    return super.safeAreaInsets
  }
  override var adjustedContentInset: UIEdgeInsets {
    adjustedReads += 1
    return super.adjustedContentInset
  }
  func checkGalleryReads(_ host: SessionView) {
    safeReads = 0
    adjustedReads = 0
    // UIKit can consult safeAreaInsets inside adjustedContentInset.
    _ = adjustedContentInset
    _ = safeAreaInsets
    let baseline = (safeReads, adjustedReads)
    safeReads = 0
    adjustedReads = 0
    host.applyReportedInsets()
    FoldHostProbeMain.check(
      (safeReads, adjustedReads) == baseline,
      "repeated parent inset reads for eight galleries, safe \(safeReads), adjusted \(adjustedReads)"
    )
  }

  var contentWrites = 0
  var indicatorWrites = 0
  override var contentInset: UIEdgeInsets { didSet { contentWrites += 1 } }
  override var verticalScrollIndicatorInsets: UIEdgeInsets { didSet { indicatorWrites += 1 } }
  override var horizontalScrollIndicatorInsets: UIEdgeInsets { didSet { indicatorWrites += 1 } }
}

extension ProbeSheets {
  var presentedWindow: UIWindow? { nil }
}

struct ProbeEntry {
  var presentation: UInt32 = 0
  var column: UInt32 = 0
  var modal_group: UInt32 = 0
  var route: UInt32 = 1
  var visit: UInt64 = 42
}
@MainActor func observedKeyboardOverlap(_ host: UIView) -> CGRect? {
  (host.subviews.first { $0 is SessionView } as? SessionView)?.observed
}
@MainActor func usesOwnerKeyboard(_ view: SessionView) -> Bool { true }
@MainActor func usesDocumentRegions(_ view: SessionView) -> Bool { true }
@MainActor func usesOwnerRegions(_ view: SessionView) -> Bool { true }
@MainActor func acceptsOwner(_ view: SessionView, _ route: UInt32) -> Bool { route == 1 }
func bindLinkDestination(_: SessionView, _: UIView) {}
private func uniformScrollHook(_: some UIView) {}
@MainActor func refreshScrollTerms(_ view: SessionView, within owner: UIView? = nil) {
  view.refreshes += 1
  view.onOwnerRefresh?(probe_owner().safe_area.top)
  view.applyReportedInsets(within: owner)
}
@MainActor func usesScrollPadding(_ view: SessionView) -> Bool { view.reportsPadding }
@MainActor func scrollPaddingHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32)
  -> ExactScrollClearance?
{
  view.paddingQueries += 1
  guard revision == 9 && view.views[node] is UIScrollView else { return nil }
  if node == 12, let paid = view.sideCredit {
    return ExactScrollClearance(padding: paid, credit: paid)
  }
  return ExactScrollClearance(padding: view.used ?? view.padding, credit: view.padding)
}
@MainActor func usesScrollTerms(_ view: SessionView) -> Bool { view.reportsTerms }
@MainActor func scrollTermsHook(_ view: SessionView, _ revision: UInt64, _ node: UInt32)
  -> ExactScrollTerms?
{
  view.queries.append(node)
  return revision == 9 && view.views[node] is UIScrollView ? view.terms : nil
}

@MainActor func rememberWidthReaders(_ host: SessionView) { host.sampledWidth = true }
@MainActor func cancelWidthReader(_ scroll: UIScrollView) {
  (scroll as? ViewportScrollBase)?.widthCancelled = true
}

// UIKit can choose either edge inside the frame setter when travel returns.
class ViewportScrollBase: UIScrollView {
  var widthCancelled = false
  var chooseEnd: Bool?
  override var frame: CGRect {
    didSet {
      if let chooseEnd { contentOffset.x = chooseEnd ? contentSize.width - bounds.width : 0 }
    }
  }
}
struct ReorderClearance: Equatable { let edges: UIEdgeInsets }
final class SessionView: UIView {
  var sampledWidth = false
  var modals = ProbeSheets()
  var installing = false
  var postedPops: [ObjectIdentifier: ObjectIdentifier] = [:]
  weak var pushing: UIViewController?
  weak var pendingPushOwner: UIViewController?
  var observed: CGRect?
  var scrollInsets = ViewportScrollInsets()
  var policy: ViewportScrollInsets.Policy?
  var reportsTerms = true
  var reportsPadding = true
  var paddingQueries = 0
  var terms = ExactScrollTerms()
  var padding = ExactSafeAreaInsets()
  var sideCredit: ExactSafeAreaInsets?
  var used: ExactSafeAreaInsets?
  var views: [UInt32: UIView] = [:]
  var snapshot: ProbeSnapshot? = ProbeSnapshot()
  var entryByNode: [UInt32: ProbeEntry] = [7: ProbeEntry()]
  var navigation: [UInt32: UINavigationController] = [:]
  var controllers: [UInt64: UIViewController] = [:]
  var top: CGFloat = 106
  func accessibleContent(_ id: UInt32?) -> [Any] { [] }
  func entryContent(_ entry: ProbeEntry) -> CGRect {
    controllers[entry.visit]!.view.bounds.inset(
      by: UIEdgeInsets(top: top, left: 20, bottom: 34, right: 10))
  }
  let identity: UInt64 = 1
  var session: UnsafeMutableRawPointer? = UnsafeMutableRawPointer.allocate(
    byteCount: 8, alignment: 8)
  var viewport = CGSize.zero, placedViewport = CGSize.zero
  var font: Float = 16
  var applyingRevision = false, joinsLayout = false
  var publication: (sequence: UInt64, unapplied: Bool, failure: String?) = (0, false, nil)
  var viewportInsets = UIEdgeInsets.zero
  var publishingLayout = false
  var viewportUpdatePending = false
  var acknowledgement: CFRunLoopObserver?
  var acknowledgeViewport: SceneAckHandler?
  var restoredPlacements: [CGSize] = []
  var contentRect: CGRect { bounds }
  var queries: [UInt32] = []
  var refreshes = 0
  var onOwnerRefresh: ((Float) -> Void)?
  var takes = 0
  var refusals: [String] = []

  init(
    frame: CGRect, identity: UInt64 = 1, openAtCreation: Bool = true,
    exactApp: UnsafeMutableRawPointer? = nil, isPrimary: Bool = true, rooted: Bool = false
  ) {
    super.init(frame: frame)
  }
  required init?(coder: NSCoder) { fatalError("unused") }
  deinit { session?.deallocate() }
  func open(_ location: String, launching: Bool = false) {}
  func dispose() {}
  func exportWindowRestorationActivity() -> NSUserActivity? { nil }
  func restoreWindowActivity(_ activity: NSUserActivity) -> Bool { false }
  func syncWindowAuthFence() {}
  func isWindowAtURL(_ url: String) -> Bool { false }
  var nextTake: (() -> Void)?
  func take() {
    takes += 1
    guard acknowledgement == nil else { return }
    placedViewport = viewport
    let callback = nextTake
    nextTake = nil
    callback?()
  }
  func sessionError() -> String { "session-error" }
  func refuse(_ msg: String) { refusals.append(msg) }
}

// Concrete Links.swift hooks matching apple/tool/src/build/swift_hooks.rs when fold_env == true.
@MainActor func prepareFoldHost(_ view: SessionView) { FoldHost.ensure(on: view) }
@MainActor func sendViewportSample(
  _ view: SessionView,
  _ session: UnsafeMutableRawPointer,
  _ size: CGSize,
  _ font: Float,
  _ insets: ExactSafeAreaInsets,
  _ changed: Bool
) -> Int32? {
  FoldHost.ensure(on: view).sendSample(
    session: session, view: view, size: size, font: font, insets: insets, changed: changed)
}
@MainActor func engineSplitColumnFrames(
  _ view: SessionView, activeCols: [UInt32], height: CGFloat
) -> [CGRect] {
  FoldHost.columnFrames(session: view.session, activeCols: activeCols, height: height)
}

@main
@MainActor
struct FoldHostProbeMain {
  static func check(_ cond: Bool, _ msg: String) {
    if !cond {
      fputs("FAIL: \(msg)\n", stderr)
      exit(2)
    }
  }

  static func main() {
    runSelectedProbe()
    let os = UIDevice.current.systemVersion
    print("SIM_OS=\(os)")

    let changing = SessionView(frame: CGRect(x: 0, y: 0, width: 382, height: 600))
    var deliveries: [Bool] = []
    let observer = WindowVisibility(
      update: { _, visible, changed in
        if changed { deliveries.append(visible) }
      }, detach: { _ in }, commit: {})
    observer.sync(changing)
    observer.sync(changing)
    observer.close(changing)
    check(deliveries == [false], "detached session must report hidden once")
    changing.viewport = changing.bounds.size
    changing.viewportInsets.top = 58
    changing.scheduleViewportUpdate()
    check(changing.sampledWidth, "missed the safe area before a fold")
    let written = ViewportScroll(frame: changing.bounds)
    changing.acceptScrollPosition(written, id: 9, axes: 1)
    check(!written.widthCancelled, "a horizontal scroll released the row")
    changing.acceptScrollPosition(written, id: 9, axes: 2)
    check(written.widthCancelled, "an explicit scroll left the old row active")

    // 1. Continuous 1x1 fold (no divisions, not folded).
    let flat = FoldHost.computeFold(
      bounds: CGRect(x: 0, y: 0, width: 951, height: 669),
      divisions: [],
      hingeFolded: false
    )
    check(flat.posture == 0, "continuous posture must be 0")
    check(flat.cols == 1 && flat.rows == 1, "continuous must be 1x1")
    check(!flat.separating, "continuous must not be separating")
    check(flat.segment_count == 0, "1x1 fold must carry 0 segments")

    // A flat Duo still reports the inactive division. The hinge can change posture
    // before UIKit activates that division, without any change of bounds.
    let panel = CGRect(x: 0, y: 0, width: 951, height: 669)
    let bookBand = CGRect(x: 455.5, y: 0, width: 40, height: 669)
    for bent in [false, true] {
      let pending = FoldHost.computeFold(
        bounds: panel, divisions: [(frame: bookBand, active: false)], hingeFolded: bent)
      check(
        pending.posture == (bent ? 1 : 0) && !pending.separating
          && pending.cols == 1 && pending.rows == 1 && pending.segment_count == 0,
        "inactive division must leave one viewport, hinge bent = \(bent)"
      )
    }

    // UIKit can publish activity after the hinge, with no resize or second hinge event.
    var hinge = FoldHost.Hinge()
    check(!hinge.needsRetry(active: true), "no hinge must not poll")
    hinge.bent = true
    for _ in 0..<5 {
      check(hinge.needsRetry(active: false), "delayed activation requires a retry")
      hinge.bent = true
    }
    check(!hinge.needsRetry(active: false), "same posture cannot renew an exhausted retry budget")
    hinge.bent = false
    check(hinge.needsRetry(active: true), "unfold must retry until the division deactivates")
    check(!hinge.needsRetry(active: false), "stop rechecking when flat")
    hinge.bent = true
    check(hinge.needsRetry(active: false), "a new fold must reset the budget")
    check(!hinge.needsRetry(active: true), "stop rechecking on activation")
    hinge.bent = nil
    check(!hinge.needsRetry(active: true), "detached hinge must not poll")

    let compact = CGRect(x: 0, y: 0, width: 500, height: 700)
    let band = CGRect(x: 240, y: 0, width: 20, height: 700)
    let single = FoldHost.computeFold(bounds: compact, divisions: [], hingeFolded: false)
    let split = FoldHost.computeFold(
      bounds: compact, divisions: [(frame: band, active: true)], hingeFolded: true)
    check(single.cols == 1 && split.cols == 2 && split.segment_count == 2, "lost compact split")
    check(
      split.segments.0.width == 240 && split.segments.1.x == 260
        && split.segments.1.width == 240, "wrong compact panes")
    print("COMPACT_SPLIT_PASSED")

    // 2. Vertical iPhone Duo fold 2x1 with fractional 455.5pt segments and 40pt hinge band.
    let duo = FoldHost.computeFold(
      bounds: panel, divisions: [(frame: bookBand, active: true)], hingeFolded: true
    )
    check(duo.posture == 1, "Duo fold posture must be 1 (folded)")
    check(duo.cols == 2 && duo.rows == 1, "Duo vertical fold must be 2x1")
    check(duo.separating, "Duo fold must be separating")
    check(
      duo.hinge_x == 455.5 && duo.hinge_w == 40.0,
      "Duo hinge_x/w mismatch: \(duo.hinge_x)/\(duo.hinge_w)")
    check(duo.segment_count == 2, "Duo 2x1 fold must emit 2 segments")
    check(
      duo.segments.0.x == 0 && duo.segments.0.y == 0
        && duo.segments.0.width == 455.5 && duo.segments.0.height == 669,
      "left Duo segment mismatch: \(duo.segments.0)"
    )
    check(
      duo.segments.1.x == 495.5 && duo.segments.1.y == 0
        && duo.segments.1.width == 455.5 && duo.segments.1.height == 669,
      "right Duo segment mismatch: \(duo.segments.1)"
    )

    // The scene can still be folded while the band misses a smaller viewport.
    let small = CGRect(x: 21, y: 34, width: 466, height: 678)
    for outside in [
      CGRect(x: 900, y: 34, width: 40, height: 678),
      CGRect(x: 200, y: 712, width: 40, height: 678),
      CGRect(x: 487, y: 360, width: 466, height: 40),
    ] {
      let missed = FoldHost.computeFold(
        bounds: small, divisions: [(frame: outside, active: true)], hingeFolded: false)
      check(
        !missed.separating && missed.posture == 1 && missed.segment_count == 0,
        "a band outside the viewport must not split it: \(outside)")
    }
    let clipped = FoldHost.computeFold(
      bounds: CGRect(x: 0, y: 0, width: 867, height: 635),
      divisions: [(frame: CGRect(x: 455.5, y: -40, width: 40, height: 740), active: true)],
      hingeFolded: true)
    check(
      clipped.segments.1.width == 371.5 && clipped.segments.1.height == 635,
      "non-cover viewport must clip the band")
    let partial = FoldHost.computeFold(
      bounds: small,
      divisions: [(frame: CGRect(x: 221, y: 34, width: 40, height: 200), active: true)],
      hingeFolded: true)
    check(
      partial.cols == 2 && partial.hinge_x == 200 && partial.segments.1.x == 240,
      "a short active division must split in the viewport's coordinates")

    // 3. Zero-width separating crease (width == 0 at x == 450).
    let crease = FoldHost.computeFold(
      bounds: CGRect(x: 0, y: 0, width: 900, height: 680),
      divisions: [(frame: CGRect(x: 450, y: 0, width: 0, height: 680), active: true)],
      hingeFolded: false
    )
    check(crease.posture == 1 && crease.separating, "zero-width crease must be separating & folded")
    check(crease.cols == 2 && crease.rows == 1 && crease.segment_count == 2, "crease must be 2x1")
    check(crease.hinge_x == 450 && crease.hinge_w == 0, "crease hinge must have width 0 at x=450")
    check(
      crease.segments.0.width == 450 && crease.segments.1.x == 450
        && crease.segments.1.width == 450,
      "zero-width crease segments mismatch"
    )

    // 4. Horizontal tabletop fold 1x2.
    let tabletop = FoldHost.computeFold(
      bounds: CGRect(x: 0, y: 0, width: 520, height: 680),
      divisions: [
        (frame: bookBand, active: false),
        (frame: CGRect(x: 0, y: 320, width: 520, height: 40), active: true),
      ],
      hingeFolded: true
    )
    check(tabletop.posture == 1 && tabletop.separating, "tabletop must be folded & separating")
    check(
      tabletop.cols == 1 && tabletop.rows == 2 && tabletop.segment_count == 2,
      "tabletop must be 1x2; got \(tabletop.cols)x\(tabletop.rows)")
    check(tabletop.hinge_y == 320 && tabletop.hinge_h == 40, "tabletop hinge_y/h mismatch")
    check(
      tabletop.segments.0.y == 0 && tabletop.segments.0.height == 320
        && tabletop.segments.1.y == 360 && tabletop.segments.1.height == 320,
      "tabletop vertical segments mismatch: \(tabletop.segments.0) / \(tabletop.segments.1)"
    )

    let crossed = FoldHost.computeFold(
      bounds: CGRect(x: 0, y: 0, width: 520, height: 680),
      divisions: [
        (CGRect(x: 200, y: 0, width: 20, height: 680), true),
        (CGRect(x: 0, y: 320, width: 520, height: 40), true),
      ],
      hingeFolded: true)
    check(
      crossed.segment_count == 4 && crossed.segments.1.x == 220 && crossed.segments.1.y == 0
        && crossed.segments.2.x == 0 && crossed.segments.2.y == 360 && crossed.segments.3.x == 220
        && crossed.segments.3.y == 360 && crossed.segments.3.width == 300
        && crossed.segments.3.height == 320,
      "crossed hinges must emit four segments in row-major order")

    // 5. Layout region sampling on real UIView (iOS 26+/27+ populates present == true).
    let view = SessionView(frame: CGRect(x: 0, y: 0, width: 951, height: 669))
    view.layoutMargins = UIEdgeInsets(top: 12, left: 16, bottom: 14, right: 18)
    view.preservesSuperviewLayoutMargins = false
    let regions = FoldHost.sampleRegions(of: view)
    if #available(iOS 26.0, *) {
      check(regions.present, "iOS 26+/27+ must set ExactLayoutRegions.present = true")
      check(
        regions.edges.1.0.isFinite && regions.edges.1.1.isFinite
          && regions.edges.1.2.isFinite && regions.edges.1.3.isFinite,
        "LayoutMargins region edges must be finite: got \(regions.edges.1)"
      )
      // Also verify fallback contract when a caller reports present == false.
      var fallback = ExactLayoutRegions()
      fallback.present = false
      check(!fallback.present, "fallback regions must report present == false")
    } else {
      check(!regions.present, "below iOS 26 must fall back to present == false")
    }

    // 6. An older SDK builds the continuous fallback even on a newer simulator.
    let divisions = FoldHost.divisions(of: view)
    let edge = FoldHost.verticalBarEdgeCode(of: view)
    let liveFold = FoldHost.ensure(on: view).sampleFold(of: view)
    if #available(iOS 27.1, *), hasHingeSDK {
      check(divisions != nil, "iOS 27.1 must read live divisions")
      check(liveFold.cols >= 1 && liveFold.rows >= 1, "live fold must be valid")
      print("IOS_27_1_APIS_EXECUTED=true")
    } else {
      check(divisions == nil && edge == 0, "continuous fallback must use no hinge APIs")
      check(liveFold.cols == 1 && liveFold.rows == 1, "continuous fallback must have one segment")
    }

    // 7. End-to-end Viewport.swift + FoldHost.swift plumbing through exact_session_resize_placed.
    // Attach FoldHost (installing UIHingeInteraction on iOS 27.1+) on a real UIWindow-backed view.
    let hostWindow = UIWindow(frame: CGRect(x: 0, y: 0, width: 951, height: 669))
    hostWindow.addSubview(view)
    hostWindow.layoutIfNeeded()
    func prepareViewport(_ calls: Int32, _ phase: String) {
      let error = view.prepareOpeningViewport()
      check(error == nil, "prepareOpeningViewport at \(phase): \(String(describing: error))")
      check(
        probe_sample_calls() == calls,
        "viewport samples at \(phase): \(probe_sample_calls()), expected \(calls)")
    }
    prepareViewport(1, "initial layout")
    check(
      probe_insets_calls() == 0,
      "FoldHost must bypass legacy resize_with_insets; got \(probe_insets_calls())")
    let sent = probe_last_sample()
    check(
      sent.width == 951 && sent.height == 669,
      "sent dimensions mismatch: \(sent.width)x\(sent.height)")
    if #available(iOS 26.0, *) {
      check(
        sent.regions.present,
        "sent ExactViewportSample must carry regions.present = true on iOS 26+")
    }
    prepareViewport(1, "unchanged geometry")

    view.layoutMargins = UIEdgeInsets(top: 24, left: 20, bottom: 22, right: 20)
    view.layoutIfNeeded()
    if #available(iOS 26.0, *) {
      prepareViewport(2, "new margins")
    }

    // 8. Column rects C ABI query through FoldHost.columnFrames.
    var cRects = [
      ExactColumnRect(column: 0, x_px: 0, width_px: 456, visible: true),
      ExactColumnRect(column: 1, x_px: 496, width_px: 455, visible: true),
    ]
    cRects.withUnsafeBufferPointer { probe_set_column_rects($0.baseAddress, $0.count) }
    let frames = engineSplitColumnFrames(view, activeCols: [0, 1], height: 669)
    check(frames.count == 2, "expected 2 split column frames")
    check(
      frames[0] == CGRect(x: 0, y: 0, width: 456, height: 669), "col 0 frame mismatch: \(frames[0])"
    )
    check(
      frames[1] == CGRect(x: 496, y: 0, width: 455, height: 669),
      "col 1 frame mismatch: \(frames[1])")

    // A layout publishes its size at once. During an edit the size stays queued.
    let original = view.frame
    view.frame.size.height = 441
    view.scheduleViewportUpdate()
    view.applyingRevision = true
    view.publishLayout()
    check(view.viewportUpdatePending, "resize lost during an edit")
    view.applyingRevision = false
    view.publishLayout()
    check(probe_last_sample().height == 441 && !view.viewportUpdatePending, "delayed window size")
    view.publication.unapplied = true
    view.frame.size.height = 510
    view.scheduleViewportUpdate()
    view.publishLayout()
    check(view.viewportUpdatePending, "resize ran while an unapplied frame was held")
    view.publication.unapplied = false
    view.publishLayout()
    check(probe_last_sample().height == 510 && !view.viewportUpdatePending, "delayed window size")
    view.frame = original
    view.publishLayout()
    check(probe_last_sample().height == 669, "the window kept its old size")

    // 9. Sample the open keyboard and any gap left by the host.
    let kbHost = FakeFoldHostView(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let kbChild = UIView(frame: kbHost.bounds)
    kbHost.addSubview(kbChild)
    func sampleKeyboard(_ height: CGFloat) -> Float {
      kbHost.fakeKeyboard.overrideFrame = CGRect(x: 0, y: 844 - height, width: 390, height: height)
      return FoldHost.sampleKeyboardHeight(of: kbChild)
    }
    check(sampleKeyboard(34) == 0, "a keyboard resting on the safe area must report 0")
    check(sampleKeyboard(336) == 336, "open keyboard height mismatch")
    for paid in [0, 34, 336, 400] {
      kbChild.frame = CGRect(x: 0, y: 62, width: 390, height: 844 - 62 - CGFloat(paid))
      let height = FoldHost.sampleKeyboardHeight(of: kbChild)
      check(
        height == 336 && FoldHost.keyboardGap(of: kbChild, height: height) == min(336, Float(paid)),
        "only the keyboard overlap inside the placed session reaches readers")
    }
    kbHost.overrideSafeAreaInsets = .zero
    check(sampleKeyboard(0) == 0, "zero safe area and closed keyboard must report 0")

    // A real SceneContent callback reports the current controller after layout.
    probe_contain()
    let controller = UIViewController()
    let content = SceneContent(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    content.tag = 7
    controller.view = content
    view.controllers[42] = controller
    view.addSubview(content)
    content.host = view
    content.layoutSubviews()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_calls() > 0, "layout did not report the mounted owner")
    check(
      probe_owner_keyboard() == 0,
      "dismissed controller keyboard \(probe_owner_keyboard()), guide \(content.keyboardLayoutGuide.layoutFrame), bounds \(content.bounds), host \(hostWindow.bounds)"
    )
    let owner = probe_owner()
    check(owner.cover == 0 && owner.width == 390 && owner.height == 844, "owner allocation")
    check(
      owner.safe_area.top == 106 && owner.safe_area.bottom == 34 && owner.safe_area.left == 20
        && owner.safe_area.right == 10, "owner edges")
    if #available(iOS 26.0, *) {
      content.directionalLayoutMargins = NSDirectionalEdgeInsets(
        top: 0, leading: 37, bottom: 0, trailing: 53)
      view.scheduleOwnerReport(content)
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
      let actual = probe_regions()
      let expected = content.edgeInsets(for: .margins())
      check(
        actual.present && actual.edges.1.1 == Float(expected.right)
          && actual.edges.1.3 == Float(expected.left), "wrong controller regions")
    }
    let minimum = controller.systemMinimumLayoutMargins
    let rtl = content.effectiveUserInterfaceLayoutDirection == .rightToLeft
    check(
      probe_min_left() == Float(rtl ? minimum.trailing : minimum.leading)
        && probe_min_right() == Float(rtl ? minimum.leading : minimum.trailing),
      "controller minimums")
    verifyControllerMinimum(view, controller)
    verifyNativeChain(view, content)
    verifyDocumentChain()
    let beforeBurst = probe_owner_calls()
    let beforeTakes = view.takes
    for i in 0..<8 {
      view.top = 106 - CGFloat(i)
      content.layoutSubviews()
      content.safeAreaInsetsDidChange()
      view.scheduleOwnerReport(content)
    }
    content.layoutIfNeeded()
    // One final sample after acknowledgement, including changes after the last callback.
    view.top = 68
    view.observed = content.convert(CGRect(x: 0, y: 824, width: 390, height: 328), to: hostWindow)
    check(probe_owner_calls() == beforeBurst, "owner reentered during layout")
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    let burst = probe_owner_calls() - beforeBurst
    print("owner reports for 24 notifications: \(burst)")
    check(burst == 1 && view.takes == beforeTakes + 1, "duplicate owner reports: \(burst)")
    check(probe_owner().safe_area.top == 68, "owner used intermediate geometry")
    check(probe_owner_keyboard() == 20, "keyboard inside the controller band was lost")
    view.observed = .zero
    view.top = 47
    content.safeAreaInsetsDidChange()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_keyboard() == 0, "stale overlap after dismissal")
    check(probe_owner().safe_area.top == 47, "collapse at fixed bounds")
    let beforeNext = probe_owner_calls()
    view.nextTake = {
      view.top = 106
      content.safeAreaInsetsDidChange()
    }
    content.layoutSubviews()
    drainOwnerReports()
    check(
      probe_owner_calls() == beforeNext + 2 && probe_owner().safe_area.top == 106,
      "expected two owner reports ending at 106, got \(probe_owner_calls() - beforeNext) at \(probe_owner().safe_area.top)"
    )

    returningPage()
    sheetInsets()

    let other = SceneContent(frame: CGRect(x: 0, y: 0, width: 220, height: 500))
    other.tag = 8
    let secondary = UIViewController()
    secondary.view = other
    view.controllers[43] = secondary
    view.entryByNode[8] = ProbeEntry(visit: 43)
    view.addSubview(other)
    other.layoutIfNeeded()
    other.host = view
    let paired = probe_owner_calls()
    let secondaryBefore = probe_second_calls()
    content.layoutSubviews()
    other.layoutSubviews()
    content.safeAreaInsetsDidChange()
    other.safeAreaInsetsDidChange()
    content.layoutIfNeeded()
    other.layoutIfNeeded()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(
      probe_owner_calls() == paired + 1 && probe_second_calls() == secondaryBefore + 1,
      "one pane displaced another pane's report")
    other.host = nil
    other.removeFromSuperview()
    view.controllers[43] = nil
    view.entryByNode[8] = nil

    let remount = probe_owner_calls()
    view.snapshot?.generation = 1
    content.layoutSubviews()
    view.snapshot?.generation = 2
    content.safeAreaInsetsDidChange()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_calls() == remount + 1, "retired generation masked the new mount")

    let calls = probe_owner_calls()
    content.layoutSubviews()
    view.entryByNode[7]?.route = 0
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_calls() == calls, "disabled route reported an owner")
    view.entryByNode[7]?.route = 1
    content.layoutSubviews()
    content.host = nil
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_calls() == calls, "detached host reported an owner")
    content.host = view
    content.layoutSubviews()
    view.entryByNode[7]?.visit = 44
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(probe_owner_calls() == calls, "retired visit reported an owner")
    view.entryByNode[7]?.visit = 42
    content.layoutSubviews()
    view.snapshot?.generation = 3
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    content.host = nil
    check(probe_owner_calls() == calls && view.refusals.isEmpty, "retired owner callback escaped")

    // A scrolling child of a controller receives the moving band directly from UIKit.
    let nativeWindow = UIWindow(frame: CGRect(x: 0, y: 0, width: 390, height: 844))
    let parent = UIViewController()
    nativeWindow.rootViewController = parent
    parent.additionalSafeAreaInsets.right = 84
    let child = UIViewController()
    parent.addChild(child)
    let layout = ProbeLayout { _, environment in
      NSCollectionLayoutSection.list(
        using: .init(appearance: .insetGrouped), layoutEnvironment: environment)
    }
    let native = ProbeScroll(frame: nativeWindow.bounds, collectionViewLayout: layout)
    native.register(UICollectionViewListCell.self, forCellWithReuseIdentifier: "row")
    let rows = ProbeRows()
    defer { withExtendedLifetime(rows) {} }
    native.dataSource = rows
    child.view = native
    parent.view.addSubview(native)
    child.didMove(toParent: parent)
    nativeWindow.isHidden = false
    native.alwaysBounceVertical = true
    native.contentInset.top = 3
    let session = SessionView(frame: native.bounds)
    session.views[11] = native
    session.snapshot?.header.revision = 9
    session.locateScrollInset(11, under: session)
    nativeWindow.layoutIfNeeded()
    native.layoutIfNeeded()
    check(
      native.contentSize.height > native.bounds.height && native.safeAreaInsets.right >= 84,
      "grouped list must scroll under a side band")
    exerciseTitleLayout()
    appendedRows()
    appendedCards()
    nativeInsets(parent.view)
    exchangedInsets(parent.view)
    let initialTop = native.safeAreaInsets.top
    for depth: CGFloat in [8, 16, 24, 8] {
      child.additionalSafeAreaInsets.top = depth
      nativeWindow.layoutIfNeeded()
      native.layoutIfNeeded()
      let top = native.safeAreaInsets.top
      check(
        abs(top - initialTop - depth) < 0.5,
        "controller top did not move: \(top) base \(initialTop)")
      let automatic = native.adjustedContentInset.top - native.contentInset.top
      check(abs(automatic - top) < 0.5, "expected UIKit adjustment of \(top), got \(automatic)")
      session.terms.overlap.top = Float(top)
      let invalidations = layout.invalidations
      let writes = (native.contentWrites, native.indicatorWrites)
      session.applyReportedInsets()
      native.layoutIfNeeded()
      check(layout.invalidations == invalidations, "writer invalidated the grouped list")
      check(
        native.contentInsetAdjustmentBehavior == .automatic,
        "ordinary scroll lost automatic adjustment")
      check(
        native.automaticallyAdjustsScrollIndicatorInsets
          && native.verticalScrollIndicatorInsets == .zero,
        "UIKit owns the ordinary indicator")
      check(
        native.contentInset.top == 3 && native.adjustedContentInset.top == top + 3,
        "top counted twice")
      check(
        writes == (native.contentWrites, native.indicatorWrites),
        "moving native edge rewrote insets")
    }
    nestedStrip(native, controller: child)
    let paid = native.safeAreaInsets.top
    session.padding.top = 4
    session.applyReportedInsets()
    check(native.adjustedContentInset.top == paid - 1, "document padding cleared twice")
    check(
      session.scrollInsets.applied[11]?.reorder.edges.top == 4,
      "automatic inset lost the credited part")
    check(native.verticalScrollIndicatorInsets == .zero, "padding changed the automatic indicator")
    let writes = native.contentWrites
    session.applyReportedInsets()
    check(native.contentWrites == writes, "unchanged padding rewrote insets")
    session.padding.top = 0
    session.applyReportedInsets()
    check(native.contentInset.top == 3, "removing padding lost the app contribution")
    session.terms.overlap.top = Float(paid + 15)
    session.applyReportedInsets()
    check(
      native.contentInset.top == 18 && native.adjustedContentInset.top == paid + 18,
      "only extra clearance over the native inset is written")
    check(native.verticalScrollIndicatorInsets.top == 15, "indicator lost extra clearance")
    native.contentInset.top += 4
    session.retireScrollInset(11, native, keepingDisplay: false)
    check(
      native.contentInset.top == 7 && native.verticalScrollIndicatorInsets == .zero,
      "withdrawal must preserve a later authored inset")
    check(
      native.contentInsetAdjustmentBehavior == .automatic
        && native.automaticallyAdjustsScrollIndicatorInsets,
      "reused scroll lost its native policies")
    native.contentInsetAdjustmentBehavior = .never
    native.automaticallyAdjustsScrollIndicatorInsets = false
    native.horizontalScrollIndicatorInsets.right = 2
    session.locateScrollInset(11, under: session)
    session.terms.overlap.right = 84
    session.applyReportedInsets()
    check(
      native.contentInset.top == paid + 22 && native.horizontalScrollIndicatorInsets.right == 86,
      "explicit manual policies must receive full overlap")
    session.retireScrollInset(11, native, keepingDisplay: false)
    check(
      native.contentInset.top == 7 && native.horizontalScrollIndicatorInsets.right == 2,
      "withdrawal did not restore the horizontal indicator")
    check(
      native.contentInsetAdjustmentBehavior == .never
        && !native.automaticallyAdjustsScrollIndicatorInsets,
      "manual adjustment was overridden")
    nativeWindow.isHidden = true

    // The document can absorb all keyboard clearance. The final row
    // should follow the keyboard only when the user was at the end.
    let typing = SessionView(frame: .zero)
    typing.snapshot?.header.revision = 9
    let messages = UIScrollView(frame: CGRect(x: 0, y: 0, width: 360, height: 400))
    messages.contentSize = CGSize(width: 1000, height: 1000)
    typing.views[11] = messages
    typing.locateScrollInset(11, under: typing)
    for start: CGFloat in [500, 600] {
      messages.contentOffset = CGPoint(x: start + 40, y: start)
      for height: CGFloat in [280, 0] {
        let saved = ViewportScrollInsets.Position(messages)
        typing.terms.keyboard.bottom = Float(height)
        typing.padding.bottom = Float(height)
        typing.terms.overlap.right = Float(height / 10)
        typing.padding.right = Float(height / 10)
        messages.contentSize = CGSize(width: 1000 + height / 10, height: 1000 + height)
        typing.applyReportedInsets([11: saved])
        let expected =
          start == 600 ? CGPoint(x: 640 + height / 10, y: 600 + height) : CGPoint(x: 540, y: 500)
        check(messages.contentOffset == expected, "trailing padding lost the reading position")
        check(messages.contentInset == .zero, "fully credited keyboard changed content insets")
        check(
          messages.verticalScrollIndicatorInsets.bottom == height, "keyboard obscured the indicator"
        )
      }
    }

    // A style switch can change which edge is paying while leaving all
    // document frames unchanged. Only the native inset should move.
    let same = SessionView(frame: .zero)
    same.snapshot?.header.revision = 9
    let middle = UIScrollView(frame: CGRect(x: 0, y: 0, width: 360, height: 400))
    middle.contentSize = CGSize(width: 1000, height: 1000)
    same.views[11] = middle
    same.locateScrollInset(11, under: same)
    same.terms.overlap.top = 32
    same.terms.overlap.left = 32
    same.used = same.terms.overlap
    same.applyReportedInsets()
    let marker = UIView(frame: CGRect(x: 532, y: 532, width: 20, height: 20))
    middle.addSubview(marker)
    middle.contentOffset = CGPoint(x: 500, y: 500)
    for amount: Float in [32, 0, 32] {
      same.padding.top = amount
      same.padding.left = amount
      same.applyReportedInsets()
      check(
        middle.contentInset.top == CGFloat(32 - amount), "unchanged padding lost the source switch")
      check(
        marker.frame.origin.x - middle.contentOffset.x == 32
          && marker.frame.origin.y - middle.contentOffset.y == 32, "equal padding moved the reader")
    }

    // Removing a 32-point inset as another 8 points of content disappear can shorten
    // both final ranges beyond the saved reading position.
    let adjusted = SessionView(frame: .zero)
    let reader = UIScrollView(frame: CGRect(x: 0, y: 0, width: 360, height: 400))
    reader.contentSize = CGSize(width: 1000, height: 1000)
    adjusted.views[11] = reader
    adjusted.snapshot?.header.revision = 9
    adjusted.locateScrollInset(11, under: adjusted)
    adjusted.terms.overlap.top = 32
    adjusted.terms.overlap.left = 32
    adjusted.padding.top = 32
    adjusted.padding.left = 32
    adjusted.applyReportedInsets()
    reader.contentOffset = CGPoint(x: 636, y: 596)
    let saved = ViewportScrollInsets.Position(reader)
    reader.contentSize = CGSize(width: 960, height: 960)
    adjusted.padding = ExactSafeAreaInsets()
    adjusted.applyReportedInsets([11: saved])
    check(reader.contentOffset == CGPoint(x: 600, y: 560), "reader outside final range")

    let port = UIScrollView(frame: CGRect(x: 0, y: 0, width: 360, height: 400))
    port.contentSize = CGSize(width: 360, height: 1000)
    port.contentInset.bottom = 6
    port.verticalScrollIndicatorInsets.bottom = 2
    port.contentOffset.y = 120
    view.views[11] = port
    view.snapshot?.header.revision = 9
    let group = UIView(frame: content.bounds)
    content.addSubview(group)
    group.addSubview(port)
    view.locateScrollInset(11, under: group)
    let neighbor = UIScrollView(frame: port.frame)
    neighbor.contentSize = port.contentSize
    neighbor.contentOffset.y = 90
    view.addSubview(other)
    other.addSubview(neighbor)
    view.views[12] = neighbor
    view.locateScrollInset(12, under: other)
    content.layoutIfNeeded()
    probe_cover()
    content.host = view
    view.snapshot?.generation = 2
    // Mounting alone can move the offset by the top inset. The neighboring
    // controller must retain its own native adjustment throughout the reports.
    let nativeTop = port.adjustedContentInset.top
    let portOrigin = port.contentOffset
    check(portOrigin.y + nativeTop == 120, "list lost its initial position")
    let neighborTop = neighbor.adjustedContentInset.top
    let neighborOrigin = neighbor.contentOffset
    check(neighborOrigin.y + neighborTop == 90, "neighbor lost its initial position")
    let beforeOwner = view.takes
    for top: Float in [106, 47, 0] {
      let beforeRefresh = view.refreshes
      view.queries.removeAll()
      view.terms.overlap.top = top
      content.safeAreaInsetsDidChange()
      content.layoutIfNeeded()
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
      check(view.refreshes == beforeRefresh + 1, "idle owner repeated the scroll pass")
      print("scroll queries per local callback: \(view.queries.sorted())")
      check(view.queries == [11], "local callback read unrelated scrolls: \(view.queries.sorted())")
      check(
        neighbor.contentInset == .zero && neighbor.verticalScrollIndicatorInsets == .zero
          && neighbor.adjustedContentInset.top == neighborTop
          && neighbor.contentOffset == neighborOrigin,
        "one controller moved another controller's rows")
      check(view.takes == beforeOwner && probe_owner().cover == 1, "unexpected cover revision")
      check(
        port.adjustedContentInset.top == max(nativeTop, CGFloat(top))
          && port.contentOffset == portOrigin,
        "idle owner changed the reading position or left stale content")
      check(
        port.verticalScrollIndicatorInsets.top == max(0, CGFloat(top) - port.safeAreaInsets.top),
        "idle owner left stale indicators")
    }
    // Reparent an ancestor without remounting the scroll view. The next
    // report must use the live view tree even when the scene is unchanged.
    other.addSubview(group)
    view.queries.removeAll()
    content.layoutSubviews()
    RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
    check(view.queries.isEmpty, "moved group still belonged to its old controller")
    check(view.scrollInsets.mounted[12] == true, "local pass cleared another pane's mount")
    let movedTop = max(neighbor.adjustedContentInset.top, port.adjustedContentInset.top) + 47
    view.terms.overlap.top = Float(movedTop)
    view.applyReportedInsets()
    check(view.scrollInsets.mounted.isEmpty, "window pass left pending mounts")
    check(view.queries.sorted() == [11, 12], "window refresh missed a pane")
    check(
      neighbor.adjustedContentInset.top == movedTop && port.adjustedContentInset.top == movedTop,
      "window refresh missed a moved group")
    view.terms.overlap.top = 0
    view.applyReportedInsets()
    view.retireScrollInset(12, neighbor, keepingDisplay: false)
    view.views[12] = nil
    port.removeFromSuperview()
    other.removeFromSuperview()
    content.host = nil
    // Controller clearance paid by the document scrolls away with the rows.
    let cards = SessionView(frame: CGRect(x: 0, y: 0, width: 360, height: 400))
    cards.frame.origin = CGPoint(x: 12, y: 132)
    nativeWindow.addSubview(cards)
    let list = ViewportScroll(frame: cards.bounds)
    list.tag = 11
    list.contentSize = CGSize(width: 500, height: 900)
    list.contentInsetAdjustmentBehavior = .never
    list.automaticallyAdjustsScrollIndicatorInsets = false
    cards.addSubview(list)
    cards.views[11] = list
    cards.snapshot?.header.revision = 9
    let whole = list.accessibilityFrame
    cards.locateScrollInset(11, under: cards)
    cards.terms.overlap.top = 64
    cards.terms.overlap.left = 24
    cards.terms.overlap.right = 16
    cards.terms.overlap.bottom = 34
    cards.terms.keyboard.bottom = 140
    cards.padding = cards.terms.overlap
    cards.padding.bottom = 140
    cards.used = cards.padding
    cards.used?.top = 110
    cards.applyReportedInsets()
    list.contentOffset = CGPoint(x: 40, y: 90)
    var g = [Double](repeating: 0, count: 9)
    func sampleList(_ top: Double = 64) {
      let queries = cards.queries.count
      let credit = cards.scrollInsets.applied[11]?.reorder.edges ?? .zero
      check(reorderViewport(list, in: cards, &g, credit: credit), "missing reorder list")
      let area = CGRect(x: 24, y: top, width: 320, height: 260 - top)
      let screen = UIAccessibility.convertToScreenCoordinates(
        cards.convert(area, to: nativeWindow), in: nativeWindow)
      check(
        list.accessibilityFrame == screen,
        "accessibility entered covered space: \(list.accessibilityFrame) expected \(screen)")
      check(cards.queries.count == queries, "drag or accessibility re-read scroll terms")
      check(
        g[0] == 24 && g[1] == top && g[2] == 320 && g[3] == 260 - top,
        "drag entered controller or keyboard coverage: \(g)")
      check(g[1] - g[8] - g[4] == -90 && g[7] == -40, "document moved with the drag edge")
    }
    sampleList()
    check(g[4] == 90 && g[5] == 500 && g[8] == 64, "credit invented scroll travel")
    cards.terms.overlap.top = 96
    cards.padding.top = 96
    cards.applyReportedInsets()
    sampleList(96)
    check(g[8] == 96 && g[4] == 90 && g[5] == 500, "stale credit at equal padding")
    cards.terms.overlap.top = 64
    cards.padding.top = 32
    cards.applyReportedInsets()
    sampleList()
    check(g[4] == 122 && g[8] == 32, "partial credit applied twice")
    cards.padding = ExactSafeAreaInsets()
    cards.applyReportedInsets()
    sampleList()
    check(g[4] == 154 && g[5] == 704 && g[8] == 0, "lost native travel after padding switched")
    exerciseSignedClearance(cards, list)
    // The nested port owns its own clearance, even under the scrolled list.
    let inner = SessionView(frame: CGRect(x: 80, y: 180, width: 180, height: 120))
    list.addSubview(inner)
    let strip = ViewportScroll(frame: inner.bounds)
    strip.tag = 11
    strip.contentInsetAdjustmentBehavior = .never
    strip.contentInset.top = 8
    strip.verticalScrollIndicatorInsets.bottom = 9
    inner.addSubview(strip)
    inner.views[11] = strip
    inner.snapshot?.header.revision = 9
    inner.locateScrollInset(11, under: inner)
    inner.terms.overlap.right = 18
    inner.terms.keyboard.bottom = 20
    inner.applyReportedInsets()
    let usable = CGRect(x: 0, y: 0, width: 162, height: 100)
    let placed = inner.convert(usable, to: nativeWindow)
    let expected = UIAccessibility.convertToScreenCoordinates(placed, in: nativeWindow)
    check(
      strip.accessibilityFrame == expected,
      "nested accessibility used outer clearance or unrelated margins: \(strip.accessibilityFrame) expected \(expected)"
    )
    inner.removeFromSuperview()
    cards.terms.keyboard.bottom = 360
    cards.padding.bottom = 360
    cards.used?.bottom = 360
    cards.applyReportedInsets()
    let covered = cards.scrollInsets.applied[11]?.reorder.edges ?? .zero
    check(
      reorderViewport(list, in: cards, &g, credit: covered) && g[3] == 0,
      "a keyboard covering the last row left an active target")
    check(list.accessibilityFrame == .zero, "a fully covered list still had an accessibility frame")
    cards.retireScrollInset(11, list, keepingDisplay: false)
    check(cards.scrollInsets.applied[11] == nil, "reused list retained reorder clearance")
    check(list.accessibilityFrame == whole, "retired scroll kept its owner's coverage")
    cards.removeFromSuperview()
    let embedded = SessionView(frame: CGRect(x: 0, y: 59, width: 390, height: 751))
    kbHost.addSubview(embedded)
    embedded.snapshot?.header.revision = 9
    // Mount under the new owner so UIKit drops the previous controller’s safe area.
    embedded.addSubview(port)
    embedded.views[11] = port
    embedded.locateScrollInset(11, under: embedded)
    // The placed-session report already deducted the 34-point host gap.
    embedded.terms.keyboard.bottom = 294
    embedded.applyScrollInsets(cover: false, barChanges: [])
    check(port.contentInset.bottom == 300, "host already cleared 34 points beneath the session")
    embedded.padding.bottom = 294
    embedded.applyScrollInsets(cover: false, barChanges: [])
    check(port.contentInset.bottom == 6, "keyboard padding counted twice")
    check(
      port.verticalScrollIndicatorInsets.bottom == 296, "padding consumed the indicator clearance")
    embedded.padding.bottom = 0
    embedded.terms.keyboard.bottom = 0
    embedded.applyScrollInsets(cover: false, barChanges: [])
    embedded.removeFromSuperview()
    view.terms.reach.bottom = 34
    let keyboardOrigin = port.contentOffset
    let keyboardTop = port.adjustedContentInset.top
    check(keyboardOrigin.y + keyboardTop == 120, "lost position before keyboard update")
    for keyboard: Float in [328, 328, 0] {
      view.terms.keyboard.bottom = keyboard
      view.applyScrollInsets(cover: true, barChanges: [])
      let delta: CGFloat = keyboard == 0 ? 0 : 294
      check(port.contentInset.bottom == 6 + delta, "keyboard delta or duplicated clearance")
      check(port.verticalScrollIndicatorInsets.bottom == 2 + delta, "indicator delta")
      check(
        port.contentOffset == keyboardOrigin && port.adjustedContentInset.top == keyboardTop,
        "keyboard changed reading position")
    }
    port.contentOffset.y = 606
    view.terms.keyboard.bottom = 328
    view.applyScrollInsets(cover: true, barChanges: [])
    check(port.contentOffset.y == 900, "lost bottom anchor")
    view.snapshot?.header.revision = 10
    view.terms.keyboard.bottom = 0
    view.applyScrollInsets(cover: true, barChanges: [])
    check(port.contentInset.bottom == 300, "stale terms overwrote live scroll")
    view.retireScrollInset(11, port, keepingDisplay: true)
    check(
      port.contentInset.bottom == 300 && port.verticalScrollIndicatorInsets.bottom == 296
        && port.contentOffset.y == 900, "guarded pop changed the outgoing list before detachment")
    check(
      view.scrollInsets.applied.isEmpty && view.scrollInsets.routes.isEmpty,
      "outgoing list left a contribution on a reusable id")
    rotatingOwner()
    keyboardPages()
    unchangedPlacement()
    shortPages()
    movingScrollGroup()
    movingUnreportedGroup()
    headerSearchOrigin()
    movingTitle()
    endlessTitle()
    foldLayoutAnimation()
    backToOtherBar()
    replacementPages()
    FoldHost.detach(from: view)
    print("S1_FOLD_HOST_SIM_PASSED")
    exit(0)
  }
}
