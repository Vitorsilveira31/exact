// apple/tool/src/build/{swift_hooks,swift_link,window_hooks,control_hooks}.rs
#include "ios-hooks.h"
#include "ios-links.h"

static bool scroll_links(struct ios_links *h) {
    struct builder *out = &h->out;
    put_text(
        out,
        "@inline(__always) func isScrollLabel(_ type: UIView.Type) -> Bool { type == PlatformLabel.self");
    if (h->typography)
        put_text(out, " || type == PlainTypographyLabel.self");
    put_text(out, " }\n");
    if (h->owner.scroll_drag_start)
        put_text(out, "@MainActor func scrollDragStartHook(_ view: SessionView, _ id: UInt32) {\n"
                      "  guard let snapshot = view.snapshot, let row: ExactSceneScrollExtent = "
                      "snapshot.row(id, .scrollextent),\n"
                      "    row.drag_start != 0, let target = snapshot.nativeTarget(id) else { return }\n"
                      "  view.nativeInput(target, .scrolldragstart)\n"
                      "}\n");
    TRY(ios_include(h, h->scroll && h->scrolls_left ? "swift/LeftwardScrolls.swift"
                                                    : "swift/NoLeftwardScrolls.swift"));
    if (!h->snap)
        put_text(
            out,
            "struct SnapRests {\n"
            "  @inline(__always) init(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision) {}\n"
            "  @inline(__always) func restart(_ renewed: [UInt32]) {}\n"
            "  @inline(__always) func restore(_ host: SessionView, _ snapshot: Snapshot) {}\n"
            "}\n");
    if (h->scroll && h->native_hints) {
        TRY(ios_include(h, "swift/ScrollPositionAxes.swift"));
        TRY(ios_include(h, "swift/ScrollPosition.swift"));
    } else
        put_text(out, "struct ScrollPositionWrites {\n"
                      "  @inline(__always) init(_ revision: Revision, _ snapshot: Snapshot, replacing ids: "
                      "[UInt32]) {}\n"
                      "  @inline(__always) func apply(to host: SessionView) {}\n"
                      "}\n");
    return true;
}

static bool grouped_rows(struct ios_links *h) {
    struct builder *out = &h->out;
    if (!h->grouped_rows) {
        put_text(out, "struct GroupedLines {\n"
                      "  @inline(__always) func apply(_ host: SessionView, _ snapshot: Snapshot, _ touched: "
                      "Set<UInt32>, "
                      "_ ancestors: Set<UInt32>, _ sites: some Sequence<ExactSceneSite>) {}\n"
                      "  @inline(__always) func retire(_ id: UInt32, _ departing: Bool) {}\n"
                      "}\n");
        return true;
    }
    put_text(out, "\nnonisolated private let groupedInsets: (row: CGFloat, floor: CGFloat?) = "
                  "MainActor.assumeIsolated {\n"
                  "  let inset = UITableView(frame: .zero, style: .insetGrouped).separatorInset\n"
                  "  let row = max(inset.left, inset.right)\n"
                  "  // Starting in iOS 27 a collection list consumes the space outside its bounds.\n"
                  "  if #available(iOS 27, *) { return (row, UIView().layoutMargins.left) }\n"
                  "  return (row, nil)\n"
                  "}\n"
                  "nonisolated var groupedSeparatorEnd: CGFloat { groupedInsets.row }\n"
                  "@_cdecl(\"exact_uikit_grouped_insets\")\n"
                  "public func exactUIKitGroupedInsets(\n"
                  "  _ row: UnsafeMutablePointer<Float>, _ floor: UnsafeMutablePointer<Float>\n"
                  ") -> Bool {\n"
                  "  row.pointee = Float(groupedInsets.row)\n"
                  "  guard let local = groupedInsets.floor else { return false }\n"
                  "  floor.pointee = Float(local)\n"
                  "  return true\n"
                  "}\n");
    if (h->images)
        TRY(ios_include(h, "image-pipeline/GroupedSymbol.swift"));
    else
        put_text(out, "@inline(__always) func groupedSymbol(_ snapshot: Snapshot, _ child: ExactSceneNode) "
                      "-> Bool { false }\n");
    if (!(h->owner.inspector && h->window_host && h->route_split && h->chrome_badges))
        put_text(out, "struct SidebarLists {}\n");
    else if (!h->images)
        put_text(out, "extension SessionView {\n"
                      "  @inline(__always) func currentImageSource(_ snapshot: Snapshot, _ id: UInt32) -> "
                      "String { \"\" }\n"
                      "}\n");
    return true;
}

