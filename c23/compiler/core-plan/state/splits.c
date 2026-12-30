// engine/core-plan/src/state/splits.rs
#include "../core-plan.h"

// splits.rs:691-701
static struct style_prop_id pane_prop(size_t i) {
    const struct style_prop_id props[9] = {
        STYLE_PROP_ID_POSITION, STYLE_PROP_ID_TOP,    STYLE_PROP_ID_LEFT,
        STYLE_PROP_ID_RIGHT,    STYLE_PROP_ID_BOTTOM, STYLE_PROP_ID_BOX_SIZING,
        STYLE_PROP_ID_WIDTH,    STYLE_PROP_ID_HEIGHT, STYLE_PROP_ID_MAX_HEIGHT,
    };
    return props[i];
}
static struct value_style_value_option splits_keyword(uint16_t keyword) {
    return (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = keyword}};
}

static struct value_style_value_option splits_length(int32_t length) {
    return (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_LENGTH, .length = length}};
}

static struct value_style_value_option splits_auto(void) {
    return (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_AUTO}};
}

// `StyleOperand::Value(value)` for a present value, and `None` otherwise.
static struct style_operand_option splits_operand(struct value_style_value_option value) {
    if (!value.some)
        return (struct style_operand_option){};
    return (struct style_operand_option){true, {.kind = STYLE_OPERAND_VALUE, .value = value.value}};
}

static bool splits_is_keyword(struct style_operand_option operand, uint16_t keyword) {
    return operand.some && operand.value.kind == STYLE_OPERAND_VALUE
           && operand.value.value.kind == VALUE_STYLE_VALUE_KEYWORD && operand.value.value.keyword == keyword;
}

// splits.rs:36-40
struct slice_list splits_detents(const struct plan *plan, uint32_t route_one_based) {
    if (!route_one_based || route_one_based - 1 >= plan->routes.count)
        return (struct slice_list){};
    return plan_sheet_stops(plan, &plan->routes.at[route_one_based - 1]);
}

// splits.rs:42-44
bool splits_route_uses_fit_content_detent(const struct plan *plan, uint32_t route_one_based) {
    struct slice_list stops = splits_detents(plan, route_one_based);
    EACH (stop, stops)
        if (slice_is(*stop, "fit-content"))
            return true;
    return false;
}

// splits.rs:47-49
bool splits_opens_sheet(const struct plan *plan, uint32_t route) {
    // Android draws a modal route without heights in the main window, over the pages below.
    return !EXACT_ANDROID_CANVAS || splits_detents(plan, route).count > 0;
}

// splits.rs:77-82
uint8_t owner_policy_reserved(struct owner_policy self, bool cover) {
    uint8_t container = cover ? 0 : 15;
    uint8_t top = self.scroll_bar.some && self.scroll_bar.value;
    uint8_t keyboard = self.resize_content ? 16 : 0;
    return (uint8_t)(((container & ~top) | keyboard) & ~self.ignored);
}

// splits.rs:86-102
bool saved_pane_set_owner(struct saved_pane *self, struct owner_block_option owner,
                          struct owner_policy policy) {
    self->policy = policy;
    if (owner.some)
        owner.value.reserved = owner_policy_reserved(policy, owner.value.cover);
    if (owner_block_option_equal(self->owner, owner))
        return false;
    self->owner = owner;
    if (!owner.some)
        self->chain = (struct native_snapshot_option){};
    if (owner.some)
        self->clearance = owner_block_clearance(&owner.value);
    return true;
}

