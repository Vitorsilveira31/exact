// engine/core-plan/src/display_scope.rs
#include "core-plan.h"

static struct bool_list display_scope_blocked_by_fill_cycle(const struct plan *p,
                                                            const struct fill_callers *fills);

// Empty lists for the values of the key tables below.
static struct u32_option_list empty_u32_option_list(void *context) {
    (void)context;
    return (struct u32_option_list){};
}

static struct u32_option_plan_code_bool_triple_list empty_u32_option_plan_code_bool_triple_list(
    void *context) {
    (void)context;
    return (struct u32_option_plan_code_bool_triple_list){};
}

// display_scope.rs:7-10
struct u32_option_list *display_scope_group_u32_option(struct key_table_u32_option_list *lists,
                                                       uint32_t key) {
    struct u32_bool_pair found =
        key_table_u32_option_list_get_or_insert_with(lists, key, empty_u32_option_list, nullptr);
    return key_table_u32_option_list_by_index_mut(lists, found.first);
}

// display_scope.rs:7-10
struct u32_option_plan_code_bool_triple_list *display_scope_group_u32_option_plan_code_bool_triple(
    struct key_table_u32_option_plan_code_bool_triple_list *lists, uint32_t key) {
    struct u32_bool_pair found = key_table_u32_option_plan_code_bool_triple_list_get_or_insert_with(
        lists, key, empty_u32_option_plan_code_bool_triple_list, nullptr);
    return key_table_u32_option_plan_code_bool_triple_list_by_index_mut(lists, found.first);
}

// display_scope.rs:20-23
struct bool_u32_option_u32_option_list_triple_option fill_callers_caller(const struct fill_callers *self,
                                                                         uint32_t id) {
    struct u32_option_list_option callers = key_table_u32_option_list_get(&self->lists, id);
    if (!callers.some || !callers.value.count)
        return (struct bool_u32_option_u32_option_list_triple_option){};
    struct bool_u32_option_u32_option_list_triple found = {
        self->bodies.at[id],
        callers.value.at[0],
        SUBLIST(callers.value, 1, callers.value.count),
    };
    return (struct bool_u32_option_u32_option_list_triple_option){true, found};
}

// display_scope.rs:25-30
void fill_callers_add(struct fill_callers *self, const struct plan *p, uint32_t fill,
                      struct u32_option caller) {
    if (!key_table_u32_option_list_values(&self->lists).count)
        self->bodies = plan_component_bodies(p);
    PUSH(display_scope_group_u32_option(&self->lists, fill), caller);
}

// A shared fill can re-enter itself even when its guard reads only root state.
// Resolve the caller paths once, including branches nested under each fill.
// display_scope.rs:35-55
static struct bool_list display_scope_blocked_by_fill_cycle(const struct plan *p,
                                                            const struct fill_callers *fills) {
    if (!key_table_u32_option_list_values(&fills->lists).count)
        return (struct bool_list){};
    struct dependency_order paths = dependency_order_new(p->arms.count);
    for (uint32_t i = 0; i < p->arms.count; i++) {
        struct u32_option parent = plan_region(p, p->arms.at[i].region)->arm;
        if (parent.some)
            dependency_order_reads(&paths, i, parent.value);
        struct u32_option_list_option callers = key_table_u32_option_list_get(&fills->lists, i);
        if (callers.some) {
            EACH (caller, callers.value)
                if (caller->some)
                    dependency_order_reads(&paths, i, caller->value);
        }
    }
    struct bool_list blocked = {};
    for (uint32_t i = 0; i < p->arms.count; i++)
        PUSH(&blocked, true);
    EACH (index, dependency_order_resolvable(paths))
        blocked.at[*index] = false;
    return blocked;
}

// A walk position of `display_scope_guard_frames`: an arm reached at a depth after some steps.
struct arm_path {
    struct u32_option arm;
    size_t depth, steps;
};

static int arm_path_order(const void *a, const void *b) {
    const struct arm_path *x = a, *y = b;
    if (x->arm.some != y->arm.some)
        return x->arm.some ? 1 : -1;
    int c = x->arm.some ? u32_order(&x->arm.value, &y->arm.value) : 0;
    if (c == 0)
        c = size_order(&x->depth, &y->depth);
    if (c == 0)
        c = size_order(&x->steps, &y->steps);
    return c;
}

LIST(arm_path_list, struct arm_path);
SET(arm_path_set, struct arm_path, arm_path_order);

