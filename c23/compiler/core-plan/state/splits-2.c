// engine/core-plan/src/state/splits.rs
#include "../core-plan.h"

#define SPLITS_DESKTOP false

// A layout width of a column's logical pixels, saturated to the range of an `i32`.
static int32_t splits_units(uint32_t px) {
    uint32_t units = px > UINT32_MAX / 64 ? UINT32_MAX : px * 64;
    return units > INT32_MAX ? INT32_MAX : (int32_t)units;
}

// A folded desktop column retains its zero width. A compact visit has no
// projected bounds and must regain its authored layout.
static bool splits_hidden(struct pane_bounds_option bounds) {
    return bounds.some && bounds.value.width == 0;
}

static bool splits_is_auto(struct value_style_value value) {
    return value_style_value_equal(value, (struct value_style_value){VALUE_STYLE_VALUE_AUTO});
}

static bool splits_is_length_zero(struct value_style_value value) {
    return value_style_value_equal(value, (struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = 0});
}

// A fit detent measures the content. Feeding its current sheet height back
// as a constraint would lock that measurement to the last selected stop.
static bool update_owner_intrinsic_height(struct state_session *self, struct slot_id slot,
                                          struct owner_block_option owner, struct u32_option modal_route,
                                          const struct saved_pane *pane) {
    if (!owner.some || !modal_route.some
        || !splits_route_uses_fit_content_detent(self->plan, modal_route.value))
        return false;
    const struct computed_style *style = core_session_computed_style(&self->core, slot);
    if (!owner.value.minimum_margins.some || !style)
        return true;
    // After the first report the controller supplies the pinned height.
    bool pinned = pane->owner.some && !pane->intrinsic_height;
    bool pinned_fit = splits_is_length_zero(style->insets.at[2]) && (pinned || splits_is_auto(style->height));
    return !pinned_fit;
}

// An earlier report covers the position that the app wrote.
static bool update_owner_boxed(struct state_session *self, struct slot_id slot,
                               struct owner_block_option owner, struct u32_option modal_route,
                               const struct saved_pane *pane) {
    if (modal_route.some || !owner.some || !owner.value.minimum_margins.some)
        return false;
    struct reader_projection reader = state_session_reader(self);
    struct text_node_option row = reader_projection_get(&reader, slot);
    if (!row.some
        || !properties_properties_string(&row.value.properties, STRING_PROPERTY_NAVIGATION_KEY).some)
        return false;
    const struct computed_style *style = core_session_computed_style(&self->core, slot);
    if (!style)
        return false;
    bool out;
    if (!pane->owner.some) {
        out = style->position == 2;
    } else if (pane->props.at[0].some) {
        struct style_operand keyword = {STYLE_OPERAND_VALUE,
                                        .value = {VALUE_STYLE_VALUE_KEYWORD, .keyword = 2}};
        out = style_operand_equal(&pane->props.at[0].value, &keyword);
    } else {
        out = pane->policy.boxed;
    }
    return out && !splits_is_auto(style->insets.at[2]) && !pane->props.at[8].some
           && (pane->policy.boxed || splits_is_auto(style->limits.at[1].at[1]));
}

struct update_owner_turn {
    struct saved_pane *pane;
    struct slot_id slot;
    struct value_style_value_option_x9 previous;
};

static bool update_owner_turn_action(void *context, struct core_turn *turn, struct core_fault *error) {
    struct update_owner_turn *call = context;
    TRY(saved_pane_apply(call->pane, turn, call->slot, call->previous, error));
    TRY(saved_pane_stand(call->pane, turn, call->slot, error));
    return core_turn_set_owner(turn, call->slot, saved_pane_holder(call->pane),
                               saved_pane_container(call->pane), error);
}