// splits.rs:104-116
struct owner_policy_option saved_pane_changed_policy(const struct saved_pane *self,
                                                     const struct core_turn *turn, struct slot_id slot) {
    if (!self->owner.some)
        return (struct owner_policy_option){};
    struct owner_policy next = self->policy;
    if (next.scroll_bar.some) {
        struct bool_option staged = core_turn_staged_transparent_bar(turn, slot);
        if (staged.some)
            next.scroll_bar = staged;
    }
    struct style_operand_option safe_area = core_turn_inline_style_value(turn, slot, STYLE_PROP_ID_SAFE_AREA);
    if (safe_area.some && safe_area.value.kind == STYLE_OPERAND_VALUE
        && safe_area.value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        next.ignored = (uint8_t)safe_area.value.value.keyword;
    if (owner_policy_equal(next, self->policy))
        return (struct owner_policy_option){};
    return (struct owner_policy_option){true, next};
}

// splits.rs:119-131
struct owner_block_option saved_pane_holder(const struct saved_pane *self) {
    if (self->owner.some)
        return self->owner;
    if (!self->bounds.some || !self->bounds.value.clear)
        return (struct owner_block_option){};
    struct pane_bounds sheet = self->bounds.value;
    struct owner_block block = {};
    block.size = (struct constraints){sheet.width, sheet.height.some ? sheet.height.value : 0};
    return (struct owner_block_option){true, block};
}

// splits.rs:134-146
struct i32_i32_i32_i32_option_tuple_option saved_pane_allocation(const struct saved_pane *self) {
    if (self->owner.some) {
        const struct owner_block *owner = &self->owner.value;
        int32_t top = self->clearance.at[0], right = self->clearance.at[1];
        int32_t bottom = self->clearance.at[2], left = self->clearance.at[3];
        struct i32_option height = {!self->intrinsic_height, owner->size.height - top - bottom};
        struct i32_i32_i32_i32_option_tuple tuple = {left, top, owner->size.width - left - right, height};
        return (struct i32_i32_i32_i32_option_tuple_option){true, tuple};
    }
    if (!self->bounds.some)
        return (struct i32_i32_i32_i32_option_tuple_option){};
    struct pane_bounds bounds = self->bounds.value;
    struct i32_i32_i32_i32_option_tuple tuple = {bounds.left, 0, bounds.width, bounds.height};
    return (struct i32_i32_i32_i32_option_tuple_option){true, tuple};
}

// splits.rs:148-152
struct i32_i32_option_pair_option saved_pane_container(const struct saved_pane *self) {
    struct i32_i32_i32_i32_option_tuple_option allocation = saved_pane_allocation(self);
    if (allocation.some) {
        struct i32_i32_option_pair pair = {allocation.value.third, allocation.value.fourth};
        return (struct i32_i32_option_pair_option){true, pair};
    }
    if (self->compact_width.some) {
        struct i32_i32_option_pair pair = {self->compact_width.value, (struct i32_option){}};
        return (struct i32_i32_option_pair_option){true, pair};
    }
    return (struct i32_i32_option_pair_option){};
}

// splits.rs:154-178
struct value_style_value_option_x9 saved_pane_overrides(const struct saved_pane *self) {
    // A dialog already has a separate solver viewport. Keep its authored size.
    struct value_style_value_option_x9 out = {};
    if (self->policy.dialog)
        return out;
    struct i32_i32_i32_i32_option_tuple_option allocation = saved_pane_allocation(self);
    if (!allocation.some)
        return out;
    int32_t x = allocation.value.first, y = allocation.value.second;
    int32_t width = allocation.value.third;
    struct i32_option height = allocation.value.fourth;
    out.at[0] = splits_keyword(2);
    out.at[1] = splits_length(y);
    out.at[2] = splits_length(x);
    out.at[3] = splits_auto();
    // The explicit height and top already constrain a mounted sheet. Leave
    // its authored bottom live so a reactive change to auto is observable.
    if (height.some && !(self->owner.some && self->owner.value.minimum_margins.some))
        out.at[4] = splits_auto();
    out.at[5] = splits_keyword(1);
    out.at[6] = splits_length(width);
    if (height.some)
        out.at[7] = self->policy.boxed ? splits_auto() : splits_length(height.value);
    if (height.some && self->policy.boxed)
        out.at[8] = splits_length(height.value);
    return out;
}

// splits.rs:180-202
bool saved_pane_apply(struct saved_pane *self, struct core_turn *turn, struct slot_id slot,
                      struct value_style_value_option_x9 previous, struct core_fault *error) {
    struct value_style_value_option_x9 next = saved_pane_overrides(self);
    for (size_t i = 0; i < 9; i++) {
        struct style_prop_id prop = pane_prop(i);
        if (!previous.at[i].some && !next.at[i].some)
            continue;
        // Retain reactive writes made while the host controlled this property.
        struct style_operand_option live = core_turn_inline_style_value(turn, slot, prop);
        if (!previous.at[i].some || !style_operand_option_equal(live, splits_operand(previous.at[i])))
            self->props.at[i] = live;
        struct style_operand_option value = next.at[i].some ? splits_operand(next.at[i]) : self->props.at[i];
        if (!style_operand_option_equal(live, value)
            && !core_turn_set_style_value(turn, slot, prop, value, error))
            return false;
    }
    return true;
}

// splits.rs:205-210
bool saved_pane_stand(const struct saved_pane *self, struct core_turn *turn, struct slot_id slot,
                      struct core_fault *error) {
    struct style_operand_option own = core_turn_inline_style_value(turn, slot, STYLE_PROP_ID_POSITION);
    bool placed = self->policy.dialog || saved_pane_allocation(self).some || splits_is_keyword(own, 2)
                  || splits_is_keyword(own, 4);
    return core_turn_set_aside(turn, slot, self->covered && !placed, error);
}

// splits.rs:212-220
bool saved_pane_overwritten(const struct saved_pane *self, const struct core_turn *turn,
                            struct slot_id slot) {
    struct value_style_value_option_x9 overrides = saved_pane_overrides(self);
    for (size_t i = 0; i < 9; i++)
        if (overrides.at[i].some
            && !style_operand_option_equal(core_turn_inline_style_value(turn, slot, pane_prop(i)),
                                           splits_operand(overrides.at[i])))
            return true;
    return false;
}

// splits.rs:246-253
bool splits_asks_width(const struct plan *plan) {
    EACH (b, plan->bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_SPLIT))
            continue;
        struct slice_option value = native_tables_literal_string(plan, b->expr);
        if (!(value.some && (slice_is(value.value, "none") || slice_is(value.value, "placeholder"))))
            return true;
    }
    return false;
}

