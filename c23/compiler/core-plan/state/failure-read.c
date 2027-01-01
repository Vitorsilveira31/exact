// engine/core-plan/src/state/hooks.rs
#include "failure-read.h"

static bool fr_resource_flag(struct state_state *state, size_t index, enum resource_part part) {
    if (!state || !state->data)
        return false;
    size_t cell = state->data->cell(state->data->self, index, part);
    if (cell >= state->graph.slots.count)
        return false;
    const struct plan_value *value = &state->graph.slots.at[cell].value;
    return value->kind == PLAN_VALUE_BOOL && value->bool_;
}

bool state_session_pending_more(struct state_session *self, struct slice name) {
    const struct plan *plan = self->plan;
    for (uint32_t i = 0; i < plan->resource_pages.count; i++) {
        const struct resource_pages_row *row = &plan->resource_pages.at[i];
        if (!slice_equal(plan_str(plan, plan->resources.at[row->resource].name), name))
            continue;
        struct state_state *state = mounted_state_as_ref(&self->state);
        if (!state)
            return false;
        return fr_resource_flag(state, row->resource, RESOURCE_PART_PENDING_MORE);
    }
    return false;
}

enum fr_target_kind { FR_HEAD, FR_TAIL, FR_MUTATION };
struct fr_target {
    enum fr_target_kind kind;
    size_t index;
};

static bool fr_failed_resource(const struct plan *plan, struct state_state *state, size_t index,
                               struct fr_target *out) {
    if (index >= plan->resources.count || !state || !state->data)
        return false;
    if (fr_resource_flag(state, index, RESOURCE_PART_FAILED)) {
        *out = (struct fr_target){FR_HEAD, index};
        return true;
    }
    if (plan_pagination(plan, (uint32_t)index)
        && fr_resource_flag(state, index, RESOURCE_PART_FAILED_MORE)) {
        *out = (struct fr_target){FR_TAIL, index};
        return true;
    }
    return false;
}

static uint32_t *fr_u32_push(uint32_t *at, uint32_t *count, uint32_t *room, uint32_t value) {
    if (*count == *room) {
        uint32_t grown_room = *room ? *room * 2 : 8;
        uint32_t *grown = allocate(grown_room * sizeof *grown);
        if (*count)
            memcpy(grown, at, *count * sizeof *grown);
        at = grown;
        *room = grown_room;
    }
    at[(*count)++] = value;
    return at;
}

static bool fr_digits(struct slice s, uint32_t *out) {
    if (!s.length)
        return false;
    uint64_t value = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        if (s.at[i] < '0' || s.at[i] > '9')
            return false;
        value = value * 10 + (uint64_t)(s.at[i] - '0');
        if (value > UINT32_MAX)
            return false;
    }
    *out = (uint32_t)value;
    return true;
}

struct u32_list state_session_component_use_chain(struct state_session *self, struct slot_id slot) {
    struct u32_list out = {};
    const struct keyed_row *row = core_session_repeated_row(&self->core, slot);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return out;
    const struct plan *plan = self->plan;
    struct slice_list parts = template_occurrences(key->utf8);
    uint32_t count = 0, room = 0;
    uint32_t *at = nullptr;
    EACH (ident, parts) {
        if (ident->length < 2)
            continue;
        struct slice rest = slice_from(*ident, 1);
        if (ident->at[0] == 'u') {
            uint32_t value;
            if (fr_digits(rest, &value))
                at = fr_u32_push(at, &count, &room, value);
        } else if (ident->at[0] == 's') {
            uint32_t index;
            if (!fr_digits(rest, &index) || index >= plan->component_slots.count)
                continue;
            const struct component_slots_row *sl = &plan->component_slots.at[index];
            while (count) {
                const struct component_uses_row *caller = plan_component_use(plan, at[count - 1]);
                if (caller && caller->def == sl->def)
                    break;
                count--;
            }
        }
    }
    out.at = at;
    out.count = count;
    out.room = room;
    return out;
}

// ---- FailureObserver scope ------------------------------------------------------------

