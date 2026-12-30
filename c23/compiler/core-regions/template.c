// engine/core-regions/src/template.rs
#include "../core-plan/core-plan.h"

static const size_t ARM_FLAGS_PER_WORD = (64 / ARM_FLAGS_BITS);

static size_t template_decimal_digits(struct u8_x21 *buf, uint64_t n);
static struct schedule_interval_u32_option template_outer_interval(const struct plan *p,
                                                                   struct bool_list skip);

// template.rs:69-74
uint64_t *arm_flags_word(struct arm_flags *self, size_t arm) {
    size_t i = arm / ARM_FLAGS_PER_WORD;
    if (i == 0)
        return &self->first;
    if (i - 1 >= self->rest.count)
        UNREACHABLE("arm flags word index out of range");
    return &self->rest.at[i - 1];
}

// template.rs:76-78
bool arm_flags_has(struct arm_flags *self, size_t arm, uint64_t flag) {
    return (*arm_flags_word(self, arm) & (flag << (ARM_FLAGS_BITS * (arm % ARM_FLAGS_PER_WORD)))) != 0;
}

// template.rs:80-84
bool arm_flags_mark(struct arm_flags *self, size_t arm, uint64_t flag) {
    uint64_t *word = arm_flags_word(self, arm);
    uint64_t mask = flag << (ARM_FLAGS_BITS * (arm % ARM_FLAGS_PER_WORD));
    uint64_t old = *word;
    *word = old | mask;
    return (old & mask) == 0;
}

// template.rs:140-142
struct slice_option template_fresh_identity(const struct template_fresh *self, size_t arg1,
                                            const struct plan_value *arg2) {
    (void)self;
    (void)arg1;
    (void)arg2;
    return (struct slice_option){};
}

// template.rs:143-145
struct size_option template_fresh_stands(const struct template_fresh *self, size_t arg1,
                                         const struct plan_value *arg2) {
    (void)self;
    (void)arg1;
    (void)arg2;
    return (struct size_option){};
}

// template.rs:146-148
struct slice template_fresh_at(const struct template_fresh *self, size_t arg1) {
    (void)self;
    (void)arg1;
    UNREACHABLE("a fresh render names no kept identity");
}

// template.rs:149-151
size_t template_fresh_charged(const struct template_fresh *self) {
    return self->value;
}

// template.rs:193-198
struct scope_path scope_path_enter(const struct component_link *link) {
    return (struct scope_path){.chain = &link->frame, .call = link->call.some ? &link->call.value : nullptr};
}

// template.rs:200-208
struct instances_context_plan_value_ref_u32_scope_path_triple_option scope_path_fill(struct scope_path self,
                                                                                     uint32_t def,
                                                                                     struct sole *hook) {
    const struct slot_link *link = self.call;
    while (link && link->def != def)
        link = link->caller.call;
    if (!link || !link->slot_arm.some)
        return (struct instances_context_plan_value_ref_u32_scope_path_triple_option){};
    if (hook)
        hook->entered_fill(hook->self);
    return (struct instances_context_plan_value_ref_u32_scope_path_triple_option){
        true, {link->context, link->slot_arm.value, link->caller}};
}

// template.rs:210-233
struct sole_site scope_path_site(struct scope_path self, uint32_t region,
                                 struct slice_slice_u32_size_tuple arg2,
                                 const struct instances_context_plan_value *context, uint16_t depth) {
    struct enclosing_list frames = {};
    for (const struct template_link *link = self.chain; link; link = link->up)
        PUSH(&frames, enclosing_clone(&link->frame));
    REVERSE(&frames);
    struct u32_option call = {};
    if (self.call)
        call = (struct u32_option){true, self.call->use_id};
    return (struct sole_site){
        .region = region,
        .depth = depth,
        .path = arg2.second,
        .node = arg2.first,
        .before = arg2.third,
        .charged = arg2.fourth,
        .frames = frames,
        .context = instances_context_plan_value_clone(context),
        .call = call,
    };
}

// template.rs:245-256
bool caller_scope_component_prop(struct caller_scope *self, const struct plan *plan, uint32_t derive,
                                 size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    const struct plan_value *v = instances_context_plan_value_component_prop(self->context, derive);
    if (v) {
        *out = (struct plan_value_option){true, plan_value_clone(v)};
        return true;
    }
    return self->base->component_prop(self->base->self, plan, derive, pc, depth, out, error);
}