// splits.rs:258-261
struct owner_block_option_bool_pair pane_style_state_pane(const struct pane_style_state *self,
                                                          struct slot_id id) {
    struct saved_pane *pane = slot_id_saved_pane_map_get(self->saved, id);
    return (struct owner_block_option_bool_pair){pane ? pane->owner : (struct owner_block_option){},
                                                 pane && pane->covered};
}

// splits.rs:264-269
bool pane_style_state_stack_changed(const struct pane_style_state *self, const struct core_turn *turn,
                                    struct viewport_geometry_option geom) {
    if (!self->deep)
        return false;
    if (core_turn_pane_mounted(turn))
        return true;
    if (geom.some && viewport_geometry_width_class(geom.value) != self->width)
        return true;
    EACH (page, self->tops)
        if (!core_turn_is_live(turn, *page))
            return true;
    return false;
}

// splits.rs:272-277
bool pane_style_state_plain(const struct pane_style_state *self, const struct plan *plan) {
    if (plan->route_splits.count || self->modal_bounds.count || self->requests)
        return false;
    EACH (entry, self->saved)
        if (entry->value.bounds.some)
            return false;
    return true;
}

// splits.rs:280-286
bool pane_style_state_any_saved_pane_overwritten(const struct pane_style_state *self,
                                                 const struct core_turn *turn) {
    EACH (entry, self->saved)
        if (!core_turn_layout_parent(turn, entry->key).some
            || saved_pane_overwritten(&entry->value, turn, entry->key)
            || saved_pane_changed_policy(&entry->value, turn, entry->key).some)
            return true;
    return false;
}

