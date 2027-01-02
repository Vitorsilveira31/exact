// Port of session/verify/src/scene_checks.rs (LLP 1196 D5b).
// Included by cli-verify.c after walk.inc; uses session-local arena allocation.
#include "modal-paint-order.inc"

struct verify_occluded_control {
    uint32_t node;
    struct f32_f32_f32_f32_tuple bounds;
    struct u32_option_list hits_observed;
};
LIST(verify_occluded_control_list, struct verify_occluded_control);

struct verify_reachability_report {
    uint32_t checked_controls;
    struct verify_occluded_control_list occluded;
};

struct verify_focus_report {
    struct slice_list violations;
};

struct verify_route_cover_report {
    struct slice_list violations;
};

struct verify_quiet_scroll_advisory {
    struct slice tag;
    struct slice_option test_id;
    bool has_scroll_reader;
    struct slice advisory;
};
LIST(verify_quiet_scroll_advisory_list, struct verify_quiet_scroll_advisory);

struct verify_offset_entry {
    uint32_t node;
    struct f32_f32_pair value;
};
LIST(verify_offset_entry_list, struct verify_offset_entry);

struct verify_offset_context {
    const struct verify_offset_entry_list *moved;
    struct f32_f32_pair (*fallback)(void *, uint32_t);
    void *fallback_context;
};

static struct f32_f32_pair verify_scene_offset(void *context, uint32_t node) {
    const struct verify_offset_context *offset = context;
    for (uint32_t i = 0; i < offset->moved->count; i++)
        if (offset->moved->at[i].node == node)
            return offset->moved->at[i].value;
    return offset->fallback ? offset->fallback(offset->fallback_context, node)
                            : (struct f32_f32_pair){};
}

static bool verify_scene_descendant(const struct snapshot_snapshot *scene, uint32_t node,
                                    uint32_t ancestor) {
    uint32_t at = node;
    for (uint32_t depth = 0; depth < 4096; depth++) {
        if (at == ancestor)
            return true;
        struct u32_option parent = snapshot_snapshot_parent(scene, at);
        if (!parent.some)
            return false;
        at = parent.value;
    }
    return false;
}

static float verify_scene_clamp(float value, float low, float high) {
    return value < low ? low : value > high ? high : value;
}

static float verify_scene_travel(float at, float size, float start, float length, float end,
                                 float align) {
    return verify_scene_clamp(at - start - (length - size) * align, 0.f,
                              end - start - length > 0.f ? end - start - length : 0.f);
}

static struct f32_f32_pair verify_scene_scrolled(const struct snapshot_snapshot *scene,
                                                  uint32_t node, float align,
                                                  struct verify_offset_entry_list *offsets) {
    struct f32_f32_f32_f32_tuple_option frame = snapshot_snapshot_window_frame(scene, node);
    if (!frame.some)
        return (struct f32_f32_pair){};
    float x = frame.value.first, y = frame.value.second;
    float w = frame.value.third, h = frame.value.fourth;
    uint32_t child = node;
    for (uint32_t depth = 0; depth < 4096; depth++) {
        struct u32_option parent = snapshot_snapshot_parent(scene, child);
        if (!parent.some)
            break;
        child = parent.value;
        const struct scene_item *item = snapshot_snapshot_item(scene, child);
        struct f32_f32_f32_f32_tuple_option port =
            snapshot_snapshot_window_frame(scene, child);
        if (!item || !port.some)
            break;
        if ((item->node.flags & SCROLLS) == 0)
            continue;
        float end_x = x + w, end_y = y + h;
        for (uint32_t i = 0; i < item->children.count; i++) {
            struct f32_f32_f32_f32_tuple_option child_frame =
                snapshot_snapshot_window_frame(scene, item->children.at[i]);
            if (child_frame.some) {
                float right = child_frame.value.first + child_frame.value.third;
                float bottom = child_frame.value.second + child_frame.value.fourth;
                if (right > end_x)
                    end_x = right;
                if (bottom > end_y)
                    end_y = bottom;
            }
        }
        float dx = verify_scene_travel(x, w, port.value.first, port.value.third, end_x, align);
        float dy = verify_scene_travel(y, h, port.value.second, port.value.fourth, end_y, align);
        x -= dx;
        y -= dy;
        PUSH(offsets, ((struct verify_offset_entry){child, {dx, dy}}));
    }
    return (struct f32_f32_pair){x, y};
}