static void base(struct builder *out, const char **scroll, const char *name) {
    put_format(out, "typealias {}Base = {}\n", name, *scroll);
    *scroll = name;
}

static bool scroll_base(struct ios_links *h, const char *scroll) {
    if (!h->appearance)
        return true;
    struct builder *out = &h->out;
    TRY(grouped_rows(h));
    if (h->gestures && (h->owner.section_reorder || h->owner.reloadable))
        put_text(out,
                 "@MainActor func hasReorderGrips(_ scroll: SceneScroll) -> Bool {\n"
                 "  let list: ExactSceneReorder? = scroll.host?.snapshot?.row(UInt32(scroll.tag), .reorder)\n"
                 "  return list?.flags == 1\n"
                 "}\n");
    if (h->delete_rows)
        base(out, &scroll, "DeleteScroll");
    if (h->swipe_actions)
        base(out, &scroll, "SwipeScroll");
    if (h->pinned_headers)
        base(out, &scroll, "SectionScroll");
    base(out, &scroll, "SceneScroll");
    if (!h->pinned_headers)
        put_text(out, "@inline(__always) func applySectionHeaders(_ host: SessionView, _ snapshot: Snapshot, "
                      "_ owners: Set<UInt32>, _ touched: Set<UInt32>) {}\n");
    return true;
}

static const char *plain_control(const struct ios_links *h) {
    return h->switch_control ? "SwitchHolder" : "SceneControlBase";
}

static void press_activation(struct ios_links *h) {
    if (!h->press_detail)
        return;
    struct builder *out = &h->out;
    if (h->appearance)
        put_text(out, "extension SceneControl");
    else
        put_format(out, "final class PressControl: {}", plain_control(h));
    const char *declarations[] = {"", h->button ? "extension SceneButton" : nullptr,
                                  h->text_controls ? "extension TextControl" : nullptr};
    for (uint32_t i = 0; i < 3; ++i) {
        if (!declarations[i])
            continue;
        put_text(out, declarations[i]);
        put_text(out, " {\n"
                      "  override func accessibilityActivate() -> Bool {\n"
                      "    guard isEnabled, allControlEvents.contains(.touchUpInside) else { return "
                      "super.accessibilityActivate() }\n"
                      "    sendActions(for: .touchUpInside)\n"
                      "    return true\n"
                      "  }\n"
                      "}\n");
    }
}

