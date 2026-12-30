// apple/tool/src/build/gesture_hooks.rs and apple/stamp/src/gesture.rs
#include "ios-hooks.h"
#include "ios-links.h"

static bool gesture_commit(enum event_kind event) {
    switch (event) {
    case EVENT_KIND_PAN:
    case EVENT_KIND_SWIPERIGHT:
    case EVENT_KIND_SWIPELEFT:
    case EVENT_KIND_DETENTRELEASE:
    case EVENT_KIND_HEIGHTRELEASE:
    case EVENT_KIND_TRANSFORMRELEASE:
    case EVENT_KIND_TRANSFORMGEOMETRY:
    case EVENT_KIND_LONGPRESS:
    case EVENT_KIND_DBLCLICK:
    case EVENT_KIND_PANCANCEL:
    case EVENT_KIND_PANRELEASE:
    case EVENT_KIND_REORDERDROP:
        return true;
    default:
        return false;
    }
}

static bool needs_bridge(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (presentation_may_have_gesture(plan, node))
            return true;
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_REORDERDROP)
            return true;
    EACH (b, plan->bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_REORDER_GROUP)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_HEIGHT_DRAG_FOR))
            return true;
    return false;
}

static bool percent_knees(const struct plan *plan) {
    EACH (text, plan->strings) {
        if (!slice_contains(*text, TEXT("knee")))
            continue;
        struct slice_list parts = slice_split(*text, TEXT("knee"));
        for (uint32_t i = 1; i < parts.count; ++i) {
            struct slice rest = slice_trim_start(parts.at[i]);
            if (!rest.length || rest.at[0] != '=')
                continue;
            // An unterminated option can continue in a computed string.
            uint32_t k = 1;
            while (k < rest.length && rest.at[k] != ',' && rest.at[k] != ')') {
                if (rest.at[k] == '%')
                    return true;
                ++k;
            }
            if (k == rest.length)
                return true;
        }
    }
    return false;
}

static bool under_pan(const struct plan *plan, uint32_t id) {
    for (;;) {
        const struct nodes_row *node = plan->nodes.at + id;
        if (sites_handles(plan, node, EVENT_KIND_PAN))
            return true;
        if (!node->parent.some)
            return false;
        id = node->parent.value;
    }
}

static bool pan_selection(const struct plan *plan) {
    if (!style_selection_uses_text_selection(plan))
        return false;
    EACH (id, sites_mount_parents(plan))
        if (under_pan(plan, *id))
            return true;
    EACH (node, plan->nodes) {
        if (!node->parent.some)
            continue;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!style_selection_selection_binding(plan, *binding))
                continue;
            if (under_pan(plan, node->parent.value))
                return true;
            break;
        }
    }
    return false;
}

static bool any_action(void *, uint32_t) {
    return true;
}

void ios_select_gestures(struct ios_links *h, bool dynamic_core, bool resident_live,
                         bool resident_not_drawing) {
    const struct plan *plan = h->plan;
    bool universal = dynamic_core || resident_live;
    h->gestures = universal || needs_bridge(plan);
    h->gesture_commits = universal;
    struct handlers_row_ref_list taps = {};
    EACH (handler, plan->handlers) {
        h->gesture_commits |= gesture_commit(handler->event);
        if (handler->event == EVENT_KIND_DBLCLICK)
            PUSH(&taps, handler);
    }
    h->tap_positions = universal || (taps.count && plan_takes_record(plan, taps, 0, any_action, nullptr));
    h->percent_knees = universal || percent_knees(plan);
    bool all_pan = universal || resident_not_drawing;
    h->layout_pan.some = all_pan || presentation_hears_pan(plan);
    h->layout_pan.axis = h->layout_pan.selection = all_pan;
    if (h->layout_pan.some && !all_pan) {
        // Explicit axis and pan must belong to the same node.
        EACH (row, presentation_resolve_with(plan, presentation_css_declaration))
            h->layout_pan.axis |= (row->second.touch & 6) == 6;
        h->layout_pan.selection = pan_selection(plan);
    }
}

