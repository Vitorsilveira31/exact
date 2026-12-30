// engine/core-regions/src/lib.rs
#include "core-regions.h"

static bool core_regions_item_forwards_payload(const struct core_regions_item *self);

// A bound or item read past the frames that hold it.
static bool core_regions_bad_scope(size_t pc, uint16_t depth, struct trap *error) {
    *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
    return false;
}

// `checked_add(1)` on a frame depth.
static struct u16_option core_regions_cut_one_more(struct u16_option depth) {
    if (!depth.some || depth.value == UINT16_MAX)
        return (struct u16_option){};
    return (struct u16_option){true, depth.value + 1};
}

// Moves every item of `from` into `to`, leaving `from` empty.
static void core_regions_set_append(struct size_set *to, struct size_set *from) {
    EACH (x, *from)
        size_set_add(to, *x);
    *from = (struct size_set){};
}

// lib.rs:32-48
bool core_regions_read_slot(const struct instances_context_plan_value *context, struct core_eval_scope *outer,
                            bool track_owned, uint32_t id, size_t pc, struct plan_value *out,
                            struct trap *error) {
    const struct plan_value *value = instances_context_plan_value_render_slot(context, id);
    if (!value)
        return outer->slot(outer->self, id, pc, out, error);
    if (track_owned) {
        struct size_set *reads = outer->reads(outer->self);
        if (reads)
            size_set_add(reads, id);
    }
    *out = plan_value_clone(value);
    return true;
}

// lib.rs:64-75
struct core_regions_item core_regions_item_inputs(const struct instances_context_plan_value *context,
                                                  struct core_eval_scope *outer,
                                                  void (*track)(void *context, struct window_read),
                                                  void *track_context) {
    struct core_regions_item item = core_regions_item_branch(outer, (struct u32_option){}, nullptr);
    item.context = instances_context_plan_value_clone(context);
    item.track_owned = true;
    item.track = track;
    item.track_context = track_context;
    return item;
}

// lib.rs:77-82
struct core_regions_item core_regions_item_row(struct core_eval_scope *outer, struct u32_option region,
                                               const struct plan_value *value, size_t index) {
    struct core_regions_item item = core_regions_item_branch(outer, region, value);
    item.index = (struct size_option){true, index};
    return item;
}

// lib.rs:84-98
struct core_regions_item core_regions_item_branch(struct core_eval_scope *outer, struct u32_option region,
                                                  const struct plan_value *value) {
    return (struct core_regions_item){.region = region, .value = value, .outer = outer};
}

// lib.rs:102-104
struct u32_option core_regions_item_owner(const struct core_regions_item *self) {
    return self->region;
}

// lib.rs:106-114
static bool core_regions_item_forwards_payload(const struct core_regions_item *self) {
    if (self->region.some)
        return false;
    if (self->track)
        self->track(self->track_context, (struct window_read){.kind = WINDOW_READ_ENCLOSING});
    return true;
}

// lib.rs:165-180
bool core_regions_item_component_prop(struct core_regions_item *self, const struct plan *plan,
                                      uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out,
                                      struct trap *error) {
    const struct plan_value *value = instances_context_plan_value_component_prop(&self->context, derive);
    if (value) {
        *out = (struct plan_value_option){true, plan_value_clone(value)};
    } else if (!self->outer->component_prop(self->outer->self, plan, derive, pc, depth, out, error)) {
        return false;
    }
    if (out->some && self->track)
        self->track(self->track_context, (struct window_read){.kind = WINDOW_READ_PROP, .prop = derive});
    return true;
}

// lib.rs:181-181
struct f64_option core_regions_item_clock(struct core_regions_item *self) {
    return self->outer->clock(self->outer->self);
}

// lib.rs:181-181
bool core_regions_item_derive(struct core_regions_item *self, uint32_t id, size_t pc, struct plan_value *out,
                              struct trap *error) {
    return self->outer->derive(self->outer->self, id, pc, out, error);
}

// lib.rs:181-181
struct core_eval_step_list_option core_regions_item_executable(const struct core_regions_item *self,
                                                               uint32_t id) {
    return self->outer->executable(self->outer->self, id);
}

// lib.rs:181-181
bool core_regions_item_mutation(struct core_regions_item *self, size_t id, bool failed, size_t pc,
                                struct plan_value *out, struct trap *error) {
    return self->outer->mutation(self->outer->self, id, failed, pc, out, error);
}

