// apple/tool/src/build/window_hooks.rs
#include "ios-links.h"

static void fold_gestures(struct ios_links *h) {
    const char *paint = h->appearance ? "host.layers[node]" : "nil";
    put_format(&h->out,
               "@MainActor func syncFoldGestureDrag(_ session: GestureSessionHost, "
               "_ recognizer: ExactGestureBridge, height: CGFloat) {{\n"
               "guard let host = session.sessionView, let node = UInt32(exactly: recognizer.nodeId) "
               "else {{ return }}\n"
               "let active = height.isFinite && height >= 0 && "
               "(recognizer.state == .began || recognizer.state == .changed)\n"
               "FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: node, "
               "view: recognizer.view, active: active, paint: {})\n"
               "}}\n"
               "@MainActor func cancelFoldGestureHeight(_ session: GestureSessionHost, "
               "_ view: UIView, _ paint: CALayer?) {{\n"
               "guard let host = session.sessionView, let fold = FoldHost.attached(to: host) else {{ return }}\n"
               "fold.cancelFoldAnimations(on: view.layer, verticalOnly: true)\n"
               "if let paint {{ fold.cancelFoldAnimations(on: paint, verticalOnly: true) }}\n"
               "}}\n"
               "@MainActor func clearFoldGestureDrag(_ session: GestureSessionHost, _ recognizer: AnyObject) {{\n"
               "guard let host = session.sessionView else {{ return }}\n"
               "FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: 0, "
               "view: nil, active: false, paint: nil)\n"
               "}}\n"
               "@MainActor func syncFoldHeightDrag(_ recognizer: ExactHeightDrag, node: UInt32, "
               "view: UIView?, active: Bool) {{\n"
               "guard let host = recognizer.session?.sessionView else {{ return }}\n"
               "FoldHost.attached(to: host)?.syncVerticalDrag(recognizer: recognizer, node: node, "
               "view: view, active: active, paint: active ? {} : nil)\n"
               "}}\n", paint, paint);
}

static void fold_hooks(struct ios_links *h) {
    struct builder *out = &h->out;
    const char *columns = h->window_host && h->route_split && h->pane_choice
                              ? "paneColumnFrames(view, activeCols, height)"
                              : "FoldHost.columnFrames(session: view.session, activeCols: activeCols, height: height)";
    put_text(out, "@MainActor func prepareFoldHost(_ view: SessionView) { FoldHost.ensure(on: view) }\n"
                  "@MainActor func sendViewportSample(_ view: SessionView, _ session: UnsafeMutableRawPointer, "
                  "_ size: CGSize, _ font: Float, _ insets: ExactSafeAreaInsets, _ changed: Bool) -> Int32? { "
                  "FoldHost.ensure(on: view).sendSample(session: session, view: view, size: size, "
                  "font: font, insets: insets, changed: changed) }\n");
    put_format(out, "@MainActor func engineSplitColumnFrames(_ view: SessionView, activeCols: [UInt32], "
                    "height: CGFloat) -> [CGRect] {{ {} }}\n", columns);
    put_text(out, "@MainActor func settleFoldDisplay(_ view: SessionView) { "
                  "FoldHost.attached(to: view)?.settleDisplayed() }\n"
                  "@MainActor func closeFoldHost(_ view: SessionView) { FoldHost.detach(from: view) }\n"
                  "@MainActor func foldInstantFrame(_ view: SessionView, _ id: UInt32, _ object: UIView, "
                  "_ target: UIView) -> Bool { FoldHost.attached(to: view)?.instantFrame(id, object, target) "
                  "?? false }\n"
                  "@MainActor func foldFrameView(_ view: SessionView, _ id: UInt32, _ object: UIView, "
                  "_ apply: () -> Void) { if let host = FoldHost.attached(to: view) { "
                  "host.recordViewFrame(id, object, apply) } else { apply() } }\n"
                  "@MainActor func cancelFoldAnimations(_ host: SessionView, _ layer: CALayer, verticalOnly: Bool) "
                  "{ FoldHost.attached(to: host)?.cancelFoldAnimations(on: layer, verticalOnly: verticalOnly) }\n"
                  "@MainActor func cancelFoldViewAnimations(_ host: SessionView, _ view: UIView) { "
                  "FoldHost.attached(to: host)?.cancelFoldAnimations(on: view.layer, verticalOnly: false) }\n"
                  "@MainActor func cancelFoldPaintTree(_ host: SessionView, _ layer: CALayer) { "
                  "FoldHost.attached(to: host)?.cancelPaintTree(layer) }\n");
    put_format(out, "@MainActor func captureFoldPaint(_ view: SessionView, enabled: Bool) {{ "
                    "FoldHost.attached(to: view)?.capturePaint(for: view, enabled: enabled, views: view.views, "
                    "layers: {}) }}\n", h->appearance ? "view.layers" : "[:]");
    put_text(out, "@MainActor func applyFoldLayout(_ view: SessionView, enabled: Bool, frames: [UInt32], "
                  "replaced: Set<UInt32>, layout: () -> Void) {\n"
                  "guard let host = FoldHost.attached(to: view) else { return layout() }\n"
                  "host.applyLayout(view, enabled: enabled, replaced: replaced, layout: layout, "
                  "viewForNode: { view.views[$0] }");
    if (h->transform)
        put_text(out, ", heightPolicy: { id in (view.snapshot?.row(id, .transform) as ExactSceneTransform?).map "
                      "{ ($0.transitions & 16) == 0 && ($0.transitions & 8) != 0 } ?? false }");
    put_format(out, ") {{\n{}\n}}\n}}\n",
               h->appearance ? "frames.compactMap { id in !replaced.contains(id) ? view.layers[id].map { (id, $0) } : nil }"
                             : "[]");
    if (h->gestures)
        fold_gestures(h);
}

