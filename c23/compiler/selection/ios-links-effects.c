// apple/tool/src/build/motion.rs, swift_link.rs and window_hooks.rs
#include "ios-links.h"

static void scroll_effects(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->scroll_edge)
        put_text(out,
            "@MainActor @inline(__always) func scrollEdgeFaceHook(_ view: SessionView, _ id: UInt32) { ScrollEdgeHost.sync(id, on: view) }\n"
            "@MainActor @inline(__always) func retireScrollEdgeHook(_ view: SessionView, _ id: UInt32, _ child: UIView?, _ departing: Bool) { ScrollEdgeHost.attached(to: view)?.retire(id, child, keepingDisplay: departing) }\n"
            "@MainActor @inline(__always) func resetRecycledScrollEdge(_ view: SessionView, _ id: UInt32, _ child: UIView) { ScrollEdgeHost.attached(to: view)?.resetRecycled(id, child) }\n"
            "@MainActor @inline(__always) func closeScrollEdgeHost(_ view: SessionView) { ScrollEdgeHost.detach(from: view) }\n");
    if (h->scroll_edge && h->appearance)
        put_text(out,
            "@MainActor @inline(__always) func scrollGroundHook(_ view: SessionView, _ id: UInt32) { paintScrollGround(view, id) }\n"
            "@MainActor func restoreBarEdge(_ nav: UINavigationController) {\n"
            "  guard #available(iOS 26.0, *), let page = nav.topViewController,\n"
            "    let scroll = page.contentScrollView(for: .top) as? SceneScroll,\n"
            "    scroll.topEdgeEffect.style == .soft else { return }\n"
            "  DispatchQueue.main.async { [weak page, weak scroll] in\n"
            "    guard let page, let scroll, scroll.window != nil, let nav = page.navigationController,\n"
            "      nav.topViewController === page, !nav.isNavigationBarHidden,\n"
            "      page.contentScrollView(for: .top) === scroll, scroll.topEdgeEffect.style == .soft,\n"
            "      !scroll.topEdgeEffect.isHidden else { return }\n"
            "    scroll.lowerBarContent()\n"
            "  }\n"
            "}\n");
    if (h->refresh)
        put_text(out,
            "@MainActor @inline(__always) func refreshFaceHook(_ view: SessionView, _ id: UInt32) { view.syncRefresh(id) }\n"
            "@MainActor @inline(__always) func flushPendingBeginRefreshingHook(_ view: SessionView) { view.flushPendingBeginRefreshing() }\n"
            "@MainActor @inline(__always) func beginRefreshPostedTurnHook(_ view: SessionView) -> UInt64 { view.beginRefreshPostedTurn() }\n"
            "@MainActor @inline(__always) func reconcileRefreshHost(_ view: SessionView, _ turn: UInt64) { view.reconcileRefresh(completedTurn: turn) }\n"
            "@MainActor @inline(__always) func retireRefreshHook(_ view: SessionView, _ id: UInt32, _ child: UIView, _ keepingDisplay: Bool) { view.retireRefresh(id, child, keepingDisplay: keepingDisplay) }\n"
            "@MainActor @inline(__always) func resetRecycledRefreshHook(_ view: SessionView, _ id: UInt32, _ child: UIView) { view.resetRecycledRefresh(id, child) }\n"
            "@MainActor @inline(__always) func closeRefreshHost(_ view: SessionView) { view.detachRefreshHost() }\n"
            "@MainActor @inline(__always) func isRefreshControlHook(_: SessionView, _ view: UIView) -> Bool { view is UIRefreshControl }\n"
            "@MainActor @inline(__always) func hasRefreshControl(_: SessionView, _ scroll: UIScrollView) -> Bool { scroll.refreshControl != nil }\n");
}

