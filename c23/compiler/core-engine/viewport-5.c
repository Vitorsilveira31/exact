// engine/core-engine/src/viewport.rs
#include "preferences.h"

#if EXACT_MATERIAL_TYPE
static void core_engine_core_engine_stage_window_font(struct core_engine_core_engine *self,
                                                      struct body_font_option font);
#endif

#if EXACT_MATERIAL_TYPE
// viewport.rs:75-81
// Install the launch sample before opening, or consume it with the next resize.
static void core_engine_core_engine_stage_window_font(struct core_engine_core_engine *self,
                                                      struct body_font_option font) {
    if (!self->session.some && font.some)
        self->window.body = font.value;
    else
        self->window.next_font = font;
}
#endif

#if EXACT_MATERIAL_TYPE
// viewport.rs:85-92
struct body_font core_engine_core_engine_window_font(struct core_engine_core_engine *self,
                                                     struct body_font plain) {
    struct body_font_option next = TAKE(&self->window.next_font);
    struct body_font font = next.some ? next.value : self->window.body;
    if (body_font_points(font) == body_font_points(plain))
        return font;
    return plain;
}
#endif

#if EXACT_HOST_APPKIT
// viewport.rs:134-154
enum verdict core_engine_core_engine_set_text_scale(struct core_engine_core_engine *self, float scale) {
    if (!isfinite(scale) || scale <= 0.f)
        return VERDICT_APP_REFUSED;
    if (*self->host.text_scale == scale)
        return VERDICT_IDLE;
    if (self->session.some)
        core_engine_core_engine_drain(self);
    float previous = *self->host.text_scale;
    *self->host.text_scale = scale;
    if (self->session.some) {
        struct core_verdict error = {};
        if (!state_session_remeasure_text(&self->session.value, &error)) {
            *self->host.text_scale = previous;
            return VERDICT_COMMIT_REFUSED;
        }
        // Even unchanged layout boxes must snap to the new grid.
        host_publication_changed(&self->view.status, true);
    }
    return VERDICT_ACCEPTED;
}
#endif

#if EXACT_NATIVE
// The sum of the `x` or of the `y` of each node from `node` up to the root that has an item.
static float tab_bar_path_sum(const struct snapshot_snapshot *snapshot, uint32_t node, bool horizontal) {
    float sum = 0.f;
    for (struct u32_option n = {true, node}; n.some; n = snapshot_snapshot_parent(snapshot, n.value)) {
        const struct scene_item *item = snapshot_snapshot_item(snapshot, n.value);
        if (item)
            sum += horizontal ? item->node.x : item->node.y;
    }
    return sum;
}

// The top and bottom edges of `node`, which is `None` when the node has no item (viewport.rs:181-186).
static struct f32_x2_option tab_bar_edges(const struct snapshot_snapshot *snapshot, uint32_t node) {
    const struct scene_item *item = snapshot_snapshot_item(snapshot, node);
    if (!item)
        return (struct f32_x2_option){};
    float top = tab_bar_path_sum(snapshot, node, false);
    return (struct f32_x2_option){true, {top, top + item->node.height}};
}

// Whether `target` is `from` or one of its ancestors.
static bool tab_bar_path_has(const struct snapshot_snapshot *snapshot, uint32_t from, uint32_t target) {
    for (struct u32_option n = {true, from}; n.some; n = snapshot_snapshot_parent(snapshot, n.value))
        if (n.value == target)
            return true;
    return false;
}

// Whether `entry` is at least `best` in the order of the page: presented entries first, then by
// stack order (viewport.rs:203-204).
static bool tab_bar_page_at_least(const struct scene_entry *entry, const struct scene_entry *best) {
    bool presented = entry->presented_stack != 0;
    bool best_presented = best->presented_stack != 0;
    if (presented != best_presented)
        return presented;
    return scene_entry_stack_order(entry) >= scene_entry_stack_order(best);
}