// A fill enters its caller without adding a frame, as in core-regions' CallerScope.
// Sibling calls share no nesting budget. Coalesce paths with the same frame
// depth and remaining budget, and bound cycles along each path.
// display_scope.rs:60-117
bool display_scope_guard_frames(bool shared, const struct plan *p, const struct fill_callers *fills,
                                struct u32_option arm, bool (*target)(void *context, uint32_t, size_t),
                                void *target_context, bool (*accepts)(void *context, uint32_t, bool),
                                void *accepts_context) {
    struct fill_callers local = fill_callers_default();
    bool have_local = false;
    struct arm_path_list pending = {};
    struct arm_path_set queued = {};
    size_t depth = 0, steps = 0;
    bool across_fill = false;
    while (steps <= MAX_SITE_DEPTH) {
        if (!arm.some)
            return false;
        uint32_t id = arm.value;
        steps++;
        const struct regions_row *region = plan_region(p, plan_arm(p, id)->region);
        struct bool_u32_option_u32_option_list_triple_option callers;
        // A scalar check outside a mounted pass needs a caller index only at a fill root.
        if (!shared && !fills && !region->arm.some) {
            if (!have_local) {
                EACH (pair, components_component_fills(p))
                    fill_callers_add(&local, p, pair->second, pair->first->arm);
                have_local = true;
            }
            callers = fill_callers_caller(&local, id);
        } else {
            callers = fills ? fill_callers_caller(fills, id)
                            : (struct bool_u32_option_u32_option_list_triple_option){};
        }
        if (callers.some) {
            struct bool_u32_option_u32_option_list_triple hit = callers.value;
            if (hit.first || (!shared && hit.third.count))
                return false;
            for (uint32_t k = 0; k < hit.third.count; k++) {
                struct u32_option other = hit.third.at[k];
                struct arm_path path = {other, depth, steps};
                if (!u32_option_equal(other, hit.second) && arm_path_set_add(&queued, path))
                    PUSH(&pending, path);
            }
            arm = hit.second;
            across_fill = true;
            continue;
        }
        if (!target(target_context, id, depth)) {
            arm = region->arm;
            depth++;
            continue;
        }
        if (!accepts(accepts_context, id, across_fill))
            return false;
        struct arm_path *next = POP(&pending);
        if (!next)
            return true;
        arm = next->arm;
        depth = next->depth;
        steps = next->steps;
    }
    return false;
}

// The target of `display_scope_guard_in_scope`: the arm that owns the scope.
static bool in_scope_target(void *context, uint32_t id, size_t depth) {
    (void)depth;
    return id == *(const uint32_t *)context;
}

static bool accept_any(void *context, uint32_t id, bool across_fill) {
    (void)context;
    (void)id;
    (void)across_fill;
    return true;
}

// display_scope.rs:119-130
bool display_scope_guard_in_scope(const struct plan *p, struct u32_option arm, uint32_t owner) {
    struct fill_callers fills = fill_callers_default();
    struct component_scope_list scopes = components_component_scopes(p);
    for (uint32_t i = 0; i < p->component_uses.count && i < scopes.count; i++) {
        const struct component_uses_row *caller = &p->component_uses.at[i];
        const struct component_scope *scope = &scopes.at[i];
        if (plan_component_def(p, caller->def)->arm == owner && !scope->captured)
            return false;
        if (scope->slot_arm.some)
            fill_callers_add(&fills, p, scope->slot_arm.value, caller->arm);
    }
    return display_scope_guard_frames(false, p, &fills, arm, in_scope_target, &owner, accept_any, nullptr);
}

// Root slots finish late initialization after the first derive pass and before mount.
// display_scope.rs:133-146
struct u32_option display_scope_guard_slot(bool components, const struct plan *p, struct u32_option arm,
                                           uint32_t id, bool mounted) {
    const struct slots_row *slot = plan_slot(p, id);
    struct u32_option hold = plan_route_hold_slot(p);
    bool ok =
        (!slot->late || (mounted && !slot->owner.some)) && !(hold.some && hold.value == id)
        && (!slot->owner.some || style_selection_grid_guard_in_scope(components, p, arm, slot->owner.value));
    return ok ? (struct u32_option){true, slot->ty} : (struct u32_option){};
}

// Mount installs a direct alias without reading its slot. Like a view-local
// derive, it reads the value only when the caller uses it.
// display_scope.rs:150-152
bool display_scope_reads_at_use(const struct plan *p, const struct derives_row *row) {
    return row->unsettled || bytecode_direct(plan_code_at(p, row->body), OPCODE_LOAD_SLOT).some;
}