// lib.rs:181-181
bool core_regions_item_mutation_failure(struct core_regions_item *self, size_t id, size_t pc,
                                        struct plan_value *out, struct trap *error) {
    return self->outer->mutation_failure(self->outer->self, id, pc, out, error);
}

// lib.rs:181-181
struct size_set *core_regions_item_reads(struct core_regions_item *self) {
    return self->outer->reads(self->outer->self);
}

// lib.rs:181-181
void core_regions_item_refuse(struct core_regions_item *self, struct slice intent, struct slice message) {
    self->outer->refuse(self->outer->self, intent, message);
}

// lib.rs:181-181
bool core_regions_item_resource(struct core_regions_item *self, uint32_t id, enum resource_part part,
                                size_t pc, struct plan_value *out, struct trap *error) {
    return self->outer->resource(self->outer->self, id, part, pc, out, error);
}

// lib.rs:181-181
bool core_regions_item_resource_failure(struct core_regions_item *self, size_t id, size_t pc,
                                        struct plan_value *out, struct trap *error) {
    return self->outer->resource_failure(self->outer->self, id, pc, out, error);
}

// lib.rs:181-181
struct core_route_routes *core_regions_item_routes(const struct core_regions_item *self) {
    return self->outer->routes(self->outer->self);
}

// lib.rs:181-181
struct shareable *core_regions_item_shareable(const struct core_regions_item *self) {
    return self->outer->shareable(self->outer->self);
}

// lib.rs:181-181
struct siblings_plan_value_mut_size_set_mut_pair_option core_regions_item_siblings(
    struct core_regions_item *self) {
    if (!self->forward_siblings)
        return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
    return self->outer->siblings(self->outer->self);
}

// lib.rs:181-181
bool core_regions_item_slot(struct core_regions_item *self, uint32_t id, size_t pc, struct plan_value *out,
                            struct trap *error) {
    const struct plan_value *initial = u32_plan_value_map_get(self->initializing, id);
    if (initial) {
        *out = plan_value_clone(initial);
        return true;
    }
    return core_regions_read_slot(&self->context, self->outer, self->track_owned, id, pc, out, error);
}

// lib.rs:181-181
struct bindings_source_plan_value_list_size_plan_value_map_pair_option core_regions_item_slot_changes(
    const struct core_regions_item *self) {
    return self->outer->slot_changes(self->outer->self);
}

// lib.rs:181-181
struct cache_shared *core_regions_item_values(struct core_regions_item *self, struct u32_option region) {
    struct u32_option owner = core_regions_item_owner(self);
    if (region.some && owner.some && region.value == owner.value)
        return &self->shared;
    return self->outer->values(self->outer->self, region);
}

// lib.rs:182-191
struct u16_option core_regions_item_cut(const struct core_regions_item *self, struct u32_option region) {
    if (!self->region.some)
        return self->outer->cut(self->outer->self, region);
    if (region.some && region.value == self->region.value)
        return (struct u16_option){true, 0};
    return core_regions_cut_one_more(self->outer->cut(self->outer->self, region));
}

// lib.rs:192-204
bool core_regions_item_bound(const struct core_regions_item *self, uint16_t depth, size_t pc,
                             struct plan_value *out, struct trap *error) {
    if (core_regions_item_forwards_payload(self))
        return self->outer->bound(self->outer->self, depth, pc, out, error);
    if (depth != 0)
        return self->outer->bound(self->outer->self, depth - 1, pc, out, error);
    if (!self->value || self->index.some)
        return core_regions_bad_scope(pc, depth, error);
    *out = plan_value_clone(self->value);
    return true;
}

// lib.rs:205-217
bool core_regions_item_item(const struct core_regions_item *self, uint16_t depth, size_t pc,
                            struct plan_value *out, struct trap *error) {
    if (core_regions_item_forwards_payload(self))
        return self->outer->item(self->outer->self, depth, pc, out, error);
    if (depth != 0)
        return self->outer->item(self->outer->self, depth - 1, pc, out, error);
    if (!self->value || !self->index.some)
        return core_regions_bad_scope(pc, depth, error);
    *out = plan_value_clone(self->value);
    return true;
}