static bool platform(struct ios_links *h) {
    struct builder *out = &h->out;
    TRY(scroll_links(h));
    const char *scroll = h->scroll_touch ? "SceneTapScroll" : "UIScrollView";
    if (h->scroll && h->viewport)
        base(out, &scroll, "ViewportScroll");
    if (h->scroll && !h->canvas && h->owner.scroll_geometry) {
        base(out, &scroll, "GeometryScroll");
        TRY(ios_include(h, "swift/ScrollGeometry.swift"));
    }
    if (h->snap)
        base(out, &scroll, "SnapScroll");
    bool row = h->owner.smooth_row || h->owner.reloadable;
    if (h->scroll && h->owner.element_scroll && (h->owner.smooth_end || row)) {
        base(out, &scroll, "EndRevealScroll");
        TRY(ios_include(h, "reveal/EndReveal.swift"));
        if (row) {
            TRY(ios_include(h, "reveal/RowReveal.swift"));
            scroll = "RowRevealScroll";
        }
    }
    if (!h->row_recycle) {
        if (h->scroll && h->owner.element_scroll)
            TRY(ios_include(h, "swift/ScrollInterruption.swift"));
        else if (h->snap) {
            put_text(out, "extension SessionView: UIScrollViewDelegate {\n");
            ios_method(h, "", "scrollViewWillBeginDragging(_ scroll: UIScrollView)",
                       "beginSnapDrag(self, scroll)");
            put_text(out, "}\n");
        } else if (h->scroll_timelines)
            put_text(out, "extension SessionView: UIScrollViewDelegate {}\n");
    }
    bool universal = h->resident || h->development || h->owner.reloadable;
    put_format(out, "typealias ReportingScrollBase = {}\n", scroll);
    if (h->row_recycle && (h->owner.scroll_completion || universal))
        scroll = "CompletionScroll";
    else if (h->row_recycle && h->owner.scroll_changes)
        scroll = "ReportingScroll";
    const char *label = h->button || h->field ? "ControlLabel" : "UILabel";
    const char *control = h->appearance     ? "SceneControl"
                          : h->press_detail ? "PressControl"
                                            : plain_control(h);
    put_format(out,
               "typealias PlatformControl = {}\ntypealias PlatformScroll = {}\n"
               "typealias PlatformBox = {}\ntypealias PlatformLabel = {}\n",
               control, h->appearance ? "SceneScroll" : scroll, h->appearance ? "SceneBox" : "UIView",
               h->typography ? "TypographyLabel" : label);
    TRY(scroll_base(h, scroll));
    press_activation(h);
    if (h->switch_control && !h->appearance)
        TRY(ios_include(h, "controls/SwitchHolder.swift"));
    return true;
}

static void aliases(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->account_view && (h->back_history || h->playback.picture))
        put_text(out, "let exact_session_traverse = exact_account_view_traverse\n");
    if (h->window_host && !h->back_history)
        put_text(out,
                 "struct HistoryPops {\n"
                 "  subscript(_: ObjectIdentifier) -> HistoryPop? {\n"
                 "    get { nil }\n"
                 "    set {}\n"
                 "  }\n"
                 "  func removeAll() {}\n"
                 "  func removeValue(forKey _: ObjectIdentifier) -> HistoryPop? { nil }\n"
                 "}\n"
                 "struct HistoryPop {\n"
                 "  init?(_: SessionView, _: (UInt32, [ExactSceneEntry]), _: UIViewController,\n"
                 "    _: UIViewControllerTransitionCoordinator?, _: Bool) { return nil }\n"
                 "  func finish(_: SessionView, _: UInt32, _: [ExactSceneEntry], _: UIViewController) {}\n"
                 "  static func isAncestor(_: SessionView, _: [ExactSceneEntry], _: UIViewController) -> "
                 "Bool { false }\n"
                 "}\n");
    if (h->scroll_touch && !h->hrefs)
        put_text(out, "typealias LinkFeedbackControl = UIControl\n");
    if (!h->scroll_touch) {
        put_format(out, "typealias SceneControlBase = {}\n", h->hrefs ? "LinkFeedbackControl" : "UIControl");
        if (h->button)
            put_text(out, "typealias SceneButtonBase = UIButton\n");
    }
    if (!h->row_recycle)
        put_text(out, "typealias RowRecyclePlan = Void\ntypealias RecycledViews = Void\n");
    put_format(out, "typealias ExactSduiHostRef = {}\n", h->sdui ? "ExactSduiSessionBridge" : "Void");
}