bool ios_viewport_hooks(struct ios_links *h) {
    if (h->fold_env)
        fold_hooks(h);
    if (!h->field && !h->fold_env && !h->native_views && !h->canvas_keyboard)
        return true;
    struct builder *out = &h->out;
    if (h->field && h->scroll && h->viewport)
        put_text(out, "@MainActor func prepareEditorReveal(_ owner: SessionView, _ scroll: UIScrollView, "
                      "_ previous: CGFloat?, _ clearance: CGFloat) -> (() -> Void)? {\n"
                      "  KeyboardHost.prepareCaretReveal(in: scroll, owner: owner, previous: previous, "
                      "clearance: clearance)\n"
                      "}\n");
    if (h->keyboard_geometry)
        put_text(out, "@MainActor func prepareKeyboardHost(_ screen: ScreenController) {\n"
                      "  KeyboardHost.ensure(on: screen) { view in\n"
                      "    guard let session = view.session else { return }\n"
                      "    let result = exact_session_keyboard_settled(session, FoldHost.sampleKeyboardHeight(of: view))\n"
                      "    if result > 0 { view.take() }\n"
                      "    if result < 0 { view.refuse(view.sessionError()) }\n"
                      "  }\n"
                      "}\n");
    else
        put_text(out, "@MainActor @inline(__always) func prepareKeyboardHost(_ screen: ScreenController) "
                      "{ KeyboardHost.ensure(on: screen) }\n");
    put_text(out, "@MainActor @inline(__always) func recordKeyboardLayout(_ screen: ScreenController, "
                  "_ base: CGRect, _ minY: CGFloat?) { KeyboardHost.recordLayout(on: screen, base: base, minY: minY)\n");
    if (h->owner.keyboard_tracking)
        put_text(out, "  if KeyboardEdges.update(screen.view) { keyboardGuideMoved(screen) }\n");
    put_text(out, "}\n"
                  "@MainActor @inline(__always) func observedKeyboardOverlap(_ host: UIView) -> CGRect? "
                  "{ KeyboardHost.overlapRect(in: host) }\n");
    return true;
}