// lib.rs:218-229
bool core_regions_item_index(const struct core_regions_item *self, uint16_t depth, size_t pc,
                             struct plan_value *out, struct trap *error) {
    if (core_regions_item_forwards_payload(self))
        return self->outer->index(self->outer->self, depth, pc, out, error);
    if (depth != 0)
        return self->outer->index(self->outer->self, depth - 1, pc, out, error);
    if (!self->index.some)
        return core_regions_bad_scope(pc, depth, error);
    *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)self->index.value};
    return true;
}

// lib.rs:232-239
struct size_set core_regions_finish_reads(struct core_eval_scope *scope, struct size_set_option prior) {
    struct size_set *cells = scope->reads(scope->self);
    if (!cells || !prior.some)
        return (struct size_set){};
    struct size_set reads = REPLACE(cells, prior.value);
    EACH (x, reads)
        size_set_add(cells, *x);
    return reads;
}

// lib.rs:272-274
struct u32_option component_frame_owner(const struct component_frame *self) {
    return (struct u32_option){true, self->carrier_region};
}

// lib.rs:277-279
bool core_regions_caller_depth(uint16_t depth, size_t pc, uint16_t *out, struct trap *error) {
    if (depth == 0)
        return core_regions_bad_scope(pc, depth, error);
    *out = depth - 1;
    return true;
}

// The argument of a lazy prop, run once for the frame and kept with the reads it made.
static bool component_frame_lazy_prop(struct component_frame *self, const struct plan *plan, size_t index,
                                      size_t pc, size_t depth, struct plan_value_option *out,
                                      struct trap *error) {
    struct props *props = &self->props;
    while (props->lazy.cache.count <= index)
        PUSH(&props->lazy.cache, (struct plan_value_size_set_pair_option){});
    // A header, key and row can share the value but subscribe separately.
    struct plan_value_size_set_pair_option *cached = &props->lazy.cache.at[index];
    if (cached->some) {
        struct size_set *cells = self->outer->reads(self->outer->self);
        if (cells)
            EACH (x, cached->value.second)
                size_set_add(cells, *x);
        *out = (struct plan_value_option){true, plan_value_clone(&cached->value.first)};
        return true;
    }
    if (depth >= MAX_CALL_DEPTH) {
        *error = (struct trap){.kind = TRAP_CALL_DEPTH, .call_depth = {pc}};
        return false;
    }
    struct size_set *cells = self->outer->reads(self->outer->self);
    struct size_set_option prior = {};
    if (cells)
        prior = (struct size_set_option){true, TAKE(cells)};
    struct core_regions_item caller = core_regions_item_inputs(&self->context, self->outer, nullptr, nullptr);
    struct core_eval_scope caller_scope = core_regions_item_as_core_eval_scope(&caller);
    struct plan_value value = {};
    bool ok =
        exec_body_run_at_depth(&props->lazy.args.at[index], plan, &caller_scope, depth + 1, &value, error);
    struct size_set reads = core_regions_finish_reads(self->outer, prior);
    if (!ok)
        return false;
    props->lazy.cache.at[index] =
        (struct plan_value_size_set_pair_option){true, {plan_value_clone(&value), reads}};
    *out = (struct plan_value_option){true, value};
    return true;
}

// lib.rs:282-319
bool component_frame_component_prop(struct component_frame *self, const struct plan *plan, uint32_t derive,
                                    size_t pc, size_t depth, struct plan_value_option *out,
                                    struct trap *error) {
    if (derive < self->props_start)
        return self->outer->component_prop(self->outer->self, plan, derive, pc, depth, out, error);
    size_t index = derive - self->props_start;
    const struct props *props = &self->props;
    if (props->kind == PROPS_CAPTURED && index < props->captured.count) {
        *out = (struct plan_value_option){true, plan_value_clone(&props->captured.at[index])};
        return true;
    }
    if (props->kind == PROPS_LAZY && index < props->lazy.args.count)
        return component_frame_lazy_prop(self, plan, index, pc, depth, out, error);
    return self->outer->component_prop(self->outer->self, plan, derive, pc, depth, out, error);
}

// lib.rs:320-320
struct f64_option component_frame_clock(struct component_frame *self) {
    return self->outer->clock(self->outer->self);
}

// lib.rs:320-320
bool component_frame_derive(struct component_frame *self, uint32_t id, size_t pc, struct plan_value *out,
                            struct trap *error) {
    return self->outer->derive(self->outer->self, id, pc, out, error);
}

// lib.rs:320-320
struct core_eval_step_list_option component_frame_executable(const struct component_frame *self,
                                                             uint32_t id) {
    return self->outer->executable(self->outer->self, id);
}