static void controls(struct ios_links *h) {
    struct builder face = {};
    if (h->field)
        put_text(&face, "fieldFace(id);");
    if (h->field_decorations)
        put_text(&face, " (views[id] as? DecoratedTextArea)?.applyDecorations();");
    if (h->field_atoms)
        put_text(&face, " (views[id] as? AtomTextArea)?.applyAtoms();");
    put_byte(&face, ' ');
    if (h->button)
        put_text(&face, h->images ? "buttonFace(id, symbolUpdate: buttonSymbolUpdate)" : "buttonFace(id)");
    ios_method(h, "@inline(__always) ", "controlFace(_ id: UInt32)", slice_c(built(&face)));
    if (!h->text_styles)
        put_text(&h->out,
                 "  @inline(__always) func styledFont(_ id: UInt32, _ font: UIFont) -> UIFont { font }\n"
                 "  @inline(__always) func styleText(_ label: UILabel, _ id: UInt32) {}\n"
                 "  @inline(__always) func applyLabel(_ label: UILabel, _ id: UInt32) {\n"
                 "    let f = platformFont(id); if label.font != f { label.font = f }\n"
                 "    let t = snapshot?.text(id) ?? \"\"\n"
                 "    if (label.text as NSString?)?.isEqual(to: t) != true { label.text = t }\n"
                 "  }\n");
    if (!h->appearance) {
        ios_fallback(h, "style(_ id: UInt32)", "");
        ios_fallback(h, "mountOrder(_ roots: [UInt32]) -> [UInt32]", "snapshot?.subtree(roots) ?? []");
    }
}

// apple/tool/src/build/{world,surface}.rs. Repeated canvases share the site
// of the declaration even when their runtime node IDs change.
struct slice ios_world_selector(const struct plan *plan, struct slice fallback, struct slice_list drawn) {
    struct builder selector = {};
    put_text(&selector, "func worldSurface(_ row: ExactSceneSite?) -> String? {\n  switch row?.site {\n");
    for (uint32_t i = 0; i < plan->nodes.count; i++) {
        const struct nodes_row *node = plan->nodes.at + i;
        if (node->node_type != GENERATED_NODE_TYPE_CANVAS)
            continue;
        struct slice name =
            node->surface.some ? plan_str(plan, plan_surface(plan, node->surface.value)->name) : fallback;
        put_format(&selector, "  case {}: return {:?}\n", i, name);
    }
    put_text(&selector, "  default: return nil\n  }\n}\n");
    if (drawn.count) {
        put_text(&selector, "func drawsSurface(_ name: String?) -> Bool { ");
        slice_list_debug(&selector, drawn);
        put_text(&selector, ".contains(name) }\n");
    }
    return built(&selector);
}