// viewport.rs:179-225
// For a tab list that spans the window's bottom edge, whether the page ends where the list
// begins. `None` leaves any other list to the authored layout.
struct bool_option core_engine_core_engine_tab_bar_slot(struct core_engine_core_engine *self,
                                                       struct tab_bar bar) {
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
    struct f32_x2_option bar_edges = tab_bar_edges(snapshot, bar.node);
    if (!bar_edges.some)
        return (struct bool_option){};
    float top = bar_edges.value.at[0];
    float bottom = bar_edges.value.at[1];
    struct env_layout_env env = window_state_layout_env(&self->window);
    const float *safe = env.safe_area.at;
    float below = env.viewport.at[1] - bottom;
    float left = tab_bar_path_sum(snapshot, bar.node, true);
    const struct scene_item *bar_item = snapshot_snapshot_item(snapshot, bar.node);
    float right = env.viewport.at[0] - left - bar_item->node.width;
    if ((fabsf(below) > 1.f && fabsf(below - safe[2]) > 1.f) || left > safe[3] + 1.f || right > safe[1] + 1.f)
        return (struct bool_option){};
    const struct scene_entry *page = nullptr;
    EACH (pair, snapshot->sides.entries) {
        const struct scene_entry *entry = &pair->value.first;
        if (entry->modal_group != 0 || entry->outlet != bar.outlet)
            continue;
        if (!page || tab_bar_page_at_least(entry, page))
            page = entry;
    }
    if (!page)
        return (struct bool_option){};
    // Below their common parent, any box around the page can end above the list.
    for (struct u32_option n = {true, page->node}; n.some && !tab_bar_path_has(snapshot, bar.node, n.value);
         n = snapshot_snapshot_parent(snapshot, n.value)) {
        struct f32_x2_option box = tab_bar_edges(snapshot, n.value);
        if (box.some && box.value.at[1] <= top + 1.f)
            return (struct bool_option){true, true};
    }
    // Padding in the page or its scroll view can keep the last row above the list as well.
    struct u32_list nodes = {};
    PUSH(&nodes, page->node);
    float end = 0.f;
    while (nodes.count) {
        uint32_t node = *POP(&nodes);
        const struct scene_item *item = snapshot_snapshot_item(snapshot, node);
        if (!item)
            return (struct bool_option){};
        if (item->children.count == 0 || (item->node.flags & SCROLLS) != 0) {
            struct slot_id_option target =
                core_engine_core_engine_published_target(self, snapshot->header.revision, node, SCROLLS);
            struct scroll_port_option port = {};
            if (target.some && self->session.some)
                port = core_session_scroll_port(state_session_core(&self->session.value), target.value);
            struct f32_x2_option edge = tab_bar_edges(snapshot, node);
            if (!edge.some)
                return (struct bool_option){};
            float padding = port.some ? port.value.padding.at[2] : 0.f;
            end = fmaxf(end, edge.value.at[1] - padding);
        } else {
            EXTEND(&nodes, item->children);
        }
    }
    return (struct bool_option){true, end <= top + 1.f && end > top - (bottom - top)};
}
#endif

// viewport.rs:573-580
enum verdict core_engine_core_engine_resize_with_sample(struct core_engine_core_engine *self,
                                                        struct viewport_sample sample_in) {
    float gap = self->window.env ? self->window.env->env.keyboard_gap : 0.f;
    return core_engine_core_engine_resize_placed(self, sample_in, gap);
}

// viewport.rs:583-588
// Change the preferences alone. The host has not measured a keyboard by reporting them.
enum verdict core_engine_core_engine_resize_preferences(struct core_engine_core_engine *self,
                                                        uint32_t preferences) {
    struct viewport_sample next = core_engine_core_engine_viewport_sample(self);
    next.preferences = preferences;
    float gap = window_state_layout_env(&self->window).keyboard_gap;
    return core_engine_core_engine_resize_placed_at(self, next, gap, (struct window_insets_option){},
                                                    (struct native_report_option){}, false);
}

#if EXACT_TIER2_TEXT
// viewport.rs:1170-1175
void tier2_driver_hook_apply(struct tier2_driver_hook *self, struct session_inputs *inputs) {
    switch (self->kind) {
    case TIER2_DRIVER_HOOK_OVERRIDE:
        inputs->driver_instance = self->override(self->override_context);
        break;
    case TIER2_DRIVER_HOOK_ATTACH: {
        struct closure_8 hook = self->attach(self->attach_context);
        inputs->shaper_attach = hook.call;
        inputs->shaper_attach_context = hook.context;
        break;
    }
    }
}
#endif

#if EXACT_TIER2_TEXT
// viewport.rs:1185-1192
void core_engine_core_engine_set_tier2_layout_factory(struct core_engine_core_engine *self,
                                                      struct layout_driver *(*factory)(void *context),
                                                      void *context, struct any host_handle) {
    self->host.tier2_driver = (struct tier2_driver_hook_option){
        true, {.kind = TIER2_DRIVER_HOOK_OVERRIDE, .override = factory, .override_context = context}};
    self->host.tier2_handle = host_handle;
}
#endif

#if EXACT_TIER2_TEXT
// viewport.rs:1198-1205
void core_engine_core_engine_set_tier2_shaper_attach(struct core_engine_core_engine *self,
                                                     struct closure_8 (*attach)(void *context), void *context,
                                                     struct any host_handle) {
    self->host.tier2_driver = (struct tier2_driver_hook_option){
        true, {.kind = TIER2_DRIVER_HOOK_ATTACH, .attach = attach, .attach_context = context}};
    self->host.tier2_handle = host_handle;
}
#endif

#if EXACT_TIER2_TEXT
// viewport.rs:1209-1211
struct any core_engine_core_engine_tier2_host_handle(struct core_engine_core_engine *self) {
    return self->host.tier2_handle;
}
#endif

// viewport.rs:1213-1219
void core_engine_core_engine_set_layout_env_revision(struct core_engine_core_engine *self, uint64_t rev) {
    if (self->session.some) {
        state_session_set_layout_env_revision(&self->session.value, rev);
#if EXACT_TIER2_TEXT
        host_publication_force_whole_projection(&self->view.status);
#endif
    }
}
