// engine/core-engine/src/viewport/owner.rs
#include "../core-engine.h"
#include "../publisher.h"

static enum verdict core_engine_core_engine_report_geometry(
    struct core_engine_core_engine *self, uint64_t revision, struct content_owner_id owner, uint32_t flags,
    bool (*apply)(void *context, struct publication_state *, struct state_session *, struct slot_id),
    void *context);
enum verdict core_engine_core_engine_report_owner(
    struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample_option report,
    struct f32_option keyboard, struct viewport_controller_margins_option minimum,
    struct i32_x4_x5_option regions, struct native_report chain);

// Helper for `[x, y, w, h]` of a rectangle, as the Rust closure `rect` gives it.
static struct f32_x4 owner_rect_values(struct segment_rect r) {
    return (struct f32_x4){{r.x, r.y, r.width, r.height}};
}

// Helper for `SegmentRect::new` from `[x, y, w, h]`, the Rust closure `rect` in `measurement`.
static struct segment_rect owner_rect_from(struct f32_x4 r) {
    return segment_rect_new(r.at[0], r.at[1], r.at[2], r.at[3]);
}

// Helper for `window::clearance` (window.rs:5-8): the non-finite edges are left as they are.
struct safe_area_insets owner_window_clearance(struct safe_area_insets raw) {
    struct f32_x4 edges = viewport_inset_edges(raw);
    for (size_t i = 0; i < 4; i++) {
        if (isfinite(edges.at[i]))
            edges.at[i] = fmaxf(edges.at[i], 0.f);
    }
    return viewport_insets(edges);
}

// Helper for `(f64::from(v) * 64. + 0.5) as i32`: a saturating conversion, and NaN is 0.
static int32_t owner_saturating_units(double units) {
    if (isnan(units))
        return 0;
    if (units >= 2147483647.)
        return INT32_MAX;
    if (units <= -2147483648.)
        return INT32_MIN;
    return (int32_t)units;
}

