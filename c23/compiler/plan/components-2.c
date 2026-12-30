// plan/src/components.rs
#include "plan.h"

// What the enclosing-definition walk needs: the definition of each carrier region, and whether
// framed tables allow nesting.
struct component_enclosing {
    const struct region_map *carrier_to_def;
    bool framed;
};

static bool components_bad(struct plan_error *error, struct slice table, size_t row, struct slice field);
static bool components_route_results(const struct plan *self, struct plan_error *error);
static bool components_route_result_ok(const struct plan *self, size_t i,
                                       const struct route_results_row *row);
static bool components_receiver_ok(const struct plan *self, const struct route_results_row *row);
static bool components_visit_inputs(const struct plan *self, struct plan_error *error);
static bool components_acyclic(const struct plan *self, struct u32_u32_pair_list raw_edges,
                               struct plan_error *error);
static bool components_framed(const struct plan *self, const struct region_map *slot_region_to_use,
                              struct u32_list *visited_slot_regions, struct plan_error *error);
static bool enclosing_def_region(void *context, uint32_t region, struct u32_option *out);
static bool slot_def_region(void *context, uint32_t region, bool *out);

// components.rs:453-716
bool plan_validate_components(const struct plan *self, struct plan_error *error) {
    TRY(components_route_results(self, error));
    TRY(components_visit_inputs(self, error));
    if (!self->component_defs.count && !self->component_uses.count && !self->component_def_frames.count
        && !self->component_def_timers.count && !self->component_use_frames.count
        && !self->component_slots.count)
        return true;
    for (size_t i = 0; i < self->component_defs.count; i++) {
        const struct component_defs_row *d = &self->component_defs.at[i];
        for (uint32_t k = 0; k < d->props.len; k++) {
            const struct derives_row *p = plan_derive(self, d->props.start + k);
            if (!p->unsettled || !(p->owner.some && p->owner.value == d->arm))
                return components_bad(error, TEXT("component_defs"), i, TEXT("props"));
        }
    }
    // Determine whether this plan uses Slice-B framed component tables (which allow
    // nested DAG `component_uses` up to depth 16 and `component_slots`).
    bool framed = plan_uses_frames_format(self);
    // An arm can belong to a definition or to a fill whose caller supplies
    // the enclosing definition.
    struct region_map carrier_to_def = region_map_new(self->regions.count, self->component_defs.count);
    for (size_t i = 0; i < self->component_defs.count; i++) {
        const struct component_defs_row *d = &self->component_defs.at[i];
        uint32_t region_id = plan_arm(self, d->arm)->region;
        const struct regions_row *region = plan_region(self, region_id);
        if (region->parent.some || region->arm.some)
            return components_bad(error, TEXT("component_defs"), i, TEXT("arm"));
        region_map_insert(&carrier_to_def, region_id, (uint32_t)i);
    }
    carrier_to_def = region_map_finish(carrier_to_def);
    uint32_t slot_count = 0;
    for (size_t i = 0; i < self->component_use_frames.count; i++) {
        if (self->component_use_frames.at[i].slot_arm.some)
            slot_count += 1;
    }
    struct region_map slot_region_to_use = region_map_new(self->regions.count, slot_count);
    for (size_t i = 0; i < self->component_use_frames.count; i++) {
        const struct component_use_frames_row *uf = &self->component_use_frames.at[i];
        if (!uf->slot_arm.some)
            continue;
        uint32_t region_id = plan_arm(self, uf->slot_arm.value)->region;
        const struct regions_row *region = plan_region(self, region_id);
        if (region->parent.some || region->arm.some)
            return components_bad(error, TEXT("component_use_frames"), i, TEXT("slot_arm"));
        region_map_insert(&slot_region_to_use, region_id, uf->use_id);
    }
    slot_region_to_use = region_map_finish(slot_region_to_use);
    struct u32_u32_pair_list raw_edges = {};
    struct u32_list visited_slot_regions = {};
    struct component_enclosing enclosing_context = {&carrier_to_def, framed};
    for (size_t i = 0; i < self->component_uses.count; i++) {
        const struct component_uses_row *u = &self->component_uses.at[i];
        if (u->args.len != plan_component_def(self, u->def)->props.len)
            return components_bad(error, TEXT("component_uses"), i, TEXT("args"));
        struct u32_option enclosing = {};
        if (!plan_walk_slot_ancestors_u32(self, u->parent, u->arm, &slot_region_to_use, &visited_slot_regions,
                                          enclosing_def_region, &enclosing_context, &enclosing))
            return components_bad(error, TEXT("component_uses"), i, TEXT("arm"));
        if (enclosing.some)
            PUSH(&raw_edges, {enclosing.value, u->def});
    }
    if (framed) {
        TRY(components_acyclic(self, raw_edges, error));
        TRY(components_framed(self, &slot_region_to_use, &visited_slot_regions, error));
    }
    return true;
}