// template.rs:257-259
bool caller_scope_slot(struct caller_scope *self, uint32_t id, size_t pc, struct plan_value *out,
                       struct trap *error) {
    return core_regions_read_slot(self->context, self->base, self->track_owned, id, pc, out, error);
}

// template.rs:260-260
struct f64_option caller_scope_clock(struct caller_scope *self) {
    return self->base->clock(self->base->self);
}

// template.rs:260-260
bool caller_scope_derive(struct caller_scope *self, uint32_t id, size_t pc, struct plan_value *out,
                         struct trap *error) {
    return self->base->derive(self->base->self, id, pc, out, error);
}

// template.rs:260-260
struct core_eval_step_list_option caller_scope_executable(const struct caller_scope *self, uint32_t id) {
    return self->base->executable(self->base->self, id);
}

// template.rs:260-260
bool caller_scope_mutation(struct caller_scope *self, size_t id, bool failed, size_t pc,
                           struct plan_value *out, struct trap *error) {
    return self->base->mutation(self->base->self, id, failed, pc, out, error);
}

// template.rs:260-260
bool caller_scope_mutation_failure(struct caller_scope *self, size_t id, size_t pc, struct plan_value *out,
                                   struct trap *error) {
    return self->base->mutation_failure(self->base->self, id, pc, out, error);
}

// template.rs:260-260
struct size_set *caller_scope_reads(struct caller_scope *self) {
    return self->base->reads(self->base->self);
}

// template.rs:260-260
void caller_scope_refuse(struct caller_scope *self, struct slice intent, struct slice message) {
    self->base->refuse(self->base->self, intent, message);
}

// template.rs:260-260
bool caller_scope_resource(struct caller_scope *self, uint32_t id, enum resource_part part, size_t pc,
                           struct plan_value *out, struct trap *error) {
    return self->base->resource(self->base->self, id, part, pc, out, error);
}

// template.rs:260-260
bool caller_scope_resource_failure(struct caller_scope *self, size_t id, size_t pc, struct plan_value *out,
                                   struct trap *error) {
    return self->base->resource_failure(self->base->self, id, pc, out, error);
}

// template.rs:260-260
struct core_route_routes *caller_scope_routes(const struct caller_scope *self) {
    return self->base->routes(self->base->self);
}

// template.rs:260-260
struct bindings_source_plan_value_list_size_plan_value_map_pair_option caller_scope_slot_changes(
    const struct caller_scope *self) {
    return self->base->slot_changes(self->base->self);
}

// template.rs:262-262
struct shareable *caller_scope_shareable(const struct caller_scope *self) {
    return self->base->shareable(self->base->self);
}

// template.rs:262-262
struct cache_shared *caller_scope_values(struct caller_scope *self, struct u32_option region) {
    return self->base->values(self->base->self, region);
}

// template.rs:263-263
bool caller_scope_bound(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out,
                        struct trap *error) {
    const struct plan_value *v = instances_context_plan_value_bound(self->context, depth);
    if (!v) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
        return false;
    }
    *out = plan_value_clone(v);
    return true;
}

// template.rs:263-263
struct u16_option caller_scope_cut(const struct caller_scope *self, struct u32_option region) {
    return instances_context_plan_value_cut(self->context, region);
}

// template.rs:263-263
bool caller_scope_index(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out,
                        struct trap *error) {
    struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(self->context, depth);
    if (!item.some) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
        return false;
    }
    *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)item.value.second};
    return true;
}

// template.rs:263-263
bool caller_scope_item(const struct caller_scope *self, uint16_t depth, size_t pc, struct plan_value *out,
                       struct trap *error) {
    struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(self->context, depth);
    if (!item.some) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
        return false;
    }
    *out = plan_value_clone(item.value.first);
    return true;
}

// template.rs:300-312
struct sole_site sole_site_root(uint32_t region) {
    return (struct sole_site){
        .region = region,
        .depth = 0,
        .path = TEXT("/0"),
        .node = {},
        .before = 0,
        .charged = 0,
        .frames = {},
        .context = instances_context_plan_value_default(),
        .call = {},
    };
}