static void motion_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->motion)
        put_text(out,
            "@MainActor @inline(__always) func syncMotionApplyHook(_ view: SessionView, _ touched: Set<UInt32>) { view.syncMotionApply(touched) }\n"
            "@MainActor @inline(__always) func restoreExitOrderHook(_ view: SessionView) { MotionHost.attached(to: view)?.restoreExitOrder() }\n"
            "@MainActor @inline(__always) func reapplyMotionTransformsHook(_ view: SessionView, _ revision: SceneRevision) { view.reapplyMotionTransforms(revision) }\n"
            "@MainActor @inline(__always) func prepareExitMotionHook(_ view: SessionView, _ id: UInt32) { view.prepareExitMotion(id) }\n"
            "@MainActor @inline(__always) func retireMotionHook(_ view: SessionView, _ id: UInt32) { view.retireMotion(id) }\n"
            "@MainActor @inline(__always) func resetRecycledMotion(_ view: SessionView, _ id: UInt32, _ child: UIView) { MotionHost.attached(to: view)?.resetRecycled(id, child, on: view) }\n"
            "@MainActor @inline(__always) func resetPooledLayerMotion(_ view: SessionView, _ layer: CALayer) { MotionHost.attached(to: view)?.resetPooledLayer(layer) }\n"
            "@MainActor @inline(__always) func refreshMotionAppearanceHook(_ view: SessionView) { view.refreshMotionAppearance() }\n"
            "@MainActor @inline(__always) func closeMotionHost(_ view: SessionView) { MotionHost.detach(from: view) }\n");
    if (h->motion && !h->scroll_timelines)
        put_text(out,
            "struct ScrollTimelines {\n"
            "  func update(_: UInt32, _: MotionTimeline?, _: [MotionAnimSpec]) -> Bool { false }\n"
            "  func drives(_: UInt32) -> Bool { false }\n"
            "  func remove(_: UInt32) {}\n"
            "  func detach() {}\n"
            "  func sync(_: MotionHost, _: SessionView) {}\n"
            "}\n");
    if (h->scroll_timelines && !h->row_recycle)
        put_text(out,
            "extension SessionView {\n"
            "  func scrollViewDidScroll(_ scroll: UIScrollView) {\n"
            "    scrollTimelineMotionHook(self, UInt32(clamping: scroll.tag), scroll)\n"
            "  }\n"
            "}\n");
    if (h->motion && !h->keyframe_shadows)
        put_text(out,
            "typealias KeyframePaint = CALayer?\n"
            "@_transparent func keyframePaint(_ paint: CALayer?, _: SessionView, _: UInt32) -> KeyframePaint { paint }\n"
            "@_transparent func cancelKeyframePaint(_ paint: KeyframePaint, _: String, _ cancel: (CALayer) -> Void) { if let paint { cancel(paint) } }\n"
            "@_transparent func keyframeShadows(_: SessionView, _: UInt32) -> [CALayer] { [] }\n"
            "@_transparent func siblingTime(_ index: Int, _ now: Double?) -> Double? { index == 1 ? now : nil }\n");
    if (h->keyframe_shadows)
        put_text(out, "@MainActor func keyframeShadows(_ view: SessionView, _ id: UInt32) -> [CALayer] { outerShadowLayers(view, id) }\n");
    if (h->box_shadow)
        put_text(out, "@MainActor @inline(__always) func outerShadowLayers(_ view: SessionView, _ id: UInt32) -> [CALayer] { BoxShadowHost.attached(to: view)?.outerLayers(for: id) ?? [] }\n");
    if (h->box_shadow && h->transform)
        put_text(out,
            "@MainActor @inline(__always) func resizeShadows(_ view: SessionView, _ id: UInt32, with face: CALayer) -> [CALayer] { BoxShadowHost.attached(to: view)?.resize(id, on: view, with: face) ?? [] }\n"
            "@MainActor func stopShadowPaths(_ shadows: [CALayer]) { BoxShadowHost.stopPaths(shadows) }\n");
}

bool ios_effect_hooks(struct ios_links *h) {
    if (h->appearance && (h->gestures || h->transform || h->motion || h->hatches))
        put_text(&h->out, "@inline(__always) func presentsTransforms(_: SessionView) -> Bool { true }\n");
    scroll_effects(h);
    motion_hooks(h);
    if (h->motion && h->gestures)
        TRY(ios_include(h, "motion/GestureMotion.swift"));
    if (h->motion && !h->gestures)
        put_text(&h->out,
            "@inline(__always) func gestureMotionTarget(_: SessionView, _: UInt32) -> MotionRestTransform? { nil }\n"
            "@inline(__always) func gestureMotionPose(_: SessionView, _: UInt32) -> (transform: MotionRestTransform, alpha: CGFloat)? { nil }\n");
    if (h->gestures && !h->drag_timelines)
        put_text(&h->out, "@inline(__always) func followDragTimeline(_: SessionView?, _: UInt64, _: CGPoint) {}\n");
    if (h->gestures && !h->motion)
        put_text(&h->out, "@inline(__always) func gestureMotionVisual(_: SessionView?, _: UInt64, _: ExactGestureBridge.Sample) -> (CATransform3D, CGFloat)? { nil }\n");
    return true;
}