// lib.rs:320-320
bool component_frame_mutation(struct component_frame *self, size_t id, bool failed, size_t pc,
                              struct plan_value *out, struct trap *error) {
    return self->outer->mutation(self->outer->self, id, failed, pc, out, error);
}

// lib.rs:320-320
bool component_frame_mutation_failure(struct component_frame *self, size_t id, size_t pc,
                                      struct plan_value *out, struct trap *error) {
    return self->outer->mutation_failure(self->outer->self, id, pc, out, error);
}

// lib.rs:320-320
struct size_set *component_frame_reads(struct component_frame *self) {
    return self->outer->reads(self->outer->self);
}

// lib.rs:320-320
void component_frame_refuse(struct component_frame *self, struct slice intent, struct slice message) {
    self->outer->refuse(self->outer->self, intent, message);
}

// lib.rs:320-320
bool component_frame_resource(struct component_frame *self, uint32_t id, enum resource_part part, size_t pc,
                              struct plan_value *out, struct trap *error) {
    return self->outer->resource(self->outer->self, id, part, pc, out, error);
}

// lib.rs:320-320
bool component_frame_resource_failure(struct component_frame *self, size_t id, size_t pc,
                                      struct plan_value *out, struct trap *error) {
    return self->outer->resource_failure(self->outer->self, id, pc, out, error);
}

// lib.rs:320-320
struct core_route_routes *component_frame_routes(const struct component_frame *self) {
    return self->outer->routes(self->outer->self);
}

// lib.rs:320-320
struct shareable *component_frame_shareable(const struct component_frame *self) {
    return self->outer->shareable(self->outer->self);
}

// lib.rs:320-320
struct siblings_plan_value_mut_size_set_mut_pair_option component_frame_siblings(
    struct component_frame *self) {
    if (!self->forward_siblings)
        return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
    return self->outer->siblings(self->outer->self);
}

// lib.rs:320-320
bool component_frame_slot(struct component_frame *self, uint32_t id, size_t pc, struct plan_value *out,
                          struct trap *error) {
    const struct plan_value *initial = u32_plan_value_map_get(self->initializing, id);
    if (initial) {
        *out = plan_value_clone(initial);
        return true;
    }
    return core_regions_read_slot(&self->context, self->outer, self->track_owned, id, pc, out, error);
}

// lib.rs:320-320
struct bindings_source_plan_value_list_size_plan_value_map_pair_option component_frame_slot_changes(
    const struct component_frame *self) {
    return self->outer->slot_changes(self->outer->self);
}

// lib.rs:320-320
struct cache_shared *component_frame_values(struct component_frame *self, struct u32_option region) {
    if (region.some && region.value == self->carrier_region)
        return &self->shared;
    return self->outer->values(self->outer->self, region);
}

// lib.rs:321-327
struct u16_option component_frame_cut(const struct component_frame *self, struct u32_option region) {
    if (region.some && region.value == self->carrier_region)
        return (struct u16_option){true, 0};
    return core_regions_cut_one_more(self->outer->cut(self->outer->self, region));
}

// lib.rs:328-330
bool component_frame_bound(const struct component_frame *self, uint16_t depth, size_t pc,
                           struct plan_value *out, struct trap *error) {
    uint16_t caller;
    if (!core_regions_caller_depth(depth, pc, &caller, error))
        return false;
    return self->outer->bound(self->outer->self, caller, pc, out, error);
}

// lib.rs:331-333
bool component_frame_item(const struct component_frame *self, uint16_t depth, size_t pc,
                          struct plan_value *out, struct trap *error) {
    uint16_t caller;
    if (!core_regions_caller_depth(depth, pc, &caller, error))
        return false;
    return self->outer->item(self->outer->self, caller, pc, out, error);
}

// lib.rs:334-336
bool component_frame_index(const struct component_frame *self, uint16_t depth, size_t pc,
                           struct plan_value *out, struct trap *error) {
    uint16_t caller;
    if (!core_regions_caller_depth(depth, pc, &caller, error))
        return false;
    return self->outer->index(self->outer->self, caller, pc, out, error);
}

// lib.rs:342-348
bool core_regions_budget_charge_pc(struct core_regions_budget *self, size_t bytes, size_t pc,
                                   struct trap *error) {
    self->value = bytes > SIZE_MAX - self->value ? SIZE_MAX : self->value + bytes;
    if (self->value > MAX_STRING) {
        *error = (struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {pc}};
        return false;
    }
    return true;
}