enum fr_trap_kind { FR_TRAP_CALL_DEPTH, FR_TRAP_ITERATION_LIMIT };

struct fr_observer;

struct fr_scope {
    struct core_eval_scope inner;
    struct core_eval_scope scope;
    const struct plan *plan;
    const uint32_t *use_chain;
    uint32_t chain_count;
    struct fr_target target;
    bool hit;
    uint8_t depth;
    uint32_t remaining;
};

static bool fr_set_trap(struct trap *error, size_t pc, enum trap_kind kind) {
    *error = (struct trap){.kind = kind};
    if (kind == TRAP_CALL_DEPTH)
        error->call_depth.pc = pc;
    else
        error->iteration_limit.pc = pc;
    return false;
}

static bool fr_run_code(struct fr_scope *self, const struct plan *plan, struct plan_code code,
                        struct plan_value *out, struct trap *error) {
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code_at(plan, code), &steps, &lower_error))
        return false;
    if (self->depth == 64)
        return fr_set_trap(error, 0, TRAP_CALL_DEPTH);
    if (!self->remaining)
        return fr_set_trap(error, 0, TRAP_ITERATION_LIMIT);
    self->remaining--;
    self->depth++;
    bool ok = core_eval_run(steps, plan, &self->scope, out, error);
    self->depth--;
    return ok;
}

static bool fr_obs_component_prop(void *context, const struct plan *plan, uint32_t derive,
                                  size_t pc, size_t depth, struct plan_value_option *out,
                                  struct trap *error) {
    struct fr_scope *o = context;
    for (uint32_t idx = o->chain_count; idx > 0; idx--) {
        uint32_t use_id = o->use_chain[idx - 1];
        const struct component_uses_row *u = plan_component_use(plan, use_id);
        if (!u)
            continue;
        const struct component_defs_row *def = plan_component_def(plan, u->def);
        if (!def)
            continue;
        if (derive >= def->props.start) {
            uint32_t offset = derive - def->props.start;
            if (offset < def->props.len && offset < u->args.len) {
                struct plan_code code = plan_arg(plan, u->args.start + offset)->expr;
                struct core_eval_step_list steps = {};
                struct slice lower_error = {};
                if (!steps_lower(plan_code_at(plan, code), &steps, &lower_error))
                    break;
                if (o->depth == 64)
                    return fr_set_trap(error, pc, TRAP_CALL_DEPTH);
                if (!o->remaining)
                    return fr_set_trap(error, pc, TRAP_ITERATION_LIMIT);
                o->remaining--;
                uint32_t saved_count = o->chain_count;
                o->chain_count = idx - 1;
                o->depth++;
                struct plan_value value = {};
                bool ok = core_eval_run(steps, plan, &o->scope, &value, error);
                o->depth--;
                o->chain_count = saved_count;
                if (!ok)
                    return false;
                out->some = true;
                out->value = value;
                return true;
            }
        }
    }
    return o->inner.component_prop(o->inner.self, plan, derive, pc, depth, out, error);
}

static bool fr_obs_derive(void *context, uint32_t index, size_t pc, struct plan_value *out,
                          struct trap *error) {
    struct fr_scope *o = context;
    if (o->depth == 64)
        return fr_set_trap(error, pc, TRAP_CALL_DEPTH);
    if (index >= o->plan->derives.count)
        return fr_set_trap(error, pc, TRAP_MALFORMED);
    const struct derives_row *row = &o->plan->derives.at[index];
    if (!o->remaining)
        return fr_set_trap(error, pc, TRAP_ITERATION_LIMIT);
    o->remaining--;
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code_at(o->plan, row->body), &steps, &lower_error))
        return o->inner.derive(o->inner.self, index, pc, out, error);
    o->depth++;
    struct plan_value value = {};
    bool ran = core_eval_run(steps, o->plan, &o->scope, &value, error);
    o->depth--;
    if (!ran)
        return false;
    if (!row->unsettled) {
        struct plan_value inner_value = {};
        if (o->inner.derive(o->inner.self, index, pc, &inner_value, error)) {
            *out = inner_value;
            return true;
        }
        *error = (struct trap){};
    }
    *out = value;
    return true;
}