#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
// Helper for `Option<(u32, [f32; 4])>` equality, with null for `None`.
static bool owner_insets_equal(const struct u32_f32_x4_pair *a, const struct u32_f32_x4_pair *b) {
    if (!a || !b)
        return a == b;
    if (a->first != b->first)
        return false;
    for (size_t i = 0; i < 4; i++) {
        if (a->second.at[i] != b->second.at[i])
            return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE
// Helper for the table of a scene side, which `snapshot_snapshot_row` takes with the row.
static const struct side *row_table_side(enum scene_table table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("scene table without a side");
}
#endif

// Context of the closure of `update_view_geometry`.
struct view_geometry_report {
    struct content_owner_id owner;
    struct i32_x4_x5_option bands;
    struct i32_x4_option guide;
};

// Context of the closure of `update_scroll_geometry`.
struct scroll_geometry_report {
    struct content_owner_id owner;
    struct f32_x4_x3_option values;
};

// owner.rs:6-13
struct scroll_measurement owner_measurement(struct f32_x4_x3 arg0) {
    return (struct scroll_measurement){
        .adjusted = viewport_insets(arg0.at[0]),
        .frame = owner_rect_from(arg0.at[1]),
        .content = owner_rect_from(arg0.at[2]),
    };
}

// owner.rs:15-15
static const struct native_report NO_BANDS = {};

// owner.rs:23-42
struct content_owner_id_u8_pair_option core_engine_core_engine_next_view_geometry(
    struct core_engine_core_engine *self, size_t *cursor) {
    if (host_publication_in_flight(&self->view.status) || host_publication_recovering(&self->view.status))
        return (struct content_owner_id_u8_pair_option){};
    if (!self->session.some)
        return (struct content_owner_id_u8_pair_option){};
    struct state_session *session = &self->session.value;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    for (;;) {
        struct slot_id_u8_pair_option target = state_session_next_view_target(session, cursor);
        if (!target.some)
            break;
        struct slot_id slot = target.value.first;
        uint8_t fields = target.value.second;
        struct u32_option node = node_numbers_held(&self->view.numbers, slot);
        if (!node.some)
            continue;
        const struct scene_item *item = snapshot_snapshot_item(snapshot, node.value);
        if (!item)
            continue;
        uint32_t generation = item->node.generation;
        struct slot_id_option shown =
            state_session_shown_target(session, &self->view.numbers, node.value, generation);
        if (shown.some && slot_id_equal(shown.value, slot))
            return (struct content_owner_id_u8_pair_option){true, {{node.value, generation}, fields}};
    }
    return (struct content_owner_id_u8_pair_option){};
}

// The apply step of `update_view_geometry`, run by `report_geometry`.
static bool view_geometry_apply(void *context, struct publication_state *view, struct state_session *session,
                                struct slot_id slot) {
    const struct view_geometry_report *r = context;
    (void)view;
    return state_session_set_view_geometry(session, slot, r->owner.generation, r->bands, r->guide);
}

// owner.rs:44-66
enum verdict core_engine_core_engine_update_view_geometry(struct core_engine_core_engine *self,
                                                          uint64_t revision, struct content_owner_id owner,
                                                          struct layout_regions regions,
                                                          struct safe_area_insets_option guide) {
    struct i32_x4_x5_option bands = layout_regions_units(&regions);
    if (regions.present && !bands.some)
        return VERDICT_APP_REFUSED;
    struct i32_x4_option guide_units = {};
    if (guide.some) {
        guide_units = env_layout_env_edges_units(viewport_inset_edges(guide.value));
        if (!guide_units.some)
            return VERDICT_APP_REFUSED;
    }
    struct view_geometry_report report = {owner, bands, guide_units};
    return core_engine_core_engine_report_geometry(self, revision, owner, 0, view_geometry_apply, &report);
}

// owner.rs:74-82
struct content_owner_id_u8_scroll_measurement_option_triple_option
core_engine_core_engine_next_acknowledged_scroll_geometry(struct core_engine_core_engine *self,
                                                          size_t *cursor) {
    if (host_publication_in_flight(&self->view.status) || host_publication_recovering(&self->view.status))
        return (struct content_owner_id_u8_scroll_measurement_option_triple_option){};
    return core_engine_core_engine_next_projected_scroll_geometry(self, cursor);
}

// owner.rs:86-116
// The worker pins these identities to its outgoing frame. Reports still require the matching
// revision to have been acknowledged.
struct content_owner_id_u8_scroll_measurement_option_triple_option
core_engine_core_engine_next_projected_scroll_geometry(struct core_engine_core_engine *self, size_t *cursor) {
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    if (core_engine_core_engine_reads_scroll_metrics(self))
        return core_engine_core_engine_next_measured_scroller(self, cursor);
#endif
    if (!self->session.some)
        return (struct content_owner_id_u8_scroll_measurement_option_triple_option){};
    struct state_session *session = &self->session.value;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    for (;;) {
        struct slot_id_u8_u32_f32_x4_x3_pair_option_triple_option target =
            state_session_next_scroll_target(session, cursor);
        if (!target.some)
            break;
        struct slot_id slot = target.value.first;
        uint8_t fields = target.value.second;
        struct u32_f32_x4_x3_pair_option measured = target.value.third;
        struct u32_option node = node_numbers_held(&self->view.numbers, slot);
        if (!node.some)
            continue;
        const struct scene_item *item = snapshot_snapshot_item(snapshot, node.value);
        if (!item)
            continue;
        uint32_t generation = item->node.generation;
        if ((item->node.flags & SCROLLS) != 0) {
            struct slot_id_option shown =
                state_session_shown_target(session, &self->view.numbers, node.value, generation);
            if (shown.some && slot_id_equal(shown.value, slot)) {
                struct scroll_measurement_option prior = {};
                if (measured.some && measured.value.first == generation)
                    prior =
                        (struct scroll_measurement_option){true, owner_measurement(measured.value.second)};
                return (struct content_owner_id_u8_scroll_measurement_option_triple_option){
                    true, {{node.value, generation}, fields, prior}};
            }
        }
    }
    return (struct content_owner_id_u8_scroll_measurement_option_triple_option){};
}

// owner.rs:118-120
bool core_engine_core_engine_reads_scroll_metrics(struct core_engine_core_engine *self) {
    return SCROLL_METRICS
           && slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("stdlib.scrollMetrics"));
}

// owner.rs:125-156
// `scrollMetrics` can name any scroller when an action runs, so the host reports the insets of
// each, with the fields that a resource reads of the same one.
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
struct content_owner_id_u8_scroll_measurement_option_triple_option
core_engine_core_engine_next_measured_scroller(struct core_engine_core_engine *self, size_t *cursor) {
    const uint8_t ADJUSTED = 1;
    if (!self->session.some)
        return (struct content_owner_id_u8_scroll_measurement_option_triple_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    for (;;) {
        const struct scene_item *item = snapshot_snapshot_item_at(snapshot, *cursor);
        if (!item)
            break;
        *cursor += 1;
        uint32_t node = item->node.node;
        uint32_t generation = item->node.generation;
        if ((item->node.flags & SCROLLS) == 0)
            continue;
        struct slot_id_option slot = node_numbers_resolve(&self->view.numbers, &reader, node);
        if (!slot.some)
            continue;
        const struct u32_f32_x4_pair *edges = nullptr;
        if (self->view.measured)
            edges = slot_id_u32_f32_x4_pair_map_get(self->view.measured->insets, slot.value);
        if (edges && edges->first != generation)
            edges = nullptr;
        struct u8_u32_f32_x4_x3_pair_option_pair_option found =
            state_session_scroll_request(session, slot.value);
        struct u8_u32_f32_x4_x3_pair_option_pair request = {};
        if (found.some)
            request = found.value;
        struct scroll_measurement_option prior = {};
        if (edges) {
            struct f32_x4_x3 parts = {};
            if (request.second.some && request.second.value.first == generation)
                parts = request.second.value.second;
            struct f32_x4_x3 values = {{edges->second, parts.at[1], parts.at[2]}};
            prior = (struct scroll_measurement_option){true, owner_measurement(values)};
        }
        struct content_owner_id owner = {node, generation};
        return (struct content_owner_id_u8_scroll_measurement_option_triple_option){
            true, {owner, request.first | ADJUSTED, prior}};
    }
    return (struct content_owner_id_u8_scroll_measurement_option_triple_option){};
}
#endif

// The apply step of `update_scroll_geometry`, run by `report_geometry`.
static bool scroll_geometry_apply(void *context, struct publication_state *view,
                                  struct state_session *session, struct slot_id slot) {
    const struct scroll_geometry_report *r = context;
#if EXACT_CORE_PRODUCT && !EXACT_SCROLL_METRICS
    (void)view;
#endif
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    // A scroller that left its window has no bars around it.
    struct u32_f32_x4_pair edge = {};
    if (r->values.some) {
        edge.first = r->owner.generation;
        edge.second = r->values.value.at[0];
    }
    if (view->measured || r->values.some) {
        if (!view->measured)
            view->measured = NEW(struct state_measured);
        struct slot_id_u32_f32_x4_pair_map *insets = &view->measured->insets;
        struct u32_f32_x4_pair previous = {};
        const struct u32_f32_x4_pair *found = slot_id_u32_f32_x4_pair_map_get(*insets, slot);
        if (found)
            previous = *found;
        const struct u32_f32_x4_pair *old = found ? &previous : nullptr;
        if (r->values.some)
            slot_id_u32_f32_x4_pair_map_put(insets, slot, edge);
        else
            slot_id_u32_f32_x4_pair_map_remove(insets, slot, nullptr);
        if (!owner_insets_equal(old, r->values.some ? &edge : nullptr)) {
            struct slot_id_list gone = {};
            EACH (e, *insets) {
                if (!node_numbers_held(&view->numbers, e->key).some)
                    PUSH(&gone, e->key);
            }
            EACH (key, gone)
                slot_id_u32_f32_x4_pair_map_remove(insets, *key, nullptr);
            publication_state_forget_frames(view);
        }
    }
#endif
    return state_session_set_scroll_geometry(session, slot, r->owner.generation, r->values);
}

// owner.rs:159-204
enum verdict core_engine_core_engine_update_scroll_geometry(struct core_engine_core_engine *self,
                                                            uint64_t revision, struct content_owner_id owner,
                                                            struct scroll_measurement_option sample) {
    struct f32_x4_x3_option values = {};
    if (sample.some) {
        struct f32_x4 edges = viewport_inset_edges(sample.value.adjusted);
        for (size_t i = 0; i < 4; i++) {
            if (!isfinite(edges.at[i]))
                return VERDICT_APP_REFUSED;
        }
        if (!segment_rect_is_valid(sample.value.frame) || !segment_rect_is_valid(sample.value.content))
            return VERDICT_APP_REFUSED;
        values = (struct f32_x4_x3_option){
            true, {{edges, owner_rect_values(sample.value.frame), owner_rect_values(sample.value.content)}}};
    }
    struct scroll_geometry_report report = {owner, values};
    return core_engine_core_engine_report_geometry(self, revision, owner, SCROLLS, scroll_geometry_apply,
                                                   &report);
}

// owner.rs:206-241
static enum verdict core_engine_core_engine_report_geometry(
    struct core_engine_core_engine *self, uint64_t revision, struct content_owner_id owner, uint32_t flags,
    bool (*apply)(void *context, struct publication_state *, struct state_session *, struct slot_id),
    void *context) {
    if (revision == 0 || host_publication_in_flight(&self->view.status)
        || host_publication_recovering(&self->view.status))
        return VERDICT_IDLE;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    const struct scene_item *item = snapshot_snapshot_item(snapshot, owner.node);
    if (revision != snapshot->header.revision || !item || (item->node.flags & flags) != flags
        || item->node.generation != owner.generation)
        return VERDICT_STALE_GENERATION;
    if (!self->session.some)
        return VERDICT_IDLE;
    struct state_session *session = &self->session.value;
    struct slot_id_option slot =
        state_session_shown_target(session, &self->view.numbers, owner.node, owner.generation);
    if (!slot.some)
        return VERDICT_STALE_GENERATION;
    if (!apply(context, &self->view, session, slot.value))
        return VERDICT_IDLE;
    host_publication_changed(&self->view.status, false);
    return VERDICT_ACCEPTED;
}

// owner.rs:244-251
enum verdict core_engine_core_engine_update_owner(struct core_engine_core_engine *self,
                                                  struct content_owner_id owner,
                                                  struct owner_sample_option report) {
#if EXACT_HOST_APPKIT
    if (report.some)
        report.value.safe_area = owner_window_clearance(report.value.safe_area);
#endif
    return core_engine_core_engine_report_owner(self, owner, report, (struct f32_option){},
                                                (struct viewport_controller_margins_option){},
                                                (struct i32_x4_x5_option){}, NO_BANDS);
}

// owner.rs:314-321
enum verdict core_engine_core_engine_update_owner_with_keyboard(struct core_engine_core_engine *self,
                                                                struct content_owner_id owner,
                                                                struct owner_sample_option report,
                                                                float keyboard) {
    return core_engine_core_engine_report_owner(self, owner, report, (struct f32_option){true, keyboard},
                                                (struct viewport_controller_margins_option){},
                                                (struct i32_x4_x5_option){}, NO_BANDS);
}

// owner.rs:370-394
enum verdict core_engine_core_engine_update_controller_native(
    struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample report,
    struct f32_option keyboard, struct viewport_controller_margins minimum, struct layout_regions regions,
    struct native_report chain) {
    if (!native_report_valid(chain))
        return VERDICT_APP_REFUSED;
    struct i32_x4_x5_option bands = layout_regions_units(&regions);
    if (regions.present && !bands.some)
        return VERDICT_APP_REFUSED;
    return core_engine_core_engine_report_owner(
        self, owner, (struct owner_sample_option){true, report}, keyboard,
        (struct viewport_controller_margins_option){true, minimum}, bands, chain);
}

// owner.rs:396-527
enum verdict core_engine_core_engine_report_owner(
    struct core_engine_core_engine *self, struct content_owner_id owner, struct owner_sample_option report,
    struct f32_option keyboard, struct viewport_controller_margins_option minimum,
    struct i32_x4_x5_option regions, struct native_report chain) {
    struct owner_block_option next = {};
    if (report.some) {
        if (report.value.cover > 1)
            return VERDICT_APP_REFUSED;
        struct owner_block_option built =
            owner_block_from_points(report.value.width, report.value.height,
                                    viewport_inset_edges(report.value.safe_area), report.value.cover == 1);
        if (!built.some)
            return VERDICT_APP_REFUSED;
        struct owner_block block = built.value;
        block.regions = regions;
        const struct native_band *first = FIRST(chain.bands);
        struct i32_x2_option bar = first ? native_band_bar_widths(first) : (struct i32_x2_option){};
        if (bar.some)
            block.bar = bar.value;
        if (keyboard.some) {
            if (!isfinite(keyboard.value) || keyboard.value < 0.f || keyboard.value > report.value.height)
                return VERDICT_APP_REFUSED;
            block.keyboard =
                (struct i32_option){true, owner_saturating_units((double)keyboard.value * 64. + 0.5)};
        }
        if (minimum.some) {
            int32_t top = 0;
            struct core_fault fault = {};
            if (!points_point_units(minimum.value.first_section_top, &top, &fault))
                return VERDICT_APP_REFUSED;
            block.first_section_top = top;
            float sides[2] = {minimum.value.left, minimum.value.right};
            for (size_t i = 0; i < 2; i++) {
                if (!isfinite(sides[i]) || sides[i] < 0.f || sides[i] > report.value.width)
                    return VERDICT_APP_REFUSED;
            }
            block.grouped_card_floor = self->host.grouped_card_floor;
            block.minimum_margins =
                (struct i32_x2_option){true,
                                       {{owner_saturating_units((double)sides[0] * 64. + 0.5),
                                         owner_saturating_units((double)sides[1] * 64. + 0.5)}}};
        }
        next = (struct owner_block_option){true, block};
    }
    bool resize_content = false;
    if (keyboard.some) {
        struct keyboard_policy_option policy = core_engine_core_engine_keyboard_policy(self);
        resize_content = !policy.some || policy.value == KEYBOARD_POLICY_RESIZE_CONTENT;
    }
    core_engine_core_engine_drain(self);
    if (!self->session.some)
        return VERDICT_IDLE;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    // The host still shows a mount until it takes the revision that retires it. A turn that
    // retired it may have run before this report, or in the drain above.
    struct slot_id_option slot =
        state_session_shown_target(session, &self->view.numbers, owner.node, owner.generation);
    struct text_node_option row =
        slot.some ? reader_projection_get(&reader, slot.value) : (struct text_node_option){};
    if (!row.some)
        return VERDICT_STALE_GENERATION;
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    bool mounted = properties_properties_string(&row.value.properties, STRING_PROPERTY_NAVIGATION_KEY).some
                   || helpers_is_split_placeholder(&row.value);
#if EXACT_NATIVE
    const struct scene_dialog *dialog_row =
        snapshot_snapshot_row(row_table_side(SCENE_TABLE_DIALOG), snapshot, owner.node);
    bool dialog = dialog_row && (dialog_row->kind == 1 || dialog_row->kind == 3);
    mounted = mounted || dialog || (!next.some && state_session_has_content_owner(session, slot.value))
              || payloads_controller_child(snapshot, owner.node);
#else
    bool dialog = false;
#endif
    if (!mounted || !row.value.layout.some || !row.value.layout.value.parent.some) {
#if CORE_ENGINE_NAMES_ISSUERS
        self->log.measure_error = (struct slice_option){
            true,
            format("node {} is not a mounted route, dialog or pane; report its controller", owner.node)};
#endif
        return VERDICT_APP_REFUSED;
    }
    uint64_t epoch = reader_projection_epoch(&reader);
    struct u32_option modal_route = publication_state_owner_modal_route(&self->view, snapshot, owner.node);
#if EXACT_NATIVE
    // A transparent bar releases only the top edge of a bound scroller.
    const struct chrome *bar =
        minimum.some ? snapshot_snapshot_row(row_table_side(SCENE_TABLE_CHROME), snapshot, owner.node)
                     : nullptr;
    struct bool_option_slot_id_option_pair binding = publish_scroll_binding(&reader, bar);
#else
    struct bool_option_slot_id_option_pair binding = {};
#endif
    bool changed = false;
    struct core_verdict error = {};
    if (!state_session_update_owner(session, slot.value, next, modal_route, resize_content, binding, dialog,
                                    &changed, &error)) {
        core_engine_core_engine_explain_measure(self, (struct action_fault_u32_event_error_trap){
                                                          .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                          .core = error,
                                                      });
        return VERDICT_COMMIT_REFUSED;
    }
    bool moved = state_session_reads_native_chain(session)
                 && state_session_set_native_chain(session, slot.value, chain);
    if (!moved && changed) {
        struct reader_projection after = state_session_reader(session);
        moved = reader_projection_epoch(&after) != epoch || state_session_reads_geometry(session);
    }
    if (!moved)
        return VERDICT_IDLE;
    host_publication_changed(&self->view.status, false);
    return VERDICT_ACCEPTED;
}