static void world_links(struct ios_links *h) {
    struct builder *out = &h->out;
    const char *world = h->contact_surfaces.count ? "TwoContactWorldView" : "WorldView";
    if (h->surfaces) {
        put_format(out, "  typealias SurfaceBase = {}\n", world);
        put_text(out, "  var takesSurfaceEvents: Bool { acknowledgement == nil && !publication.unapplied && "
                      "!applyingRevision }\n"
                      "  func postSurfaceEvent(_ id: UInt32, _ value: String, failed: Bool = false) {");
        if (h->surface_events)
            put_text(out, "\n    let kind: SceneNativeEvent = failed ? .imageerror : .message\n"
                          "    guard let target = snapshot?.nativeTarget(id) else { return }\n"
                          "    nativeInput(target, kind, value: value)\n  ");
        put_text(out, "}\n");
    }
    put_text(out, "  @inline(__always) func canvasViewType(_ id: UInt32) -> UIView.Type? { ");
    if (h->surfaces)
        put_text(out, "drawsSurface(worldSurface(snapshot?.row(id, .site))) ? SurfaceView.self : ");
    if (h->surfaces || h->worlds)
        put_format(out, "{}.self", world);
    else
        put_text(out, h->canvas ? "SceneCanvas.self" : "nil");
    put_text(out, " }\n");
    if (!h->worlds) {
        ios_fallback(h, "worldFace(_ id: UInt32)", "");
        ios_fallback(h, "drainWorldCommands()", "");
        return;
    }
    put(out, h->world_selector);
    put_text(out, "  func worldFace(_ id: UInt32) {\n"
                  "    guard let world = views[id] as? WorldView else { return }\n"
                  "    if world.onRecord == nil {\n"
                  "      guard let surface = worldSurface(snapshot?.row(id, .site)) else {\n"
                  "        NSLog(\"Exact world refusal: missing canvas surface for node %u\", id)\n"
                  "        return\n"
                  "      }\n"
                  "      world.surfaceName = surface\n");
    if (h->contact_surfaces.count) {
        put_text(out, "      (world as? TwoContactWorldView)?.twoContactInput = [");
        for (uint32_t i = 0; i < h->contact_surfaces.count; ++i) {
            struct slice name = h->contact_surfaces.at[i];
            if (i)
                put_text(out, ", ");
            put_text(out, "String(decoding: [");
            for (uint32_t k = 0; k < name.length; ++k)
                put_format(out, "{}{}", k ? ", " : "", (uint32_t)(uint8_t)name.at[k]);
            put_text(out, "], as: UTF8.self)");
        }
        put_text(out, "].contains(surface)\n");
    }
    if (h->surfaces)
        put_text(out, "      (world as? SurfaceView)?.attach(to: self, id)\n");
    put_text(out, "\n      world.onRecord = { [weak self] json in\n"
                  "        guard let self, let s = self.session else { return }\n"
                  "        let nb = Array(surface.utf8), jb = Array(json.utf8)\n"
                  "        let ok = nb.withUnsafeBufferPointer { np in\n"
                  "          jb.withUnsafeBufferPointer { jp in\n"
                  "            exact_session_set_surface_record(s, np.baseAddress, np.count, jp.baseAddress, "
                  "jp.count)\n"
                  "          }\n"
                  "        }\n"
                  "        if ok { self.take() }\n"
                  "      }\n"
                  "      world.onRefusal = { reason in NSLog(\"Exact world refusal: %@\", reason) }\n"
                  "    }\n"
                  "    if world.window != nil { world.mountIfNeeded() }\n"
                  "  }\n"
                  "  func drainWorldCommands() {\n"
                  "    guard let s = session else { return }\n");
    if (h->surfaces)
        put_text(out, "    for view in views.values { (view as? SurfaceView)?.turned() }\n");
    put_text(
        out,
        "    while true {\n"
        "      var tPtr: UnsafePointer<UInt8>?\n"
        "      var mPtr: UnsafePointer<UInt8>?\n"
        "      var tLen = 0, mLen = 0\n"
        "      if !exact_session_take_surface_message(s, &tPtr, &tLen, &mPtr, &mLen) { break }\n"
        "      guard let tPtr, let mPtr else { continue }\n"
        "      let target = String(decoding: UnsafeBufferPointer(start: tPtr, count: tLen), as: UTF8.self)\n"
        "      let text = String(decoding: UnsafeBufferPointer(start: mPtr, count: mLen), as: UTF8.self)\n"
        "      for view in views.values {\n"
        "        if let world = view as? WorldView, world.surfaceName == target {\n"
        "          _ = world.postMessage(text)\n"
        "        }\n"
        "      }\n"
        "    }\n"
        "  }\n");
}

