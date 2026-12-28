import Foundation
import UIKit

enum ScenePresentation: UInt32 {
  case push = 0
  case sheet = 1
  case fullscreen = 2
  case inspector = 4
}
final class DraggingSheet: UINavigationController {
  var dragging = true
  override var isBeingDismissed: Bool { dragging || super.isBeingDismissed }
}
struct ProbeNode { let generation: UInt32 }
final class Snapshot {
  var generation: UInt32 = 1
  func node(_ id: UInt32) -> ProbeNode? { ProbeNode(generation: generation) }
  var header = ExactSceneHeader()
  var all: [UInt32] = []
  var entries: [ExactSceneEntry] = []
  func place(_ id: UInt32) -> Int? { all.firstIndex(of: id) }
}

struct ExactContentOwnerId {
  let node: UInt32
  let generation: UInt32
}

func exact_session_attach_inspector(
  _ raw: UnsafeMutableRawPointer?, _ visit: UInt64, _ id: ExactContentOwnerId, _ attached: Bool
) -> Int32 { 0 }

final class BoundsRecorder {
  var calls: [(group: UInt32, width: Float, height: Float)] = []
  var returnStatus: Int32 = 1
  var backs = 0
}

func exact_session_set_modal_bounds(
  _ raw: UnsafeMutableRawPointer?, _ group: UInt32, _ width: Float, _ height: Float
) -> Int32 {
  guard let raw else { return -1 }
  let rec = Unmanaged<BoundsRecorder>.fromOpaque(raw).takeUnretainedValue()
  rec.calls.append((group, width, height))
  return rec.returnStatus
}
func exact_session_dismiss_modal(_ raw: UnsafeMutableRawPointer?, _ visit: UInt64, _ count: UInt32)
  -> Bool
{ true }
func exact_session_back(_ raw: UnsafeMutableRawPointer?) -> Bool {
  guard let raw else { return false }
  Unmanaged<BoundsRecorder>.fromOpaque(raw).takeUnretainedValue().backs += 1
  return true
}

@MainActor @inline(__always)
func layoutSearchPanes(_ host: SessionView) {}
func searchSidebar(_ host: SessionView, _ outlet: UInt32, _ frame: CGRect) -> CGRect { frame }
func sceneContentDidLayoutHook(_ view: SessionView, _ content: UIView) {
  if let c = content as? SceneContent { view.sceneContentDidLayout(c) }
}
@MainActor @inline(__always)
func scheduleModalBoundsSyncHook(_ view: SessionView) {
  view.scheduleModalBoundsSync()
}
@MainActor @inline(__always)
func isRefreshControlHook(_: SessionView, _ view: UIView) -> Bool {
  view is UIRefreshControl
}
@MainActor
func routeInitialDetent(_: SessionView, _ route: UInt32)
  -> UISheetPresentationController.Detent.Identifier?
{ route == 5 ? .large : nil }

func sheetKeyboardDepth(_: SessionView, _: CGRect, in _: UIView?) -> CGFloat { 0 }
final class SessionView: UIView {
  var viewport: CGSize { bounds.size }
  var reportedColumns: [CGRect] = []
  var splitSpecs: [UInt32: (width: CGFloat, min: CGFloat, max: CGFloat)] = [:]
  func routeSplitWidths() -> [UInt32: (width: CGFloat, min: CGFloat, max: CGFloat)] { splitSpecs }
  var session: UnsafeMutableRawPointer?
  var snapshot: Snapshot?
  var views: [UInt32: UIView] = [:]
  var layers: [UInt32: CALayer] = [:]
  var navigation: [UInt32: UINavigationController] = [:]
  var controllers: [UInt64: UIViewController] = [:]
  let modals = ModalChain()
  var paintProbe = InspectorPaintProbe()
  var routeDetents: [UInt32: [UISheetPresentationController.Detent]] = [:]
  var entryByNode: [UInt32: ExactSceneEntry] = [:]
  var installing = false
  var departingLayers: Set<CALayer> = []
  var pendingPops: [UInt32: UIViewController] = [:]
  var pendingModalPops: Set<UInt32> = []
  var pendingBarHidden: [UInt32: Bool] = [:]
  var pendingModalBarHidden: [UInt32: Bool] = [:]
  var interactiveReconcileOutlets: [UInt32: ObjectIdentifier] = [:]
  var interactiveReconcileModals: [UInt32: ObjectIdentifier] = [:]
  var postedPops: [ObjectIdentifier: ObjectIdentifier] = [:]
  var historyPops: [ObjectIdentifier: HistoryPop] = [:]
  var interactiveDivergedNavs: [ObjectIdentifier: ObjectIdentifier] = [:]
  var interactiveChromeCoords: [ObjectIdentifier: ObjectIdentifier] = [:]
  var interactiveDriver: UIPercentDrivenInteractiveTransition?
  var interactiveAnimator: InteractivePopAnimator?
  var takeCount = 0
  var refused: String?

  func take() { takeCount += 1 }
  var posts = 0
  func runPosted(completion: ((Bool) -> Void)? = nil) { posts += 1 }
  func sessionError() -> String { "err" }
  func refuse(_ msg: String) { refused = msg }
  func worked(_ name: String, _ id: UInt32) {}
  func placement(_ id: UInt32) -> (UIView, CGRect)? { nil }
  func mountOrder(_ ids: [UInt32]) -> [UInt32] { ids }
  func accessibleContent(_ root: UInt32?) -> [Any] { [] }
  func declaredRouteDetents(_ route: UInt32, visit: UInt64) -> [UISheetPresentationController
    .Detent]?
  { route == 5 ? [.medium(), .large()] : nil }
  func publishWindowActivity() {}
  func drainWindowIntents() {}
  var split: SplitHost?
  func syncSplitColumns(
    _ outlet: UInt32, _ entries: [ExactSceneEntry], animatePush: Bool,
    _ build: (ExactSceneEntry) -> UIViewController,
    _ makeNav: (UInt32) -> UINavigationController
  ) -> Bool {
    split?.syncColumns(
      self, outlet: outlet, entries: entries, animatePush: animatePush, buildController: build,
      makeNavController: makeNav)
      ?? false
  }
  var columns = 1
  func splitColumnCount(_ outlet: UInt32) -> Int { columns }
  func layoutSplitColumns(_ outlet: UInt32) {}
  var secondary: UINavigationController?
  func splitColumnNavs() -> [UINavigationController] { secondary.map { [$0] } ?? [] }
  func splitColumnOwner(_ nav: UINavigationController) -> (outlet: UInt32, column: UInt32)? {
    nav === secondary ? (100, 1) : nil
  }
  func splitColumnNav(_ outlet: UInt32, _ column: UInt32) -> UINavigationController? { nil }
  func teardownSplitColumns(_ outlet: UInt32) {}
}