// Stage one mounted route's allocation in the same transaction as layout.
// splits.rs:448-525
bool state_session_update_owner(struct state_session *self, struct slot_id slot,
                                struct owner_block_option owner, struct u32_option modal_route,
                                bool resize_content, struct bool_option_slot_id_option_pair binding,
                                bool dialog, bool *out, struct core_verdict *error) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state) {
        *out = false;
        return true;
    }
    struct saved_pane pane = {};
    struct saved_pane *saved_now = slot_id_saved_pane_map_get(state->split_saved_styles.saved, slot);
    if (saved_now)
        pane = saved_pane_clone(saved_now);
    bool intrinsic_height = update_owner_intrinsic_height(self, slot, owner, modal_route, &pane);
    bool boxed = update_owner_boxed(self, slot, owner, modal_route, &pane);
    struct owner_policy policy = {
        .dialog = dialog,
        .resize_content = resize_content,
        .scroll_bar = binding.first,
        .ignored = state_session_ignored_edges(self, slot),
        .boxed = boxed,
    };
    if (owner.some)
        owner.value = owner_block_with_title_scroll(owner.value, binding.second);
    struct value_style_value_option_x9 previous = saved_pane_overrides(&pane);
    bool policy_changed = !owner_policy_equal(pane.policy, policy);
    bool reboxed = pane.policy.boxed != boxed;
    bool changed =
        saved_pane_set_owner(&pane, owner, policy) || reboxed || pane.intrinsic_height != intrinsic_height;
    if (changed) {
        pane.intrinsic_height = intrinsic_height;
        struct update_owner_turn call = {&pane, slot, previous};
        if (!core_session_turn_unit(&self->core, update_owner_turn_action, &call, error))
            return false;
    } else if (!policy_changed) {
        *out = false;
        return true;
    }
    struct slot_id_saved_pane_map *saved = &mounted_state_as_mut(&self->state)->split_saved_styles.saved;
    if (!saved_pane_container(&pane).some && !pane.covered)
        slot_id_saved_pane_map_remove(saved, slot, nullptr);
    else
        slot_id_saved_pane_map_put(saved, slot, pane);
    *out = changed;
    return true;
}

// splits.rs:527-547
bool state_session_set_native_chain(struct state_session *self, struct slot_id slot,
                                    struct native_report entries) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct saved_pane *pane =
        state ? slot_id_saved_pane_map_get(state->split_saved_styles.saved, slot) : nullptr;
    if (!pane)
        return false;
    struct native_report previous = {};
    if (pane->chain.some)
        previous = native_snapshot_report(&pane->chain.value);
    if (!pane->owner.some || native_report_equal(&previous, &entries))
        return false;
    pane->chain = native_report_snapshot(entries);
    return true;
}

// splits.rs:549-565
const struct native_snapshot *state_session_native_chain(struct state_session *self, struct slot_id slot,
                                                         const struct native_snapshot *document) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return nullptr;
    const struct slot_id_saved_pane_map saved = state->split_saved_styles.saved;
    struct slot_id id = slot;
    for (;;) {
        const struct saved_pane *pane = slot_id_saved_pane_map_get(saved, id);
        if (pane && pane->owner.some)
            return pane->chain.some ? &pane->chain.value : nullptr;
        struct layout_seam_rect_slot_id_option_pair_option geometry =
            core_session_geometry_box(&self->core, id);
        if (!geometry.some)
            return nullptr;
        if (!geometry.value.second.some)
            return document;
        id = geometry.value.second.value;
    }
}

// Scroll clearance honors the port's own ignored edges. Keep physical
// safe-area measurements intact for env() and local_safe_area().
// splits.rs:574-583
struct i32_x4_i32_x4_i64_i32_option_tuple_option state_session_port_observation(
    struct state_session *self, struct slot_id slot, struct owner_block_option document) {
    struct owner_frame_option frame = state_session_owner_frame(self, slot, document);
    if (!frame.some || !frame.value.owner.some)
        return (struct i32_x4_i32_x4_i64_i32_option_tuple_option){};
    uint8_t ignored = state_session_ignored_edges(self, slot);
    if (!frame.value.safe.some)
        return (struct i32_x4_i32_x4_i64_i32_option_tuple_option){};
    return (struct i32_x4_i32_x4_i64_i32_option_tuple_option){
        true, owner_block_port_terms(&frame.value.owner.value, frame.value.rect, frame.value.safe.value,
                                     ignored, frame.value.consumed)};
}