// splits.rs:290-302
struct viewport_geometry splits_hide_panes(const struct plan *plan, struct viewport_geometry geom,
                                           const struct plan_value *(*value)(void *context, uint32_t),
                                           void *context) {
    if (PANES) {
        uint32_t rows = 0;
        struct size_u32_pair_list panes = plan_pane_slots(plan);
        EACH (pane, panes) {
            const struct plan_value *shown;
            if (pane->first < 32 && (shown = value(context, pane->second)) && shown->kind == PLAN_VALUE_BOOL
                && shown->bool_)
                rows |= 1u << pane->first;
        }
        viewport_geometry_hide_panes(&geom, rows);
    }
    return geom;
}

struct state_hide_context {
    const struct state_state *self;
    const struct size_plan_value_map *changes;
};

static const struct plan_value *state_state_hide_value(void *context, uint32_t slot) {
    const struct state_hide_context *hide = context;
    size_t at = slot;
    struct plan_value *change = size_plan_value_map_get(*hide->changes, at);
    if (change)
        return change;
    if (at < hide->self->graph.slots.count)
        return &hide->self->graph.slots.at[at].value;
    return nullptr;
}

// splits.rs:305-316
struct viewport_geometry state_state_hide_panes(struct state_state *self, const struct plan *plan,
                                                struct viewport_geometry geom,
                                                struct size_plan_value_map changes) {
    struct state_hide_context hide = {self, &changes};
    return splits_hide_panes(plan, geom, state_state_hide_value, &hide);
}

static const struct plan_value *state_session_hide_value(void *context, uint32_t slot) {
    return state_session_slot(context, slot);
}

// splits.rs:321-323
struct viewport_geometry state_session_hide_panes(struct state_session *self, struct viewport_geometry geom) {
    return splits_hide_panes(self->plan, geom, state_session_hide_value, self);
}

// splits.rs:327-339
struct u32_action_fault_u32_event_error_trap_result_option state_session_hide_pane(struct state_session *self,
                                                                                   size_t row, bool hidden,
                                                                                   struct f64_option now) {
    struct size_u32_pair_list panes = plan_pane_slots(self->plan);
    struct size_u32_pair *pane = nullptr;
    EACH (candidate, panes)
        if (candidate->first == row) {
            pane = candidate;
            break;
        }
    if (!pane)
        return (struct u32_action_fault_u32_event_error_trap_result_option){};
    uint32_t slot = pane->second;
    struct plan_value value = {.kind = PLAN_VALUE_BOOL, .bool_ = hidden};
    const struct plan_value *current = state_session_slot(self, slot);
    if (current && current->kind == PLAN_VALUE_BOOL && current->bool_ == hidden)
        return (struct u32_action_fault_u32_event_error_trap_result_option){};
    struct u32_action_fault_u32_event_error_trap_result result = {};
    struct action_fault_u32_event_error_trap error = {};
    result.ok = state_session_write_slot(self, slot, value, now, &error);
    if (result.ok)
        result.value = slot;
    else
        result.error = error;
    return (struct u32_action_fault_u32_event_error_trap_result_option){true, result};
}

// splits.rs:341-343
struct stack_presentation_option state_session_presentation_request(struct state_session *self,
                                                                    uint64_t visit) {
    struct requests *requests = state_session_requests(self);
    if (!requests)
        return (struct stack_presentation_option){};
    struct pane_request *request = u64_pane_request_map_get(requests->by_visit, visit);
    if (!request)
        return (struct stack_presentation_option){};
    return request->presentation;
}

// splits.rs:346-354
struct split_panes state_session_split_panes(struct state_session *self, struct core_route_routes *routes) {
    struct requests *requests = state_session_requests(self);
    struct u64_pane_request_map_option by_visit = {};
    if (requests)
        by_visit = (struct u64_pane_request_map_option){true, requests->by_visit};
    return (struct split_panes){core_route_routes_splits(routes), by_visit};
}