static bool fr_obs_resource(void *context, uint32_t index, enum resource_part part, size_t pc,
                            struct plan_value *out, struct trap *error) {
    struct fr_scope *o = context;
    if (part == RESOURCE_PART_FAILED)
        o->hit |= o->target.kind == FR_HEAD && o->target.index == index;
    if (part == RESOURCE_PART_FAILED_MORE || part == RESOURCE_PART_FAILURE_MORE)
        o->hit |= o->target.kind == FR_TAIL && o->target.index == index;
    return o->inner.resource(o->inner.self, index, part, pc, out, error);
}

static bool fr_obs_resource_failure(void *context, size_t index, size_t pc, struct plan_value *out,
                                    struct trap *error) {
    struct fr_scope *o = context;
    o->hit |= o->target.kind == FR_HEAD && o->target.index == index;
    return o->inner.resource_failure(o->inner.self, index, pc, out, error);
}

static bool fr_obs_mutation(void *context, size_t index, bool failed, size_t pc,
                            struct plan_value *out, struct trap *error) {
    struct fr_scope *o = context;
    o->hit |= failed && o->target.kind == FR_MUTATION && o->target.index == index;
    return o->inner.mutation(o->inner.self, index, failed, pc, out, error);
}

static bool fr_obs_mutation_failure(void *context, size_t index, size_t pc, struct plan_value *out,
                                    struct trap *error) {
    struct fr_scope *o = context;
    o->hit |= o->target.kind == FR_MUTATION && o->target.index == index;
    return o->inner.mutation_failure(o->inner.self, index, pc, out, error);
}

#define FR_FWD(name, ret, params, args)                                                       \
    static ret fr_fwd_##name params {                                                         \
        struct fr_scope *o = context;                                                         \
        return o->inner.name args;                                                            \
    }

FR_FWD(indexes_derives, bool, (void *context), (o->inner.self))
FR_FWD(routes, struct core_route_routes *, (void *context), (o->inner.self))
#undef FR_FWD