static void text_views(struct ios_links *h) {
    struct builder *out = &h->out;
    bool menu = h->menu_interactions || h->native_views || h->app_modules || h->worlds || h->resident;
    if (h->tier2_text) {
        ios_method(
            h, "", "tier2TextViewType(_ id: UInt32) -> UIView.Type?",
            "(snapshot?.row(id, .glyphlines) as ExactSceneGlyphLines?) != nil ? GlyphTextView.self : nil");
        put_text(out, "  func isNonInteractiveTextView(_ view: UIView) -> Bool {\n");
        if (h->inline_controls)
            put_text(out, "    if view is InlineLabel { return false }\n");
        put_format(out, "    if view is UILabel {{ return {} }}\n",
                   menu ? "!hasMenuInteraction(view)" : "true");
        put_text(out, "    guard view is GlyphTextView else { return false }\n"
                      "    var cur = view.superview\n"
                      "    while let ancestor = cur {\n"
                      "      if ancestor is UIControl { return true }\n"
                      "      if ancestor === self { return false }\n"
                      "      cur = ancestor.superview\n"
                      "    }\n"
                      "    return false\n"
                      "  }\n");
    } else {
        ios_fallback(h, "tier2TextViewType(_ id: UInt32) -> UIView.Type?", "nil");
        struct slice condition =
            format("view is UILabel{}{}{}", h->inline_controls ? " && !(view is InlineLabel)" : "",
                   menu ? " && !hasMenuInteraction(view)" : "",
                   h->selected_labels ? " && !showsSelection(view)" : "");
        ios_method(h, h->inline_controls ? "" : "@inline(__always) ",
                   "isNonInteractiveTextView(_ view: UIView) -> Bool", slice_c(condition));
    }
    const char *face = "glyphTextFace(_ id: UInt32)";
    const char *touch = "addGlyphTextTouched(_ touched: inout Set<UInt32>, _ revision: Revision)";
    if (h->tier2_text) {
        ios_method(h, "", face, "syncGlyphTextFace(id)");
        ios_method(h, "", touch, "touched.formUnion(revision.glyph_lines.map(\\.node))");
    } else {
        ios_fallback(h, face, "");
        ios_fallback(h, touch, "");
        ios_fallback(h, "resetRecycledGlyphText(_ view: UIView)", "");
    }
    const char *run = "runTier2BenchIfNeeded(_ raw: UnsafeMutableRawPointer)";
    const char *bring = "bringTier2OverlayToFront()";
    if (h->tier2_text && h->tier2_stress_lab) {
        ios_method(h, "", run, "runTier2BenchIfRequested(raw)");
        ios_method(h, "", bring, "bringTier2StressLabToFront()");
    } else {
        ios_fallback(h, run, "");
        ios_fallback(h, bring, "");
    }
    if (!h->heading)
        ios_fallback(h, "headingFont(_ id: UInt32) -> UIFont?", "nil");
}