static bool verify_scene_hit_descendant(const struct snapshot_snapshot *scene, uint32_t node,
                                        float x, float y,
                                        const struct verify_offset_context *offset) {
    struct u32_option hit = snapshot_snapshot_hit(scene, x, y, verify_scene_offset,
                                                   (void *)offset);
    return hit.some && verify_scene_descendant(scene, hit.value, node);
}

static struct verify_reachability_report
verify_check_pointer_reachability(const struct snapshot_snapshot *scene,
                                  struct f32_f32_pair (*offset)(void *, uint32_t),
                                  void *offset_context) {
    static const float samples[5][2] = {
        {0.5f, 0.5f}, {0.25f, 0.25f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.75f, 0.75f},
    };
    struct verify_reachability_report report = {};
    struct u32_list order = verify_scene_paint_order(scene);
    for (uint32_t i = 0; i < order.count; i++) {
        uint32_t node = order.at[i];
        const struct scene_item *item = snapshot_snapshot_item(scene, node);
        if (!item || (item->node.flags & FLAG_DISABLED) || !snapshot_snapshot_takes_input(scene, node)
            || snapshot_snapshot_inert(scene, node)
            || snapshot_snapshot_navigation_covered(scene, node))
            continue;
        struct f32_f32_f32_f32_tuple_option frame =
            snapshot_snapshot_window_frame(scene, node);
        if (!frame.some || frame.value.third <= 0.f || frame.value.fourth <= 0.f)
            continue;
        report.checked_controls++;
        struct u32_option_list actual_hits = {};
        bool reachable = false;
        const float aligns[4] = {-1.f, 1.f, 0.5f, 0.f};
        for (uint32_t a = 0; a < 4 && !reachable; a++) {
            struct verify_offset_entry_list moved = {};
            struct f32_f32_pair origin = {frame.value.first, frame.value.second};
            if (aligns[a] >= 0.f)
                origin = verify_scene_scrolled(scene, node, aligns[a], &moved);
            struct verify_offset_context offsets = {&moved, offset, offset_context};
            for (uint32_t s = 0; s < 5; s++) {
                float x = origin.first + frame.value.third * samples[s][0];
                float y = origin.second + frame.value.fourth * samples[s][1];
                struct u32_option hit = snapshot_snapshot_hit(scene, x, y, verify_scene_offset,
                                                               &offsets);
                if (a == 0)
                    PUSH(&actual_hits, hit);
                if (hit.some && verify_scene_descendant(scene, hit.value, node)) {
                    reachable = true;
                    break;
                }
            }
        }
        if (!reachable)
            PUSH(&report.occluded, ((struct verify_occluded_control){
                .node = node,
                .bounds = frame.value,
                .hits_observed = actual_hits,
            }));
    }
    return report;
}

// Match walk.rs: retain only controls whose observed samples hit another live node;
// a control clipped entirely off-screen is not reported as visually occluded.
static struct verify_occluded_control_list verify_scene_live_occlusions(
    const struct verify_reachability_report *report) {
    struct verify_occluded_control_list live = {};
    for (uint32_t i = 0; i < report->occluded.count; i++) {
        const struct verify_occluded_control *item = &report->occluded.at[i];
        bool observed_hit = false;
        for (uint32_t j = 0; j < item->hits_observed.count; j++)
            observed_hit |= item->hits_observed.at[j].some;
        if (observed_hit)
            PUSH(&live, *item);
    }
    return live;
}