// splits.rs:585-627
struct owner_frame_option state_session_owner_frame(struct state_session *self, struct slot_id slot,
                                                    struct owner_block_option document) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct owner_frame_option){};
    const struct slot_id_saved_pane_map saved = state->split_saved_styles.saved;
    struct slot_id id = slot;
    struct layout_seam_rect_slot_id_option_pair_option geometry = core_session_geometry_box(&self->core, id);
    if (!geometry.some)
        return (struct owner_frame_option){};
    struct layout_seam_rect bounds = geometry.value.first;
    struct slot_id_option parent = geometry.value.second;
    int64_t width = bounds.width, height = bounds.height;
    int64_t x = 0, y = 0;
    bool consumed = false;
    struct padding_path path = {};
    for (;;) {
        x += bounds.x;
        y += bounds.y;
        const struct saved_pane *pane = slot_id_saved_pane_map_get(saved, id);
        struct owner_block_option reported = pane ? saved_pane_holder(pane) : (struct owner_block_option){};
        if (reported.some || !parent.some) {
            struct owner_block_option owner = reported.some ? reported : document;
            struct i64_x4 rect = {.at = {x, y, width, height}};
            struct i32_x4_option safe = padding_path_observed(path, owner, consumed, rect);
            return (struct owner_frame_option){
                true, {.owner = owner, .rect = rect, .consumed = consumed, .safe = safe}};
        }
        id = parent.value;
        geometry = core_session_geometry_box(&self->core, id);
        if (!geometry.some)
            return (struct owner_frame_option){};
        bounds = geometry.value.first;
        parent = geometry.value.second;
        struct extended_option extended = core_session_layout_extended(&self->core, id);
        consumed |= extended.some && extended_scroll(&extended.value).some;
        if (!consumed) {
            const struct computed_style *style = core_session_computed_style(&self->core, id);
            struct i32_x4_option edges =
                style ? computed_style_safe_area_reservation(style) : (struct i32_x4_option){};
            if (edges.some)
                padding_path_push(&path, (struct i64_x2){{x, y}}, bounds.width, bounds.height, edges.value);
        }
    }
}

// A nested split uses the nearest outlet, which need not be the primary one.
// splits.rs:638-646
struct slot_id_option splits_enclosing_outlet(const struct core_turn *turn, struct slot_id id,
                                              struct slot_id_list outlets) {
    for (struct slot_id_option parent = core_turn_layout_parent(turn, id); parent.some;
         parent = core_turn_layout_parent(turn, id)) {
        EACH (outlet, outlets)
            if (slot_id_equal(*outlet, parent.value))
                return parent;
        id = parent.value;
    }
    return (struct slot_id_option){};
}

struct covered_top_key {
    struct slot_id outlet;
    struct u64_option sheet;
};

static int covered_top_order(const void *a, const void *b) {
    const struct covered_top_key *x = a, *y = b;
    int order = slot_id_order(&x->outlet, &y->outlet);
    if (order)
        return order;
    if (x->sheet.some != y->sheet.some)
        return x->sheet.some ? 1 : -1;
    return x->sheet.some ? u64_order(&x->sheet.value, &y->sheet.value) : 0;
}

struct covered_place {
    size_t at;
    struct u64_option sheet;
};

MAP(covered_places, uint64_t, struct covered_place, u64_order);
MAP(covered_tops, struct covered_top_key, size_t, covered_top_order);

// The sheet that a page is shown in, given the sheet of the page before it.
static struct u64_option covered_sheet_of(const struct plan *plan, const struct projected_visit *page,
                                          bool sheets, struct u64_option previous) {
    switch (page->presentation) {
    case STACK_PRESENTATION_SHEET:
        if (sheets && splits_opens_sheet(plan, page->route))
            return page->modal_group;
        break;
    // AppKit shows it in the window of the page below, which can be a sheet.
    case STACK_PRESENTATION_FULL_SCREEN:
        if (EXACT_HOST_APPKIT)
            return previous;
        break;
    case STACK_PRESENTATION_PUSH:
        if (page->modal_group.some)
            return previous;
        break;
    default:
        break;
    }
    return (struct u64_option){};
}

// A page in the main window also covers the sheets that opened before it.
static bool covered_is_under(const struct covered_tops *tops, struct slot_id outlet,
                             const struct covered_place *place) {
    const size_t *own = covered_tops_get(*tops, (struct covered_top_key){outlet, place->sheet});
    const size_t *main = covered_tops_get(*tops, (struct covered_top_key){outlet, {}});
    return !(own && *own == place->at) || (main && *main > place->at);
}