static void fr_fwd_note_route_reset(void *context) {
    struct fr_scope *o = context;
    o->inner.note_route_reset(o->inner.self);
}
static struct f64_option fr_fwd_clock(void *context) {
    struct fr_scope *o = context;
    return o->inner.clock(o->inner.self);
}
static bool fr_fwd_geometry(void *context, enum stdlib op, struct plan_value_list args, size_t pc,
                            struct plan_value *out, struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.geometry(o->inner.self, op, args, pc, out, error);
}
static bool fr_fwd_enter_visit(void *context, const struct plan_value *entry, bool *out,
                               struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.enter_visit(o->inner.self, entry, out, error);
}
static bool fr_fwd_slot(void *context, uint32_t slot, size_t pc, struct plan_value *out,
                        struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.slot(o->inner.self, slot, pc, out, error);
}
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option
fr_fwd_slot_changes(void *context) {
    struct fr_scope *o = context;
    return o->inner.slot_changes(o->inner.self);
}
static struct core_eval_step_list_option fr_fwd_executable(void *context, uint32_t id) {
    struct fr_scope *o = context;
    return o->inner.executable(o->inner.self, id);
}
static struct shareable *fr_fwd_shareable(void *context) {
    struct fr_scope *o = context;
    return o->inner.shareable(o->inner.self);
}
static struct cache_shared *fr_fwd_values(void *context, struct u32_option region) {
    struct fr_scope *o = context;
    return o->inner.values(o->inner.self, region);
}
static struct u16_option fr_fwd_cut(void *context, struct u32_option region) {
    struct fr_scope *o = context;
    return o->inner.cut(o->inner.self, region);
}
static bool fr_fwd_param(void *context, uint16_t index, size_t pc, struct plan_value *out,
                         struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.param(o->inner.self, index, pc, out, error);
}
static bool fr_fwd_index(void *context, uint16_t depth, size_t pc, struct plan_value *out,
                         struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.index(o->inner.self, depth, pc, out, error);
}
static bool fr_fwd_bound(void *context, uint16_t depth, size_t pc, struct plan_value *out,
                         struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.bound(o->inner.self, depth, pc, out, error);
}
static bool fr_fwd_item(void *context, uint16_t depth, size_t pc, struct plan_value *out,
                        struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.item(o->inner.self, depth, pc, out, error);
}
static bool fr_fwd_store(void *context, uint32_t slot, struct plan_value value, size_t pc,
                         struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.store(o->inner.self, slot, value, pc, error);
}
static bool fr_fwd_demand(void *context, size_t resource, enum demand demand, size_t pc,
                          struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.demand(o->inner.self, resource, demand, pc, error);
}
static bool fr_fwd_send(void *context, size_t index, struct str_id source,
                        struct plan_value_list args, size_t pc, struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.send(o->inner.self, index, source, args, pc, error);
}
static bool fr_fwd_send_key(void *context, struct plan_value key, size_t pc, struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.send_key(o->inner.self, key, pc, error);
}
static bool fr_fwd_command(void *context, struct str_id name, struct plan_value_list args,
                           size_t pc, struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.command(o->inner.self, name, args, pc, error);
}
static bool fr_fwd_call_action_prop(void *context, uint32_t prop, struct plan_value_list args,
                                    size_t pc, struct trap *error) {
    struct fr_scope *o = context;
    return o->inner.call_action_prop(o->inner.self, prop, args, pc, error);
}
static void fr_fwd_refuse(void *context, struct slice intent, struct slice message) {
    struct fr_scope *o = context;
    o->inner.refuse(o->inner.self, intent, message);
}
static struct siblings_plan_value_mut_size_set_mut_pair_option fr_fwd_siblings(void *context) {
    struct fr_scope *o = context;
    return o->inner.siblings(o->inner.self);
}
static struct size_set *fr_fwd_reads(void *context) {
    struct fr_scope *o = context;
    return o->inner.reads(o->inner.self);
}

static bool fr_eval_reads_failure(const struct plan *plan, struct state_state *state,
                                  const struct instances_context_plan_value *ctx,
                                  const struct u32_list *use_chain, struct plan_code code,
                                  struct fr_target target, bool *hit, struct slice *error) {
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code_at(plan, code), &steps, &lower_error)) {
        *hit = false;
        return true;
    }
    struct image image = image_new(0, state, (struct size_plan_value_map){});
    if (ctx)
        image.context = instances_context_plan_value_clone(ctx);
    struct fr_scope obs = {
        .inner = image_as_core_eval_scope(0, &image),
        .plan = plan,
        .use_chain = use_chain ? use_chain->at : nullptr,
        .chain_count = use_chain ? use_chain->count : 0,
        .target = target,
        .hit = false,
        .depth = 0,
        .remaining = 65536,
    };
    obs.scope = obs.inner;
    obs.scope.self = &obs;
    obs.scope.component_prop = fr_obs_component_prop;
    obs.scope.indexes_derives = fr_fwd_indexes_derives;
    obs.scope.routes = fr_fwd_routes;
    obs.scope.note_route_reset = fr_fwd_note_route_reset;
    obs.scope.clock = fr_fwd_clock;
    obs.scope.geometry = fr_fwd_geometry;
    obs.scope.enter_visit = fr_fwd_enter_visit;
    obs.scope.slot = fr_fwd_slot;
    obs.scope.slot_changes = fr_fwd_slot_changes;
    obs.scope.derive = fr_obs_derive;
    obs.scope.resource = fr_obs_resource;
    obs.scope.executable = fr_fwd_executable;
    obs.scope.shareable = fr_fwd_shareable;
    obs.scope.values = fr_fwd_values;
    obs.scope.cut = fr_fwd_cut;
    obs.scope.param = fr_fwd_param;
    obs.scope.index = fr_fwd_index;
    obs.scope.bound = fr_fwd_bound;
    obs.scope.item = fr_fwd_item;
    obs.scope.store = fr_fwd_store;
    obs.scope.demand = fr_fwd_demand;
    obs.scope.mutation = fr_obs_mutation;
    obs.scope.resource_failure = fr_obs_resource_failure;
    obs.scope.mutation_failure = fr_obs_mutation_failure;
    obs.scope.send = fr_fwd_send;
    obs.scope.send_key = fr_fwd_send_key;
    obs.scope.command = fr_fwd_command;
    obs.scope.call_action_prop = fr_fwd_call_action_prop;
    obs.scope.refuse = fr_fwd_refuse;
    obs.scope.siblings = fr_fwd_siblings;
    obs.scope.reads = fr_fwd_reads;
    struct plan_value value = {};
    struct trap trap = {};
    if (!core_eval_run(steps, plan, &obs.scope, &value, &trap)) {
        if (trap.kind == TRAP_CALL_DEPTH || trap.kind == TRAP_ITERATION_LIMIT) {
            *error = TEXT("a failure view exceeds the verifier's derive-read bound");
            return false;
        }
        *hit = false;
        return true;
    }
    *hit = obs.hit;
    return true;
}