static struct verify_focus_report verify_check_modal_focus_and_back(
    const struct snapshot_snapshot *scene, struct u32_option active_focus,
    struct u32_option restored_after_back) {
    struct verify_focus_report report = {};
    struct u32_list order = verify_scene_paint_order(scene);
    struct u32_option top_modal = {};
    for (uint32_t i = 0; i < order.count; i++) {
        struct scene_role_option role = snapshot_snapshot_role(scene, order.at[i]);
        if (role.some && (role.value == SCENE_ROLE_DIALOG || role.value == SCENE_ROLE_ALERTDIALOG)
            && !snapshot_snapshot_inert(scene, order.at[i]))
            top_modal = (struct u32_option){true, order.at[i]};
    }
    if (top_modal.some && active_focus.some) {
        uint32_t focus = active_focus.value;
        if (!verify_scene_descendant(scene, focus, top_modal.value))
            PUSH(&report.violations,
                 format("modal focus escape: focused node {} lies outside active modal {}",
                        (uint64_t)focus, (uint64_t)top_modal.value));
        if (snapshot_snapshot_inert(scene, focus))
            PUSH(&report.violations,
                 format("focused node {} inside modal is inert", (uint64_t)focus));
    }
    if (restored_after_back.some) {
        uint32_t restored = restored_after_back.value;
        if (!snapshot_snapshot_item(scene, restored))
            PUSH(&report.violations,
                 format("Back focus restoration targeted missing/unmounted node {}",
                        (uint64_t)restored));
        else if (snapshot_snapshot_inert(scene, restored))
            PUSH(&report.violations,
                 format("Back focus restoration targeted inert node {}", (uint64_t)restored));
    }
    return report;
}

static struct verify_route_cover_report verify_check_covered_routes(
    const struct snapshot_snapshot *scene, const struct slice_set *opaque_fullscreen_urls) {
    struct verify_route_cover_report report = {};
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(scene);
    if (entries.count < 2)
        return report;
    const struct scene_entry_slice_pair *top = entries.at[entries.count - 1];
    if (!slice_set_has(*opaque_fullscreen_urls, top->second))
        return report;
    for (uint32_t i = 0; i + 1 < entries.count; i++) {
        const struct scene_entry_slice_pair *entry = entries.at[i];
        if (!snapshot_snapshot_navigation_covered(scene, entry->first.node)
            && !snapshot_snapshot_inert(scene, entry->first.node))
            PUSH(&report.violations,
                 format("covered route `{}` (node {}) remains interactive under opaque full-screen route `{}`",
                        entry->second, (uint64_t)entry->first.node, top->second));
    }
    return report;
}

static bool verify_ast_string_is(const struct expr *value, struct slice expected) {
    return value->kind == EXPR_STR && slice_equal(value->str.text, expected);
}

static bool verify_quiet_scroll_reader(const struct ast_attr_list *attrs) {
    static const struct slice readers[] = {
        TEXT("scroll"), TEXT("onScroll"), TEXT("scrollOffset"), TEXT("scroll-timeline"),
        TEXT("scroll-end"),
    };
    for (uint32_t i = 0; i < attrs->count; i++)
        for (uint32_t j = 0; j < sizeof readers / sizeof readers[0]; j++)
            if (slice_equal(attrs->at[i].name, readers[j]))
                return true;
    return false;
}

static struct verify_quiet_scroll_advisory_list
verify_check_quiet_scroll_advisory(const struct expanded *expanded) {
    struct verify_quiet_scroll_advisory_list out = {};
    struct ast_node_ref_list nodes = ast_node_walk(expanded->root.view);
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = nodes.at[i];
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        bool scroller = slice_equal(node->element.tag, TEXT("scroll"))
                        || slice_equal(node->element.tag, TEXT("list"));
        struct slice_option test_id = {};
        for (uint32_t a = 0; a < node->element.attrs.count; a++) {
            const struct ast_attr *attr = &node->element.attrs.at[a];
            bool overflow_name = slice_equal(attr->name, TEXT("overflow"))
                                 || slice_equal(attr->name, TEXT("overflow-y"))
                                 || slice_equal(attr->name, TEXT("overflow-x"));
            if (overflow_name && (verify_ast_string_is(&attr->value, TEXT("auto"))
                                  || verify_ast_string_is(&attr->value, TEXT("scroll"))))
                scroller = true;
            if (slice_equal(attr->name, TEXT("testId")) && attr->value.kind == EXPR_STR)
                test_id = (struct slice_option){true, attr->value.str.text};
        }
        if (!scroller)
            continue;
        bool reader = verify_quiet_scroll_reader(&node->element.attrs);
        PUSH(&out, ((struct verify_quiet_scroll_advisory){
            .tag = node->element.tag,
            .test_id = test_id,
            .has_scroll_reader = reader,
            .advisory = reader
                             ? TEXT("app-authoring advisory: scroll container attaches a scroll reader (non-quiet scroll path)")
                             : TEXT("app-authoring advisory: scroll container has zero engine scroll readers (quiet-scroll eligible; distinct from engine/cost M2 laws)"),
        }));
    }
    return out;
}