void ios_gesture_host_hooks(struct ios_links *h) {
    if (!h->gestures)
        return;
    struct builder *out = &h->out;
    if (h->tap_positions)
        put_text(out,
                 "@MainActor func tapPositions(_ owner: ExactGestureBridge, _ touch: UITouch) -> [UInt64] {\n"
                 "  var rows: [UInt64] = []\n"
                 "  owner.forEachBridge { bridge in\n"
                 "    guard let target = bridge.view else { return }\n"
                 "    let p = touch.location(in: target)\n"
                 "    rows.append(bridge.nodeId)\n"
                 "    rows.append(Double(p.x - target.bounds.minX).bitPattern)\n"
                 "    rows.append(Double(p.y - target.bounds.minY).bitPattern)\n"
                 "  }\n"
                 "  return rows\n"
                 "}\n");
    else
        put_text(
            out,
            "@inline(__always) func tapPositions(_: ExactGestureBridge, _: UITouch) -> [UInt64] { [] }\n");
    if (h->percent_knees)
        put_text(
            out,
            "@MainActor func measureKnee(_ raw: UnsafeMutableRawPointer, _ bridge: ExactGestureBridge) {\n"
            "  guard let view = bridge.view else { return }\n"
            "  exact_gesture_measure(raw, bridge.nodeId, view.bounds.width)\n"
            "}\n");
    else
        put_text(
            out,
            "@inline(__always) func measureKnee(_: UnsafeMutableRawPointer, _: ExactGestureBridge) {}\n");
    put_text(
        out,
        "@MainActor @inline(__always) func syncGestureShadow(_ host: GestureSessionHost, _ node: UInt64, "
        "_ transform: CATransform3D) {\n");
    if (h->box_shadow)
        put_text(out, "  guard let id = UInt32(exactly: node) else { return }\n"
                      "  host.sessionView?.syncBoxShadowTransform(id, transform)\n");
    put_text(out, "}\n");
}

void ios_gesture_pan(struct ios_links *h) {
    struct builder *out = &h->out;
    if (h->layout_pan.some && !h->layout_pan.axis)
        put_text(out, "extension LayoutPan { @inline(__always) func scrollDirection(_ fallback: CGPoint) -> "
                      "CGPoint { fallback } }\n");
    if (h->layout_pan.some && !h->layout_pan.selection)
        put_text(out, "typealias PanSelection = ScrollPolicyPan\n"
                      "extension LayoutPan {\n"
                      "  @inline(__always) func captureSelection(at _: UIView?) {}\n"
                      "  @inline(__always) var selecting: Bool { false }\n"
                      "}\n");
    put_text(out, "@MainActor func makePolicyPan(_ policy: UInt32, in host: SessionView, node: UInt32) -> "
                  "ScrollPolicyPan {\n");
    if (h->layout_pan.some)
        put_text(
            out,
            "  if policy & 4 != 0, let generation = host.snapshot?.node(node)?.generation {\n"
            "    return LayoutPan { [weak host] sample in\n"
            "      guard let host, let target = host.snapshot?.nativeTarget(node),\n"
            "            target.target.generation == generation else { return }\n"
            "      switch sample {\n"
            "      case .move(let point):\n"
            "        host.nativeInput(target, .pan, value: \"\\(point.x),\\(point.y)\", reportError: false)\n"
            "      case .release(let velocity):\n"
            "        host.nativeInput(target, .panrelease, value: \"\\(velocity.x),\\(velocity.y)\", "
            "reportError: false)\n"
            "      case .cancel:\n"
            "        host.nativeInput(target, .pancancel, value: \"\", reportError: false)\n"
            "      }\n"
            "    }\n"
            "  }\n");
    put_text(out, "  return ScrollPolicyPan(target: nil, action: nil)\n}\n");
}