static void gesture_face(struct ios_links *h) {
    struct builder *out = &h->out;
    const char *reset = "resetRecycledGesture(_ view: UIView)";
    const char *detach = "detachGestureBridge(_ id: UInt32)";
    const char *close = "detachAllGestureBridges()";
    if (!h->gestures) {
        ios_fallback(h, "gestureFace(_ id: UInt32)", "");
        ios_fallback(h, "syncReorderScene()", "");
        ios_fallback(h, reset, "");
        ios_fallback(h, detach, "");
        ios_fallback(h, close, "");
        return;
    }
    put_text(out, "  @MainActor func gestureFace(_ id: UInt32) {\n"
                  "    guard let view = views[id], let s = snapshot else { return }\n"
                  "    guard let row: ExactSceneGesture = s.row(id, .gesture) else {\n"
                  "      ExactGestureBridge.detach(view, returningTo: self)\n"
                  "      return\n"
                  "    }\n");
    if (h->transform)
        put_text(out, "    if row.target_depth == 0, row.style_mask & 7 != 0 {\n"
                      "      TransformHost.attached(to: self)?.release(id)\n"
                      "    }\n");
    put_text(out, "    let dsl = stringBytes { exact_snapshot_side_text(s.raw, SceneTable.gesture.rawValue, "
                  "UInt64(id), $0) }\n"
                  "    ExactGestureBridge.sync(view, in: self, row: row, dsl: dsl)\n"
                  "  }\n");
    ios_method(h, "@MainActor ", "syncReorderScene()",
               "GestureSessionHost.forHost(self).syncReorder(in: self)");
    ios_method(h, "@inline(__always) ", "reorderView(_ layer: CALayer?) -> UIView",
               h->window_host ? "modals.reorderView(layer) ?? self" : "self");
    const char *paint = h->group_opacity ? "independentPaint(id)" : "layers[id]";
    ios_method(h, "@inline(__always) ", "reorderPaintLayer(_ id: UInt32) -> CALayer?",
               h->appearance ? paint : "nil");
    const char *enqueue = "reorderEnqueueScroll(_ scroll: UIScrollView, interactive: Bool)";
    if (h->row_recycle)
        ios_method(h, "@MainActor ", enqueue, "enqueueAutoScroll(scroll, interactive: interactive)");
    else
        ios_fallback(h, enqueue, "");
    put_text(out, "  @MainActor var gestureCommit: ((UInt64, UInt32, String) -> Void)? {");
    if (h->gesture_commits)
        put_text(
            out,
            "\n    { [weak self] node, wire, payload in self?.dispatchGestureCommit(node, wire, payload) }\n"
            "  }\n"
            "  @MainActor func dispatchGestureCommit(_ nodeId: UInt64, _ wire: UInt32, _ payload: String) {\n"
            "    guard let target = snapshot?.nativeTarget(UInt32(nodeId)), let kind = "
            "SceneNativeEvent(rawValue: wire) else {\n"
            "      if wire == 17 { GestureSessionHost.forHost(self).rejectReorderHold() }\n"
            "      return\n"
            "    }\n"
            "    let ok = nativeInput(target, kind, value: payload, reportError: false)\n"
            "    if ok && kind == .transformrelease { "
            "GestureSessionHost.forHost(self).reconcilePhoto(nodeId) }\n"
            "    if wire == 17 && !ok { GestureSessionHost.forHost(self).rejectReorderHold() }\n"
            "  }\n");
    else
        put_text(out, " nil }\n");
    ios_method(h, "@MainActor ", reset, "GestureSessionHost.forHost(self).resetRecycledRow(view)");
    ios_method(h, "@MainActor ", detach, "if let view = views[id] { ExactGestureBridge.detach(view) }");
    ios_method(h, "@MainActor ", close,
               "views.values.forEach { ExactGestureBridge.detach($0) }; GestureSessionHost.closeHost(self)");
}

static void frame_hooks(struct ios_links *h) {
    bool transform = h->gestures || h->transform || h->motion || h->hatches;
    const char *normal = "if v.frame != f { v.frame = f }";
    const char *transformed =
        "if CATransform3DIsIdentity(v.layer.transform) { if v.frame != f { v.frame = f } } "
        "else { (v.bounds.size, v.center) = (f.size, CGPoint(x: f.midX, y: f.midY)) }";
    ios_method(h, "@inline(__always) ", "frameView(_ v: UIView, _ f: CGRect)",
               transform ? transformed : normal);
    const char *join = h->viewport ? "joinLayout(self, l, [\"position\", \"bounds\"]) " : "do ";
    struct slice frame = format("if l.frame != f {{ {}{{ l.frame = f }} }}", join);
    if (transform)
        frame = format(
            "if CATransform3DIsIdentity(l.transform) {{ {} }} else {{ let c = CGPoint(x: f.midX, y: f.midY); "
            "if l.bounds.size != f.size || l.position != c {{ {}{{ (l.bounds.size, l.position) = (f.size, c) "
            "}} }} }}",
            frame, join);
    ios_method(h, "@inline(__always) ", "frameLayer(_ l: CALayer, _ f: CGRect)", slice_c(frame));
}

bool ios_hooks(struct ios_links *h) {
    TRY(platform(h));
    aliases(h);
    put_text(&h->out, "extension SessionView {\n");
    controls(h);
    world_links(h);
    text_views(h);
    gesture_face(h);
    frame_hooks(h);
    return true;
}