// template.rs:314-321
bool sole_site_literal_argument(const struct sole_site *self, const struct plan *p, uint32_t derive) {
    if (!self->call.some)
        return false;
    const struct component_uses_row *caller = plan_component_use(p, self->call.value);
    const struct component_defs_row *def = plan_component_def(p, caller->def);
    if (derive < def->props.start)
        return false;
    uint32_t i = derive - def->props.start;
    if (i >= caller->args.len)
        return false;
    struct plan_code expr = plan_arg(p, caller->args.start + i)->expr;
    return store_literal(plan_code_at(p, expr)).some;
}

// Runs `body` in the scope that the enclosing frames describe, outermost first.
typedef void (*within_body)(void *context, struct core_eval_scope *scope);

static void template_within(struct enclosing_list frames, struct core_eval_scope *scope, within_body body,
                            void *context) {
    if (!frames.count) {
        body(context, scope);
        return;
    }
    struct enclosing *e = &frames.at[0];
    struct enclosing_list rest = SUBLIST(frames, 1, frames.count);
    if (e->lazy) {
        struct plan_value_size_set_pair_option_list cache = {};
        struct component_frame frame = components_call_frame(e->lazy, e->region, &e->context, scope, false,
                                                             (struct plan_value_list_option){}, &cache);
        struct core_eval_scope inner = component_frame_as_core_eval_scope(&frame);
        template_within(rest, &inner, body, context);
        return;
    }
    struct core_regions_item item = core_regions_item_branch(scope, (struct u32_option){true, e->region},
                                                             e->value.some ? &e->value.value : nullptr);
    item.index = e->index;
    item.context = instances_context_plan_value_clone(&e->context);
    struct core_eval_scope inner = core_regions_item_as_core_eval_scope(&item);
    template_within(rest, &inner, body, context);
}

// Each `within` instance: the closure's result goes to its own out and error.
struct within_bool_rows_failure {
    bool (*f)(void *context, struct core_eval_scope *, bool *out, struct rows_failure *error);
    void *context;
    bool *out;
    struct rows_failure *error;
    bool ok;
};