// Mounted inputs have a frame check. An inlined rotation can
// also evaluate a Boolean derive in its own row.
// display_scope.rs:154-180
struct u32_option display_scope_input_type(bool components, const struct plan *p, struct u32_option arm,
                                           enum opcode op, uint32_t id, bool rotation, bool mounted) {
    switch (op) {
    case OPCODE_LOAD_SLOT:
        return display_scope_guard_slot(components, p, arm, id, mounted);
    case OPCODE_LOAD_DERIVE: {
        if (id >= p->derives.count)
            return (struct u32_option){};
        const struct derives_row *row = &p->derives.at[id];
        if (!row->unsettled)
            return !row->owner.some ? (struct u32_option){true, row->ty} : (struct u32_option){};
        bool ok = mounted;
        if (!ok && rotation && p->types.at[row->ty].kind == TYPE_KIND_BOOL
            && !plan_component_prop(p, id).some) {
            if (!row->owner.some)
                return (struct u32_option){};
            ok = style_selection_grid_guard_in_scope(components, p, arm, row->owner.value);
        }
        return ok ? (struct u32_option){true, row->ty} : (struct u32_option){};
    }
    default:
        return (struct u32_option){};
    }
}

// The state that `display_scope_guard_payload` collects along its walk.
struct payload_scan {
    const struct plan *p;
    const struct fill_callers *fills;
    enum opcode op;
    const struct regions_row *source;
};

static bool payload_target(void *context, uint32_t id, size_t level) {
    (void)id;
    return level == *(const size_t *)context;
}

static bool payload_inspect(void *context, uint32_t id, bool across_fill) {
    struct payload_scan *scan = context;
    (void)across_fill;
    const struct plan *p = scan->p;
    uint32_t region = plan_arm(p, id)->region;
    const struct regions_row *row = plan_region(p, region);
    bool component = scan->fills ? region < scan->fills->regions.count && scan->fills->regions.at[region]
                                 : plan_is_component_region(p, region);
    if (!row->arm.some && !row->parent.some && component)
        return false;
    scan->source = row;
    if (scan->op == OPCODE_LOAD_BOUND)
        return row->kind == REGION_KIND_MATCH && row->arms.start == id;
    return row->kind == REGION_KIND_EACH;
}

// A scalar comparison needs one unambiguous subject. A display guard can use
// a shared fill when every path carries the requested kind of payload.
// display_scope.rs:194-226
const struct regions_row *display_scope_guard_payload(bool shared, const struct plan *p,
                                                      const struct callers *callers, struct u32_option arm,
                                                      size_t depth, enum opcode op) {
    struct payload_scan scan = {p, callers ? &callers->fills : nullptr, op, nullptr};
    if (!display_scope_guard_frames(shared, p, scan.fills, arm, payload_target, &depth, payload_inspect,
                                    &scan))
        return nullptr;
    return scan.source;
}

// display_scope.rs:253-255
bool callers_unframed(const struct callers *self, uint32_t owner) {
    return owner < self->calls.count && self->calls.at[owner].unframed;
}

// The ordinary derive order sees prop placeholders. Here the caller's
// arguments and local initializers can also supply a display input.
// display_scope.rs:268-292
struct callers display_scope_caller_inputs(const struct plan *p) {
    struct callers inputs = callers_default();
    inputs.fills.regions = plan_component_regions(p);
    for (uint32_t i = 0; i < p->arms.count; i++)
        PUSH(&inputs.calls, (struct body_calls){});
    EACH (def, p->component_defs) {
        struct u32_list props = derives_range_iter(def->props);
        EACH (prop, props)
            display_scope_group_u32_option_plan_code_bool_triple(&inputs.arguments, *prop);
    }
    struct component_scope_list scopes = components_component_scopes(p);
    for (uint32_t i = 0; i < p->component_uses.count && i < scopes.count; i++) {
        const struct component_uses_row *caller = &p->component_uses.at[i];
        const struct component_scope *scope = &scopes.at[i];
        if (scope->slot_arm.some)
            fill_callers_add(&inputs.fills, p, scope->slot_arm.value, caller->arm);
        const struct component_defs_row *def = plan_component_def(p, caller->def);
        struct body_calls *body = &inputs.calls.at[def->arm];
        body->count++;
        body->unframed |= !scope->captured;
        struct u32_list props = derives_range_iter(def->props);
        struct u32_list args = args_range_iter(caller->args);
        for (uint32_t k = 0; k < props.count && k < args.count; k++) {
            struct u32_option_plan_code_bool_triple_list *list =
                display_scope_group_u32_option_plan_code_bool_triple(&inputs.arguments, props.at[k]);
            PUSH(list, {caller->arm, plan_arg(p, args.at[k])->expr, scope->captured});
        }
    }
    inputs.blocked_arms = display_scope_blocked_by_fill_cycle(p, &inputs.fills);
    return inputs;
}