// splits.rs:358-361
bool state_session_pane_requests_changed(struct state_session *self) {
    struct requests *requests = state_session_requests(self);
    return requests && requests->changed;
}

// splits.rs:363-367
void state_session_pane_requests_projected(struct state_session *self) {
    struct requests *requests = state_session_requests(self);
    if (requests)
        requests->changed = false;
}

// splits.rs:369-372
struct requests *state_session_requests(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    return state ? state->split_saved_styles.requests : nullptr;
}

// splits.rs:374-378
uint8_t state_session_ignored_edges(struct state_session *self, struct slot_id slot) {
    const struct computed_style *style = core_session_computed_style(&self->core, slot);
    if (!style)
        return 0;
    return (uint8_t)computed_style_safe_area_policy(style).first;
}

// splits.rs:381-386
bool state_session_has_content_owner(struct state_session *self, struct slot_id slot) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return false;
    struct saved_pane *pane = slot_id_saved_pane_map_get(state->split_saved_styles.saved, slot);
    return pane && pane->owner.some;
}

struct coverage_update {
    struct slot_id slot;
    struct saved_pane pane;
    bool resize;
    struct value_style_value_option_x9 previous;
};

LIST(coverage_update_list, struct coverage_update);

struct coverage_turn {
    struct slot_id_list leaving;
    struct slot_id_list entering;
    struct coverage_update_list *updates;
};

static bool coverage_turn_body(void *context, struct core_turn *turn, struct core_fault *error) {
    struct coverage_turn *coverage = context;
    EACH (id, coverage->leaving)
        if (!core_turn_set_covered(turn, *id, false, error))
            return false;
    EACH (id, coverage->entering)
        if (!core_turn_set_covered(turn, *id, true, error))
            return false;
    EACH (update, *coverage->updates) {
        if (!update->resize)
            continue;
        if (!saved_pane_apply(&update->pane, turn, update->slot, update->previous, error))
            return false;
        if (!core_turn_set_owner(turn, update->slot, update->pane.owner, saved_pane_container(&update->pane),
                                 error))
            return false;
    }
    return true;
}

// splits.rs:390-445
bool state_session_set_navigation_coverage(struct state_session *self, struct slot_id_list leaving,
                                           struct slot_id_list entering,
                                           struct slot_id_bool_option_slot_id_option_triple_list bars,
                                           bool *out, struct core_verdict *error) {
    struct coverage_update_list updates = {};
    bool changed = leaving.count || entering.count;
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (state) {
        EACH (bar, bars) {
            struct saved_pane *pane = slot_id_saved_pane_map_get(state->split_saved_styles.saved, bar->first);
            if (!pane || !pane->owner.some || !pane->owner.value.minimum_margins.some)
                continue;
            const struct owner_block *owner = &pane->owner.value;
            if (bool_option_equal(pane->policy.scroll_bar, bar->second)
                && (owner->first_section_top != 0 || slot_id_option_equal(owner->title_scroll, bar->third)))
                continue;
            struct saved_pane next = saved_pane_clone(pane);
            struct owner_policy policy = pane->policy;
            policy.scroll_bar = bar->second;
            struct owner_block titled = owner_block_with_title_scroll(*owner, bar->third);
            bool resize = saved_pane_set_owner(&next, (struct owner_block_option){true, titled}, policy);
            changed |= resize;
            PUSH(&updates, {bar->first, next, resize, saved_pane_overrides(pane)});
        }
    }
    if (changed) {
        struct coverage_turn coverage = {leaving, entering, &updates};
        if (!core_session_turn_unit(&self->core, coverage_turn_body, &coverage, error))
            return false;
    }
    state = mounted_state_as_mut(&self->state);
    if (state)
        EACH (update, updates)
            slot_id_saved_pane_map_put(&state->split_saved_styles.saved, update->slot, update->pane);
    *out = changed;
    return true;
}