// components.rs:455-484 (`exact_route_results` is on)
static bool components_route_results(const struct plan *self, struct plan_error *error) {
    for (size_t i = 0; i < self->route_results.count; i++) {
        if (!components_route_result_ok(self, i, &self->route_results.at[i]))
            return components_bad(error, TEXT("route_results"), i, TEXT("action"));
    }
    return true;
}

// components.rs:455-476
static bool components_route_result_ok(const struct plan *self, size_t i,
                                       const struct route_results_row *row) {
    const struct actions_row *navigation = plan_action(self, row->action);
    if (navigation->writes.len != 1)
        return false;
    for (uint32_t k = 0; k < navigation->writes.len; k++) {
        uint32_t slot = plan_write(self, navigation->writes.start + k)->slot;
        if (!self->router.some || slot != self->router.value)
            return false;
    }
    if (i > 0 && self->route_results.at[i - 1].action >= row->action)
        return false;
    return row->receiver.some ? components_receiver_ok(self, row) : row->args.len == 1;
}

// components.rs:464-475
static bool components_receiver_ok(const struct plan *self, const struct route_results_row *row) {
    const struct actions_row *receiver = plan_action(self, row->receiver.value);
    if (row->args.len != 0 || receiver->params.len != 1 || receiver->writes.len == 0)
        return false;
    for (uint32_t k = 0; k < receiver->writes.len; k++) {
        uint32_t slot = plan_write(self, receiver->writes.start + k)->slot;
        if (!plan_slot(self, slot)->owner.some)
            return false;
    }
    return true;
}

// components.rs:485-503
static bool components_visit_inputs(const struct plan *self, struct plan_error *error) {
    for (size_t i = 0; i < self->visit_inputs.count; i++) {
        const struct visit_inputs_row *input = &self->visit_inputs.at[i];
        struct u32_option owner = plan_slot(self, input->slot)->owner;
        const struct visit_inputs_row *previous = i > 0 ? &self->visit_inputs.at[i - 1] : nullptr;
        bool refused =
            !self->router.some || plan_resource(self, input->resource)->each.len != 2 || !owner.some;
        if (!refused && previous) {
            refused = previous->resource > input->resource
                      || (previous->resource == input->resource
                          && (previous->slot >= input->slot
                              || !u32_option_equal(plan_slot(self, previous->slot)->owner, owner)));
        }
        if (refused)
            return components_bad(error, TEXT("visit_inputs"), i, TEXT("slot"));
    }
    return true;
}

// components.rs:580-651: 3-color iterative DFS checking acyclicity and max nesting depth <= 16
// (`LLP 1243.002` D1).
static bool components_acyclic(const struct plan *self, struct u32_u32_pair_list raw_edges,
                               struct plan_error *error) {
    if (!raw_edges.count)
        return true;
    enum : uint8_t { MAX_COMPONENT_DEPTH = 16 };
    size_t n = self->component_defs.count;
    uint32_t *offsets = allocate((n + 1) * sizeof *offsets);
    // Count to the end of each adjacency list. Filling backwards
    // preserves declaration order and leaves the start of each list.
    EACH (edge, raw_edges)
        offsets[edge->first] += 1;
    for (size_t i = 1; i <= n; i++)
        offsets[i] += offsets[i - 1];
    uint32_t *targets = allocate(raw_edges.count * sizeof *targets);
    EACH_BACK (edge, raw_edges) {
        uint32_t *next = &offsets[edge->first];
        *next -= 1;
        targets[*next] = edge->second;
    }
    // 0 = unvisited, 1 = on stack, d + 1 = finished with depth d.
    uint8_t *state = allocate(n * sizeof *state);
    struct component_dfs {
        size_t def;
        size_t edge;
        uint8_t best;
    };
    struct component_dfs stack[MAX_COMPONENT_DEPTH] = {};
    for (size_t start = 0; start < n; start++) {
        if (state[start] != 0)
            continue;
        stack[0] = (struct component_dfs){start, offsets[start], 1};
        size_t sp = 1;
        state[start] = 1;
        while (sp > 0) {
            struct component_dfs *top = &stack[sp - 1];
            size_t u = top->def;
            size_t edge_idx = top->edge;
            uint8_t best = top->best;
            size_t end = offsets[u + 1];
            if (edge_idx == end) {
                state[u] = best + 1;
                sp -= 1;
                if (sp > 0) {
                    uint8_t d = best + 1;
                    if (d > MAX_COMPONENT_DEPTH)
                        return components_bad(error, TEXT("component_defs"), stack[sp - 1].def, TEXT("arm"));
                    if (d > stack[sp - 1].best)
                        stack[sp - 1].best = d;
                }
                continue;
            }
            size_t v = targets[edge_idx];
            top->edge = edge_idx + 1;
            switch (state[v]) {
            case 1:
                return components_bad(error, TEXT("component_defs"), v, TEXT("arm"));
            case 0:
                if (sp >= MAX_COMPONENT_DEPTH)
                    return components_bad(error, TEXT("component_defs"), u, TEXT("arm"));
                state[v] = 1;
                stack[sp] = (struct component_dfs){v, offsets[v], 1};
                sp += 1;
                break;
            default: {
                uint8_t d = state[v];
                if (d > MAX_COMPONENT_DEPTH)
                    return components_bad(error, TEXT("component_defs"), u, TEXT("arm"));
                if (d > top->best)
                    top->best = d;
                break;
            }
            }
        }
    }
    return true;
}