bool state_session_failure_read_target(struct state_session *self, const struct slot_id *slots,
                                       uint32_t count, struct size_option resource,
                                       struct size_option mutation, bool *out, struct slice *error) {
    *out = false;
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return true;
    const struct plan *p = self->plan;
    struct fr_target target = {};
    bool has_target = false;
    if (resource.some) {
        has_target = fr_failed_resource(p, state, resource.value, &target);
    } else if (mutation.some && mutation.value < p->mutations.count) {
        size_t cell = data_mutation_cell(state->mutation_start, mutation.value, true);
        if (cell < state->graph.slots.count) {
            const struct plan_value *value = &state->graph.slots.at[cell].value;
            if (value->kind == PLAN_VALUE_OPTION && value->option) {
                target = (struct fr_target){FR_MUTATION, mutation.value};
                has_target = true;
            }
        }
    }
    if (!has_target)
        return true;
    for (uint32_t i = 0; i < count; i++) {
        struct u32_instances_context_plan_value_ref_pair_option mounted =
            state_session_mounted_context(self, slots[i]);
        if (!mounted.some)
            continue;
        uint32_t node_id = mounted.value.first;
        const struct instances_context_plan_value *ctx = mounted.value.second;
        struct u32_list use_chain = state_session_component_use_chain(self, slots[i]);
        struct nodes_row node = plan_node(p, node_id);
        struct bindings_row_list bindings = sites_node_bindings(p, &node);
        EACH (b, bindings) {
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_TEST_ID))
                continue;
            bool hit = false;
            if (!fr_eval_reads_failure(p, state, ctx, &use_chain, b->expr, target, &hit, error))
                return false;
            if (hit) {
                *out = true;
                return true;
            }
        }
        struct u32_option cur_node = node.parent;
        struct u32_option cur_arm = node.arm;
        struct u32_list active = use_chain;
        while (cur_node.some || cur_arm.some) {
            if (cur_arm.some) {
                const struct arms_row *arm = plan_arm(p, cur_arm.value);
                uint32_t region_id = arm->region;
                if (plan_is_component_region(p, region_id)) {
                    if (active.count) {
                        uint32_t use_id = active.at[--active.count];
                        const struct component_uses_row *u = plan_component_use(p, use_id);
                        cur_node = u->parent;
                        cur_arm = u->arm;
                        continue;
                    }
                    break;
                }
                const struct regions_row *region = plan_region(p, region_id);
                bool hit = false;
                if (!fr_eval_reads_failure(p, state, ctx, &active, region->subject, target,
                                           &hit, error))
                    return false;
                if (hit) {
                    *out = true;
                    return true;
                }
                cur_node = region->parent;
                cur_arm = region->arm;
            } else if (cur_node.some) {
                struct nodes_row parent = plan_node(p, cur_node.value);
                cur_node = parent.parent;
                cur_arm = parent.arm;
            }
        }
    }
    return true;
}