static void within_run_bool_rows_failure(void *context, struct core_eval_scope *scope) {
    struct within_bool_rows_failure *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_bool_rows_failure_result(struct enclosing_list frames, struct core_eval_scope *scope,
                                              bool (*f)(void *context, struct core_eval_scope *, bool *out,
                                                        struct rows_failure *error),
                                              void *context, bool *out, struct rows_failure *error) {
    struct within_bool_rows_failure c = {f, context, out, error, false};
    template_within(frames, scope, within_run_bool_rows_failure, &c);
    return c.ok;
}

struct within_forest_pending_trap {
    bool (*f)(void *context, struct core_eval_scope *, struct forest_pending *out, struct trap *error);
    void *context;
    struct forest_pending *out;
    struct trap *error;
    bool ok;
};

static void within_run_forest_pending_trap(void *context, struct core_eval_scope *scope) {
    struct within_forest_pending_trap *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_forest_pending_trap_result(struct enclosing_list frames, struct core_eval_scope *scope,
                                                bool (*f)(void *context, struct core_eval_scope *,
                                                          struct forest_pending *out, struct trap *error),
                                                void *context, struct forest_pending *out,
                                                struct trap *error) {
    struct within_forest_pending_trap c = {f, context, out, error, false};
    template_within(frames, scope, within_run_forest_pending_trap, &c);
    return c.ok;
}

struct within_forest_window_trap {
    bool (*f)(void *context, struct core_eval_scope *,
              struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error);
    void *context;
    struct forest_window_core_tree_node_plan_value_list_pair *out;
    struct trap *error;
    bool ok;
};

static void within_run_forest_window_trap(void *context, struct core_eval_scope *scope) {
    struct within_forest_window_trap *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_forest_window_core_tree_node_plan_value_list_pair_trap_result(
    struct enclosing_list frames, struct core_eval_scope *scope,
    bool (*f)(void *context, struct core_eval_scope *,
              struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error),
    void *context, struct forest_window_core_tree_node_plan_value_list_pair *out, struct trap *error) {
    struct within_forest_window_trap c = {f, context, out, error, false};
    template_within(frames, scope, within_run_forest_window_trap, &c);
    return c.ok;
}

struct within_list_patch_rows_failure {
    bool (*f)(void *context, struct core_eval_scope *, struct list_patch *out, struct rows_failure *error);
    void *context;
    struct list_patch *out;
    struct rows_failure *error;
    bool ok;
};

static void within_run_list_patch_rows_failure(void *context, struct core_eval_scope *scope) {
    struct within_list_patch_rows_failure *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_list_patch_rows_failure_result(
    struct enclosing_list frames, struct core_eval_scope *scope,
    bool (*f)(void *context, struct core_eval_scope *, struct list_patch *out, struct rows_failure *error),
    void *context, struct list_patch *out, struct rows_failure *error) {
    struct within_list_patch_rows_failure c = {f, context, out, error, false};
    template_within(frames, scope, within_run_list_patch_rows_failure, &c);
    return c.ok;
}

struct within_occurrences_trap {
    bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error);
    void *context;
    struct occurrences *out;
    struct trap *error;
    bool ok;
};

static void within_run_occurrences_trap(void *context, struct core_eval_scope *scope) {
    struct within_occurrences_trap *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_occurrences_trap_result(struct enclosing_list frames, struct core_eval_scope *scope,
                                             bool (*f)(void *context, struct core_eval_scope *,
                                                       struct occurrences *out, struct trap *error),
                                             void *context, struct occurrences *out, struct trap *error) {
    struct within_occurrences_trap c = {f, context, out, error, false};
    template_within(frames, scope, within_run_occurrences_trap, &c);
    return c.ok;
}

struct within_realized_trap {
    bool (*f)(void *context, struct core_eval_scope *, struct realized *out, struct trap *error);
    void *context;
    struct realized *out;
    struct trap *error;
    bool ok;
};

static void within_run_realized_trap(void *context, struct core_eval_scope *scope) {
    struct within_realized_trap *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_realized_trap_result(struct enclosing_list frames, struct core_eval_scope *scope,
                                          bool (*f)(void *context, struct core_eval_scope *,
                                                    struct realized *out, struct trap *error),
                                          void *context, struct realized *out, struct trap *error) {
    struct within_realized_trap c = {f, context, out, error, false};
    template_within(frames, scope, within_run_realized_trap, &c);
    return c.ok;
}

struct within_rendered_child_trap {
    bool (*f)(void *context, struct core_eval_scope *, struct rendered_child *out, struct trap *error);
    void *context;
    struct rendered_child *out;
    struct trap *error;
    bool ok;
};

static void within_run_rendered_child_trap(void *context, struct core_eval_scope *scope) {
    struct within_rendered_child_trap *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_rendered_child_trap_result(struct enclosing_list frames, struct core_eval_scope *scope,
                                                bool (*f)(void *context, struct core_eval_scope *,
                                                          struct rendered_child *out, struct trap *error),
                                                void *context, struct rendered_child *out,
                                                struct trap *error) {
    struct within_rendered_child_trap c = {f, context, out, error, false};
    template_within(frames, scope, within_run_rendered_child_trap, &c);
    return c.ok;
}

struct within_rows_patch_option_rows_failure {
    bool (*f)(void *context, struct core_eval_scope *, struct rows_patch_option *out,
              struct rows_failure *error);
    void *context;
    struct rows_patch_option *out;
    struct rows_failure *error;
    bool ok;
};

static void within_run_rows_patch_option_rows_failure(void *context, struct core_eval_scope *scope) {
    struct within_rows_patch_option_rows_failure *c = context;
    c->ok = c->f(c->context, scope, c->out, c->error);
}

// template.rs:378-399
bool template_within_rows_patch_option_rows_failure_result(struct enclosing_list frames,
                                                           struct core_eval_scope *scope,
                                                           bool (*f)(void *context, struct core_eval_scope *,
                                                                     struct rows_patch_option *out,
                                                                     struct rows_failure *error),
                                                           void *context, struct rows_patch_option *out,
                                                           struct rows_failure *error) {
    struct within_rows_patch_option_rows_failure c = {f, context, out, error, false};
    template_within(frames, scope, within_run_rows_patch_option_rows_failure, &c);
    return c.ok;
}

struct within_size_size_section_triple_option {
    struct size_size_section_triple_option (*f)(void *context, struct core_eval_scope *);
    void *context;
    struct size_size_section_triple_option result;
};

static void within_run_size_size_section_triple_option(void *context, struct core_eval_scope *scope) {
    struct within_size_size_section_triple_option *c = context;
    c->result = c->f(c->context, scope);
}

// template.rs:378-399
struct size_size_section_triple_option template_within_size_size_section_triple_option(
    struct enclosing_list frames, struct core_eval_scope *scope,
    struct size_size_section_triple_option (*f)(void *context, struct core_eval_scope *), void *context) {
    struct within_size_size_section_triple_option c = {f, context, {}};
    template_within(frames, scope, within_run_size_size_section_triple_option, &c);
    return c.result;
}

// template.rs:408-415
bool template_window_inputs_bool(const struct instances_context_plan_value *context,
                                 struct core_eval_scope *scope,
                                 void (*record)(void *context, struct window_read), void *record_context,
                                 bool (*f)(void *context, struct core_eval_scope *), void *f_context) {
    struct core_regions_item item = core_regions_item_inputs(context, scope, record, record_context);
    struct core_eval_scope inner = core_regions_item_as_core_eval_scope(&item);
    return f(f_context, &inner);
}

// template.rs:408-415
bool template_window_inputs_occurrences_trap_result(
    const struct instances_context_plan_value *context, struct core_eval_scope *scope,
    void (*record)(void *context, struct window_read), void *record_context,
    bool (*f)(void *context, struct core_eval_scope *, struct occurrences *out, struct trap *error),
    void *f_context, struct occurrences *out, struct trap *error) {
    struct core_regions_item item = core_regions_item_inputs(context, scope, record, record_context);
    struct core_eval_scope inner = core_regions_item_as_core_eval_scope(&item);
    return f(f_context, &inner, out, error);
}

// template.rs:408-415
bool template_window_inputs_plan_value_trap_result(
    const struct instances_context_plan_value *context, struct core_eval_scope *scope,
    void (*record)(void *context, struct window_read), void *record_context,
    bool (*f)(void *context, struct core_eval_scope *, struct plan_value *out, struct trap *error),
    void *f_context, struct plan_value *out, struct trap *error) {
    struct core_regions_item item = core_regions_item_inputs(context, scope, record, record_context);
    struct core_eval_scope inner = core_regions_item_as_core_eval_scope(&item);
    return f(f_context, &inner, out, error);
}

// template.rs:408-415
bool template_window_inputs_rendered_trap_result(
    const struct instances_context_plan_value *context, struct core_eval_scope *scope,
    void (*record)(void *context, struct window_read), void *record_context,
    bool (*f)(void *context, struct core_eval_scope *, struct rendered *out, struct trap *error),
    void *f_context, struct rendered *out, struct trap *error) {
    struct core_regions_item item = core_regions_item_inputs(context, scope, record, record_context);
    struct core_eval_scope inner = core_regions_item_as_core_eval_scope(&item);
    return f(f_context, &inner, out, error);
}

// template.rs:419-427
struct slice template_address(struct slice path, struct slice key) {
    struct builder out = {};
    put(&out, path);
    put_byte(&out, ':');
    template_push_decimal(&out, key.length);
    put_byte(&out, ':');
    put(&out, key);
    return built(&out);
}

// template.rs:430-435
struct slice template_address_tag(struct slice path, uint8_t tag, uint32_t id) {
    struct u8_x21 buf = {};
    size_t at = template_decimal_digits(&buf, id) - 1;
    buf.at[at] = tag;
    return template_address(path, (struct slice){(const char *)buf.at + at, (uint32_t)(21 - at)});
}

// template.rs:438-453
struct slice_list template_occurrences(struct slice address) {
    struct slice_list out = {};
    for (;;) {
        while (slice_starts(address, TEXT("/"))) {
            struct slice position = slice_from(address, 1);
            uint32_t digits = 0;
            while (digits < position.length && is_ascii_digit(position.at[digits]))
                digits++;
            if (!digits)
                return out;
            address = slice_from(position, digits);
        }
        if (!slice_starts(address, TEXT(":")))
            return out;
        struct slice length = {}, rest = {};
        if (!slice_split_once(slice_from(address, 1), TEXT(":"), &length, &rest))
            return out;
        size_t len = 0;
        if (!slice_size(length, &len) || len > rest.length)
            return out;
        if (len < rest.length && (rest.at[len] & 0xC0) == 0x80)
            return out;
        PUSH(&out, slice_to(rest, len));
        address = slice_from(rest, len);
    }
}

// template.rs:455-465
static size_t template_decimal_digits(struct u8_x21 *buf, uint64_t n) {
    size_t at = sizeof buf->at;
    for (;;) {
        at--;
        buf->at[at] = (uint8_t)('0' + n % 10);
        n /= 10;
        if (!n)
            return at;
    }
}

// template.rs:468-470
void template_push_decimal(struct builder *out, size_t n) {
    template_push_u64(out, n);
}

// template.rs:472-476
void template_push_u64(struct builder *out, uint64_t n) {
    struct u8_x21 buf = {};
    size_t at = template_decimal_digits(&buf, n);
    put(out, (struct slice){(const char *)buf.at + at, (uint32_t)(21 - at)});
}

// template.rs:487-514
bool row_style_unchanged(const struct row_style *self, const struct plan *p, struct core_eval_scope *scope,
                         struct core_eval_scratch *scratch, const struct sole_site *site,
                         const struct plan_value *item, size_t index) {
    struct size_set *reads = scope->reads(scope->self);
    if (!reads)
        return false;
    struct size_set earlier = TAKE(reads);
    struct core_regions_item frame_item =
        core_regions_item_row(scope, (struct u32_option){true, site->region}, item, index);
    frame_item.context = instances_context_plan_value_clone(&site->context);
    frame_item.track_owned = true;
    struct core_eval_scope frame = core_regions_item_as_core_eval_scope(&frame_item);
    bool matched = true;
    for (uint32_t i = 0; i < self->checks.count && matched; i++) {
        const struct exec_body_plan_value_pair *check = &self->checks.at[i];
        struct plan_value value = {};
        struct trap error = {};
        matched = exec_body_run_with(&check->first, scratch, p, &frame, &value, &error)
                  && core_eval_equivalent(&check->second, &value);
    }
    reads = scope->reads(scope->self);
    bool same = matched && size_set_equal(*reads, self->reads);
    *reads = earlier;
    return same;
}

// template.rs:529-531
struct schedule_interval_u32_option template_interval(const struct plan *p) {
    return template_outer_interval(p, plan_component_regions(p));
}

static struct u32_option_u32_pair template_node_parent_order(void *context, uint32_t id) {
    struct nodes_row n = plan_node(context, id);
    return (struct u32_option_u32_pair){n.parent, n.order};
}

// template.rs:533-552
static struct schedule_interval_u32_option template_outer_interval(const struct plan *p,
                                                                   struct bool_list skip) {
    struct u32_option_u32_pair_list sites = {};
    for (uint32_t i = 0; i < p->regions.count; i++) {
        const struct regions_row *r = &p->regions.at[i];
        if (!r->arm.some && !skip.at[i])
            PUSH(&sites, ((struct u32_option_u32_pair){r->parent, r->order}));
    }
    for (uint32_t i = 0; i < p->component_uses.count; i++) {
        const struct component_uses_row *u = &p->component_uses.at[i];
        if (!u->arm.some)
            PUSH(&sites, ((struct u32_option_u32_pair){u->parent, u->order}));
    }
    return schedule_interval_u32_common(sites, template_node_parent_order, (void *)p);
}

// template.rs:557-559
struct u32_option template_layout_parent(const struct plan *p, const struct nodes_row *n) {
    return plan_layout_parent(p, n);
}

static struct u32_option template_node_arm(void *context, uint32_t id) {
    return plan_node(context, id).arm;
}

static uint32_t template_order_of(void *context, struct schedule_site site) {
    const struct plan *p = context;
    switch (site.kind) {
    case SCHEDULE_SITE_BRANCH:
        return p->regions.at[site.branch].order;
    case SCHEDULE_SITE_USE:
        return p->component_uses.at[site.use].order;
    case SCHEDULE_SITE_SLOT:
        return p->component_slots.at[site.slot].order;
    case SCHEDULE_SITE_NODE:
        return plan_node(p, site.node).order;
    }
    UNREACHABLE("a schedule site has an unknown kind");
}

// template.rs:561-620
bool template_build_topology(const struct plan *p, struct component_scope_list scopes,
                             struct layout_kind_option (*root_kind)(void *context, const struct nodes_row *),
                             void *context, struct topology *out, struct slice *error) {
    if (scopes.count != p->component_uses.count) {
        *error = TEXT("components.unlinked");
        return false;
    }
    struct bool_list skip_regions = plan_component_regions(p);
    struct schedule_interval_u32_option span_option = template_outer_interval(p, skip_regions);
    if (!span_option.some) {
        *error = TEXT("regions.container");
        return false;
    }
    struct schedule_interval_u32 span = span_option.value;
    struct nodes_row root = plan_node(p, span.parent);
    if (root.arm.some) {
        *error = TEXT("regions.container");
        return false;
    }
    struct layout_kind_option kind = root_kind(context, &root);
    if (!kind.some
        || !(layout_kind_accepts_child(kind.value, LAYOUT_KIND_CONTAINER) || kind.value == LAYOUT_KIND_TEXT
             || kind.value == LAYOUT_KIND_ABSENT_TEXT)) {
        *error = TEXT("regions.container");
        return false;
    }
    struct core_schedule_place_list nodes = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        PUSH(&nodes, ((struct core_schedule_place){n->arm, n->parent, n->order}));
    }
    struct core_schedule_place_list regions = {};
    for (uint32_t i = 0; i < p->regions.count; i++) {
        const struct regions_row *r = &p->regions.at[i];
        PUSH(&regions, ((struct core_schedule_place){r->arm, r->parent, r->order}));
    }
    struct core_schedule_place_list uses = {};
    for (uint32_t i = 0; i < p->component_uses.count; i++) {
        const struct component_uses_row *u = &p->component_uses.at[i];
        PUSH(&uses, ((struct core_schedule_place){u->arm, u->parent, u->order}));
    }
    struct core_schedule_place_list slots = {};
    for (uint32_t i = 0; i < p->component_slots.count; i++) {
        const struct component_slots_row *s = &p->component_slots.at[i];
        PUSH(&slots, ((struct core_schedule_place){s->arm, s->parent, s->order}));
    }
    if (!topology_from_places(span, p->arms.count, nodes, template_node_arm, (void *)p, regions, uses, slots,
                              skip_regions, template_order_of, (void *)p, out, error))
        return false;
    for (uint32_t i = 0; i < p->regions.count; i++) {
        const struct regions_row *r = &p->regions.at[i];
        if (skip_regions.at[i])
            continue;
        bool shape = (r->kind == REGION_KIND_WHEN && (r->arms.len == 1 || r->arms.len == 2))
                     || (r->kind == REGION_KIND_MATCH && r->arms.len == 2)
                     || (r->kind == REGION_KIND_EACH && r->arms.len == 1);
        if (!shape) {
            *error = TEXT("regions.arm-shape");
            return false;
        }
    }
    return true;
}

// The callbacks of `template_template_check`, which carry its kind and field checks.
struct template_check_context {
    struct layout_kind_option (*kind)(void *context, const struct nodes_row *);
    void *kind_context;
    bool (*field)(void *context, struct bindings_row, struct properties_field_option *out,
                  struct slice *error);
    void *field_context;
};

static bool template_check_node(void *context, const struct nodes_row *node, struct slice *error) {
    struct template_check_context *c = context;
    if (c->kind(c->kind_context, node).some)
        return true;
    *error = TEXT("regions.arm-shape");
    return false;
}

static bool template_check_field(void *context, struct bindings_row binding, struct slice *error) {
    struct template_check_context *c = context;
    struct properties_field_option field = {};
    return c->field(c->field_context, binding, &field, error);
}

// template.rs:625-639
bool template_template_check(const struct plan *p, struct component_scope_list scopes,
                             struct layout_kind_option (*kind)(void *context, const struct nodes_row *),
                             void *kind_context,
                             bool (*field)(void *context, struct bindings_row,
                                           struct properties_field_option *out, struct slice *error),
                             void *field_context, struct slice *error) {
    struct topology tree = {};
    if (!template_build_topology(p, scopes, kind, kind_context, &tree, error))
        return false;
    struct template_check_context c = {kind, kind_context, field, field_context};
    return store_check_bindings(p, &tree, scopes, template_check_node, &c, template_check_field, &c, error);
}