// Whether each page is below another. On top is the last mounted page of the selected stack in
// each outlet and, on a host with sheets, the last page of each, whose presenter stays in
// place below it.
// splits.rs:651-689
struct bool_list splits_covered_pages(const struct plan *plan, const struct router *router,
                                      struct projected_visit_list projected,
                                      struct slot_id_u64_slot_id_triple_list pages, bool sheets) {
    size_t start = 0;
    EACH (tab, router->tabs) {
        if (slice_equal(tab->name, router->tab))
            break;
        start += tab->stack.count;
    }
    size_t end = start;
    EACH (tab, router->tabs) {
        if (slice_equal(tab->name, router->tab)) {
            end += tab->stack.count;
            break;
        }
    }
    struct covered_places places = {};
    struct u64_option sheet = {};
    for (uint32_t at = 0; at < projected.count; at++) {
        const struct projected_visit *page = &projected.at[at];
        sheet = covered_sheet_of(plan, page, sheets, sheet);
        covered_places_put(&places, page->visit_id, (struct covered_place){at, sheet});
    }
    struct covered_tops tops = {};
    for (uint32_t i = 0; i < pages.count; i++) {
        const struct slot_id_u64_slot_id_triple *page = &pages.at[i];
        const struct covered_place *place = covered_places_get(places, page->second);
        if (!place || place->at < start || place->at >= end)
            continue;
        bool fresh;
        size_t *top = covered_tops_entry(&tops, (struct covered_top_key){page->third, place->sheet}, &fresh);
        if (fresh || place->at > *top)
            *top = place->at;
    }
    struct bool_list covered = {};
    for (uint32_t i = 0; i < pages.count; i++) {
        const struct slot_id_u64_slot_id_triple *page = &pages.at[i];
        const struct covered_place *place = covered_places_get(places, page->second);
        PUSH(&covered, place && covered_is_under(&tops, page->third, place));
    }
    return covered;
}

// The style properties of a pane, in the order of the Rust table: POSITION, TOP, LEFT, RIGHT,
// BOTTOM, BOX_SIZING, WIDTH, HEIGHT, MAX_HEIGHT.
static const struct style_prop_id PANE_PROPS_AT[] = {
    {.value = 14}, {.value = 19}, {.value = 22}, {.value = 20}, {.value = 21},
    {.value = 12}, {.value = 1},  {.value = 2},  {.value = 35},
};
// splits.rs:691-701
const struct style_prop_id_list PANE_PROPS = {(void *)PANE_PROPS_AT, 9, 0};

// splits.rs:711-726
struct pane_bounds_option splits_projected_bounds(struct column_rect column) {
    // AppKit and the desktop painter mount the entry directly in the outlet.
    // UIKit and Android place a column container and lay out its child locally.
    // A pane that the person has hidden keeps its bounds, and with them its scroll position.
    if (!(column.width_px > 0 || SPLITS_DESKTOP))
        return (struct pane_bounds_option){};
    return (struct pane_bounds_option){
        true,
        {
            .left = (EXACT_HOST_APPKIT || SPLITS_DESKTOP) ? splits_units(column.x_px) : 0,
            .width = splits_units(column.width_px),
            .height = {},
            .clear = false,
        }};
}

// splits.rs:728-757
bool splits_set_pane_bounds(struct core_turn *turn, struct slot_id_saved_pane_map *saved, struct slot_id slot,
                            struct pane_bounds_option bounds, struct i32_option compact_width, bool covered,
                            struct core_fault *error) {
    if (!bounds.some && !compact_width.some && !covered && !slot_id_saved_pane_map_has(*saved, slot))
        return true;
    bool fresh;
    struct saved_pane *pane = slot_id_saved_pane_map_entry(saved, slot, &fresh);
    struct value_style_value_option_x9 previous = saved_pane_overrides(pane);
    struct i32_i32_option_pair_option previous_size = saved_pane_container(pane);
    if (SPLITS_DESKTOP && splits_hidden(pane->bounds) != splits_hidden(bounds))
        TRY(core_turn_set_covered(turn, slot, splits_hidden(bounds), error));
    pane->bounds = bounds;
    pane->compact_width = compact_width;
    pane->covered = covered;
    if (!i32_i32_option_pair_option_equal(saved_pane_container(pane), previous_size))
        TRY(core_turn_set_owner(turn, slot, saved_pane_holder(pane), saved_pane_container(pane), error));
    TRY(saved_pane_apply(pane, turn, slot, previous, error));
    TRY(saved_pane_stand(pane, turn, slot, error));
    if (!saved_pane_container(pane).some && !pane->covered)
        slot_id_saved_pane_map_remove(saved, slot, nullptr);
    return true;
}