// lib.rs:360-368
struct core_regions_run core_regions_run_new(struct sole *hook) {
    return (struct core_regions_run){.hook = hook};
}

// lib.rs:370-376
struct size_size_size_triple core_regions_run_usage(const struct core_regions_run *self, size_t rows) {
    size_t outer = self->hook ? self->hook->outer_bytes(self->hook->self) : 0;
    return (struct size_size_size_triple){rows, self->budget.value, outer};
}

// lib.rs:378-384
bool core_regions_run_charge(struct core_regions_run *self, const struct plan *p, size_t bytes, size_t pc,
                             struct trap *error) {
    if (!core_regions_budget_charge_pc(&self->budget, bytes, pc, error))
        return false;
    return !self->hook || self->hook->charge_outer(self->hook->self, p, bytes, error);
}

// lib.rs:386-399
struct caller_scope core_regions_run_caller(const struct core_regions_run *self,
                                            const struct instances_context_plan_value *context,
                                            struct core_eval_scope *base) {
    bool track_owned = self->hook && self->hook->tracks_owned(self->hook->self);
    return (struct caller_scope){context, base, track_owned};
}

// lib.rs:401-427
bool core_regions_run_evaluate(struct core_regions_run *self, const struct exec_body *body,
                               const struct plan *p, struct core_eval_scope *scope, struct u32_option row,
                               struct plan_value *out, struct trap *error) {
    struct row_style_option *slot =
        row.some && self->hook ? self->hook->row_style(self->hook->self, row.value) : nullptr;
    if (!slot || (slot->some && slot->value.checks.count >= 16))
        return exec_body_run_with(body, &self->scratch, p, scope, out, error);
    struct size_set *reads = scope->reads(scope->self);
    if (!reads)
        return exec_body_run_with(body, &self->scratch, p, scope, out, error);
    struct size_set prior = TAKE(reads);
    bool ok = exec_body_run_with(body, &self->scratch, p, scope, out, error);
    reads = scope->reads(scope->self);
    if (ok && reads->count) {
        if (!slot->some)
            *slot = (struct row_style_option){true};
        struct exec_body_plan_value_pair check = {exec_body_clone(body), plan_value_clone(out)};
        PUSH(&slot->value.checks, check);
        core_regions_set_append(&slot->value.reads, reads);
    }
    core_regions_set_append(&prior, reads);
    *reads = prior;
    return ok;
}

// The hook that keeps a reused row's bytes, with the path of its site.
struct core_regions_reuse_hook {
    struct sole *hook;
    struct slice path;
};

static bool core_regions_reuse_retain(void *context, size_t outer) {
    struct core_regions_reuse_hook *keep = context;
    return !keep->hook || keep->hook->retain(keep->hook->self, keep->path, outer);
}

// lib.rs:429-455
bool core_regions_run_reuse(struct core_regions_run *self, struct core_eval_scope *scope, size_t position,
                            struct slice path, size_t rows, bool guard_unchanged) {
    struct siblings_plan_value_mut_size_set_mut_pair_option siblings = scope->siblings(scope->self);
    struct core_regions_reuse_hook keep = {self->hook, path};
    struct size_option bytes = siblings_plan_value_begin(
        siblings.value.first, position, path, siblings.value.second, core_regions_run_usage(self, rows),
        MAX_STRING - self->budget.value, guard_unchanged, core_regions_reuse_retain, &keep);
    if (bytes.some)
        self->budget.value += bytes.value;
    return bytes.some;
}

// lib.rs:457-460
void core_regions_run_finish(const struct core_regions_run *self, struct core_eval_scope *scope,
                             size_t position, size_t rows, bool first_else) {
    struct siblings_plan_value_mut_size_set_mut_pair_option siblings = scope->siblings(scope->self);
    siblings_plan_value_finish(siblings.value.first, position, siblings.value.second,
                               core_regions_run_usage(self, rows), first_else);
}

// lib.rs:464-476
bool core_regions_region_subject(const struct core_regions_region *self, const struct plan *p,
                                 struct core_eval_scope *scope, struct core_eval_scratch *scratch,
                                 struct plan_value *out, struct trap *error) {
    if (!exec_body_run_with(&self->subject, scratch, p, scope, out, error))
        return false;
    if (self->computed)
        *out = core_eval_one_nan(*out);
    return true;
}