// components.rs:652-713 (`exact_route_results` is on, framed plans only)
static bool components_framed(const struct plan *self, const struct region_map *slot_region_to_use,
                              struct u32_list *visited_slot_regions, struct plan_error *error) {
    // Def timers are one run after the root's, in def order, so the root's are a prefix.
    uint32_t next = (uint32_t)plan_root_timers(self);
    for (size_t i = 0; i < self->component_def_timers.count; i++) {
        const struct component_def_timers_row *row = &self->component_def_timers.at[i];
        const struct component_def_frames_row *frame = plan_def_frame(self, row->def);
        if ((i > 0 && self->component_def_timers.at[i - 1].def >= row->def) || !frame
            || frame->slots.len == 0)
            return components_bad(error, TEXT("component_def_timers"), i, TEXT("def"));
        if (row->timers.len == 0 || row->timers.start != next)
            return components_bad(error, TEXT("component_def_timers"), i, TEXT("timers"));
        if (row->timers.len > UINT32_MAX - next)
            return components_bad(error, TEXT("component_def_timers"), i, TEXT("timers"));
        next += row->timers.len;
    }
    if (next != self->timers.count)
        return components_bad(error, TEXT("component_def_timers"), 0, TEXT("timers"));
    for (size_t i = 0; i < self->component_def_frames.count; i++) {
        const struct component_def_frames_row *df = &self->component_def_frames.at[i];
        uint32_t def_arm = plan_component_def(self, df->def)->arm;
        for (uint32_t k = 0; k < df->slots.len; k++) {
            struct u32_option owner = plan_slot(self, df->slots.start + k)->owner;
            if (!owner.some || owner.value != def_arm)
                return components_bad(error, TEXT("component_def_frames"), i, TEXT("slots"));
        }
    }
    // As in def_frame, the first frame determines the arity.
    if (self->component_use_frames.count) {
        uint32_t *arity = allocate(self->component_defs.count * sizeof *arity);
        for (size_t i = self->component_def_frames.count; i-- > 0;) {
            const struct component_def_frames_row *frame = &self->component_def_frames.at[i];
            arity[frame->def] = frame->action_props.len;
        }
        for (size_t i = 0; i < self->component_use_frames.count; i++) {
            const struct component_use_frames_row *uf = &self->component_use_frames.at[i];
            const struct component_uses_row *u = plan_component_use(self, uf->use_id);
            if (uf->action_args.len != arity[u->def])
                return components_bad(error, TEXT("component_use_frames"), i, TEXT("action_args"));
        }
    }
    for (size_t i = 0; i < self->component_slots.count; i++) {
        const struct component_slots_row *sl = &self->component_slots.at[i];
        uint32_t def_region = plan_arm(self, plan_component_def(self, sl->def)->arm)->region;
        bool inside_def = false;
        if (!plan_walk_slot_ancestors_unit(self, sl->parent, sl->arm, slot_region_to_use,
                                           visited_slot_regions, slot_def_region, &def_region, &inside_def)
            || !inside_def)
            return components_bad(error, TEXT("component_slots"), i, TEXT("def"));
    }
    return true;
}

// components.rs:513-517
static bool components_bad(struct plan_error *error, struct slice table, size_t row, struct slice field) {
    *error =
        (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, (uint32_t)row, field}};
    return false;
}

// components.rs:570-573
static bool enclosing_def_region(void *context, uint32_t region, struct u32_option *out) {
    const struct component_enclosing *c = context;
    *out = region_map_get(c->carrier_to_def, region);
    return !(out->some && !c->framed);
}

// components.rs:706
static bool slot_def_region(void *context, uint32_t region, bool *out) {
    const uint32_t *def_region = context;
    *out = region == *def_region;
    return true;
}
