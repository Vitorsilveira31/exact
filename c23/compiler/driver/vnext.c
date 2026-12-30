// contract/cli/src/vnext.rs
#include "driver.h"

static bool vnext_eval_code(const struct plan *plan, struct plan_code code, struct syntax_span span,
                            struct plan_value *out, struct compile_error *error);
static void vnext_put_value(struct builder *b, const struct plan_value *value);

// The trap of a read that the pure scope does not take.
static bool pure_assert_scope_malformed(size_t pc, struct trap *error) {
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

// The evaluator's scope of a `PureAssertScope`. The Rust type implements `slot`, `derive`, `executable` and
// `cut`; the other methods of the `Scope` trait keep their defaults.
static bool pure_assert_scope_as_core_eval_scope__component_prop(
    [[maybe_unused]] void *self, [[maybe_unused]] const struct plan *plan, [[maybe_unused]] uint32_t derive,
    [[maybe_unused]] size_t pc, [[maybe_unused]] size_t depth, struct plan_value_option *out,
    [[maybe_unused]] struct trap *error) {
    *out = (struct plan_value_option){};
    return true;
}

static bool pure_assert_scope_as_core_eval_scope__indexes_derives([[maybe_unused]] void *self) {
    return false;
}

static struct core_route_routes *pure_assert_scope_as_core_eval_scope__routes([[maybe_unused]] void *self) {
    return nullptr;
}

static void pure_assert_scope_as_core_eval_scope__note_route_reset([[maybe_unused]] void *self) {}

static struct f64_option pure_assert_scope_as_core_eval_scope__clock([[maybe_unused]] void *self) {
    return (struct f64_option){};
}

static bool pure_assert_scope_as_core_eval_scope__geometry([[maybe_unused]] void *self,
                                                           [[maybe_unused]] enum stdlib op,
                                                           [[maybe_unused]] struct plan_value_list args,
                                                           size_t pc, [[maybe_unused]] struct plan_value *out,
                                                           struct trap *error) {
    *error = (struct trap){TRAP_MISSING_CAPABILITY,
                           .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__enter_visit([[maybe_unused]] void *self,
                                                              [[maybe_unused]] const struct plan_value *entry,
                                                              [[maybe_unused]] bool *out,
                                                              struct trap *error) {
    return pure_assert_scope_malformed(0, error);
}

static bool pure_assert_scope_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc,
                                                       struct plan_value *out, struct trap *error) {
    return pure_assert_scope_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option
pure_assert_scope_as_core_eval_scope__slot_changes([[maybe_unused]] void *self) {
    return (struct bindings_source_plan_value_list_size_plan_value_map_pair_option){};
}

static bool pure_assert_scope_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc,
                                                         struct plan_value *out, struct trap *error) {
    return pure_assert_scope_derive(self, index, pc, out, error);
}

static bool pure_assert_scope_as_core_eval_scope__resource([[maybe_unused]] void *self,
                                                           [[maybe_unused]] uint32_t index,
                                                           [[maybe_unused]] enum resource_part part,
                                                           size_t pc, [[maybe_unused]] struct plan_value *out,
                                                           struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static struct core_eval_step_list_option pure_assert_scope_as_core_eval_scope__executable(void *self,
                                                                                          uint32_t id) {
    return pure_assert_scope_executable(self, id);
}

static struct shareable *pure_assert_scope_as_core_eval_scope__shareable([[maybe_unused]] void *self) {
    return nullptr;
}

static struct cache_shared *pure_assert_scope_as_core_eval_scope__values(
    [[maybe_unused]] void *self, [[maybe_unused]] struct u32_option region) {
    return nullptr;
}

static struct u16_option pure_assert_scope_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return pure_assert_scope_cut(self, region);
}

static bool pure_assert_scope_as_core_eval_scope__param([[maybe_unused]] void *self, uint16_t index,
                                                        size_t pc, [[maybe_unused]] struct plan_value *out,
                                                        struct trap *error) {
    *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__index([[maybe_unused]] void *self, uint16_t depth,
                                                        size_t pc, [[maybe_unused]] struct plan_value *out,
                                                        struct trap *error) {
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__bound([[maybe_unused]] void *self, uint16_t depth,
                                                        size_t pc, [[maybe_unused]] struct plan_value *out,
                                                        struct trap *error) {
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__item([[maybe_unused]] void *self, uint16_t depth, size_t pc,
                                                       [[maybe_unused]] struct plan_value *out,
                                                       struct trap *error) {
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__store([[maybe_unused]] void *self, uint32_t slot,
                                                        [[maybe_unused]] struct plan_value value, size_t pc,
                                                        struct trap *error) {
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool pure_assert_scope_as_core_eval_scope__demand([[maybe_unused]] void *self,
                                                         [[maybe_unused]] size_t resource,
                                                         [[maybe_unused]] enum demand demand, size_t pc,
                                                         struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__mutation([[maybe_unused]] void *self,
                                                           [[maybe_unused]] size_t index,
                                                           [[maybe_unused]] bool failed, size_t pc,
                                                           [[maybe_unused]] struct plan_value *out,
                                                           struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__resource_failure([[maybe_unused]] void *self,
                                                                   [[maybe_unused]] size_t index, size_t pc,
                                                                   [[maybe_unused]] struct plan_value *out,
                                                                   struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__mutation_failure([[maybe_unused]] void *self,
                                                                   [[maybe_unused]] size_t index, size_t pc,
                                                                   [[maybe_unused]] struct plan_value *out,
                                                                   struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__send([[maybe_unused]] void *self,
                                                       [[maybe_unused]] size_t index,
                                                       [[maybe_unused]] struct str_id source,
                                                       [[maybe_unused]] struct plan_value_list args,
                                                       size_t pc, struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__send_key([[maybe_unused]] void *self,
                                                           [[maybe_unused]] struct plan_value key, size_t pc,
                                                           struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__command([[maybe_unused]] void *self,
                                                          [[maybe_unused]] struct str_id name,
                                                          [[maybe_unused]] struct plan_value_list args,
                                                          size_t pc, struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static bool pure_assert_scope_as_core_eval_scope__call_action_prop(
    [[maybe_unused]] void *self, [[maybe_unused]] uint32_t prop, [[maybe_unused]] struct plan_value_list args,
    size_t pc, struct trap *error) {
    return pure_assert_scope_malformed(pc, error);
}

static void pure_assert_scope_as_core_eval_scope__refuse([[maybe_unused]] void *self,
                                                         [[maybe_unused]] struct slice intent,
                                                         [[maybe_unused]] struct slice message) {}

static struct siblings_plan_value_mut_size_set_mut_pair_option pure_assert_scope_as_core_eval_scope__siblings(
    [[maybe_unused]] void *self) {
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *pure_assert_scope_as_core_eval_scope__reads([[maybe_unused]] void *self) {
    return nullptr;
}

struct core_eval_scope pure_assert_scope_as_core_eval_scope(struct pure_assert_scope *self) {
    return (struct core_eval_scope){
        .self = self,
        .component_prop = pure_assert_scope_as_core_eval_scope__component_prop,
        .indexes_derives = pure_assert_scope_as_core_eval_scope__indexes_derives,
        .routes = pure_assert_scope_as_core_eval_scope__routes,
        .note_route_reset = pure_assert_scope_as_core_eval_scope__note_route_reset,
        .clock = pure_assert_scope_as_core_eval_scope__clock,
        .geometry = pure_assert_scope_as_core_eval_scope__geometry,
        .enter_visit = pure_assert_scope_as_core_eval_scope__enter_visit,
        .slot = pure_assert_scope_as_core_eval_scope__slot,
        .slot_changes = pure_assert_scope_as_core_eval_scope__slot_changes,
        .derive = pure_assert_scope_as_core_eval_scope__derive,
        .resource = pure_assert_scope_as_core_eval_scope__resource,
        .executable = pure_assert_scope_as_core_eval_scope__executable,
        .shareable = pure_assert_scope_as_core_eval_scope__shareable,
        .values = pure_assert_scope_as_core_eval_scope__values,
        .cut = pure_assert_scope_as_core_eval_scope__cut,
        .param = pure_assert_scope_as_core_eval_scope__param,
        .index = pure_assert_scope_as_core_eval_scope__index,
        .bound = pure_assert_scope_as_core_eval_scope__bound,
        .item = pure_assert_scope_as_core_eval_scope__item,
        .store = pure_assert_scope_as_core_eval_scope__store,
        .demand = pure_assert_scope_as_core_eval_scope__demand,
        .mutation = pure_assert_scope_as_core_eval_scope__mutation,
        .resource_failure = pure_assert_scope_as_core_eval_scope__resource_failure,
        .mutation_failure = pure_assert_scope_as_core_eval_scope__mutation_failure,
        .send = pure_assert_scope_as_core_eval_scope__send,
        .send_key = pure_assert_scope_as_core_eval_scope__send_key,
        .command = pure_assert_scope_as_core_eval_scope__command,
        .call_action_prop = pure_assert_scope_as_core_eval_scope__call_action_prop,
        .refuse = pure_assert_scope_as_core_eval_scope__refuse,
        .siblings = pure_assert_scope_as_core_eval_scope__siblings,
        .reads = pure_assert_scope_as_core_eval_scope__reads,
    };
}

// vnext.rs:29-35
struct pure_assert_scope pure_assert_scope_new(const struct plan *plan) {
    return (struct pure_assert_scope){.plan = plan};
}

// vnext.rs:39-51
bool pure_assert_scope_slot(struct pure_assert_scope *self, uint32_t slot, size_t pc, struct plan_value *out,
                            struct trap *error) {
    if (slot >= self->plan->slots.count)
        return pure_assert_scope_malformed(pc, error);
    const struct slots_row *row = &self->plan->slots.at[slot];
    struct slice name = plan_str(self->plan, row->name);
    if (self->delay_depth.some || !(slice_is(name, "#locale") || slice_is(name, "#format")))
        return pure_assert_scope_malformed(pc, error);
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code(self->plan, row->init), &steps, &lower_error))
        return pure_assert_scope_malformed(pc, error);
    struct pure_assert_scope inner = pure_assert_scope_new(self->plan);
    struct core_eval_scope scope = pure_assert_scope_as_core_eval_scope(&inner);
    return core_eval_run(steps, self->plan, &scope, out, error);
}

// vnext.rs:53-77
bool pure_assert_scope_derive(struct pure_assert_scope *self, uint32_t index, size_t pc,
                              struct plan_value *out, struct trap *error) {
    const struct plan_value *cached = u32_plan_value_map_get(self->derive_cache, index);
    if (cached) {
        *out = plan_value_clone(cached);
        return true;
    }
    if (index >= self->plan->derives.count)
        return pure_assert_scope_malformed(pc, error);
    const struct derives_row *row = &self->plan->derives.at[index];
    if (!self->delay_depth.some && !slice_starts(plan_str(self->plan, row->name), TEXT("@data_")))
        return pure_assert_scope_malformed(pc, error);
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code(self->plan, row->body), &steps, &lower_error))
        return pure_assert_scope_malformed(pc, error);
    struct core_eval_scope scope = pure_assert_scope_as_core_eval_scope(self);
    struct plan_value val = {};
    if (!self->delay_depth.some) {
        if (!core_eval_run(steps, self->plan, &scope, &val, error))
            return false;
    } else if (self->delay_depth.value == 64) {
        *error = (struct trap){TRAP_CALL_DEPTH, .call_depth = {.pc = pc}};
        return false;
    } else {
        size_t depth = self->delay_depth.value;
        self->delay_depth = (struct size_option){true, depth + 1};
        bool ran = core_eval_run_at_depth(steps, self->plan, &scope, depth + 1, &val, error);
        self->delay_depth = (struct size_option){true, depth};
        if (!ran)
            return false;
    }
    u32_plan_value_map_put(&self->derive_cache, index, plan_value_clone(&val));
    *out = val;
    return true;
}

// vnext.rs:79-81
struct core_eval_step_list_option pure_assert_scope_executable(const struct pure_assert_scope *self,
                                                               uint32_t _id) {
    (void)self;
    (void)_id;
    return (struct core_eval_step_list_option){};
}

// vnext.rs:83-85
struct u16_option pure_assert_scope_cut(const struct pure_assert_scope *self, struct u32_option _region) {
    (void)self;
    (void)_region;
    return (struct u16_option){};
}

// vnext.rs:90-106
bool vnext_check_delays(const struct plan *plan, struct task_list tasks, struct lower_error_list *error) {
    struct pure_assert_scope scope = pure_assert_scope_new(plan);
    scope.delay_depth = (struct size_option){true, 0};
    uint32_t count = plan->timer_delays.count < tasks.count ? plan->timer_delays.count : tasks.count;
    for (uint32_t i = 0; i < count; i++) {
        struct core_eval_step_list steps = {};
        struct slice lower_error = {};
        if (!steps_lower(plan_code(plan, plan->timer_delays.at[i].delay), &steps, &lower_error))
            continue;
        struct core_eval_scope core = pure_assert_scope_as_core_eval_scope(&scope);
        struct plan_value value = {};
        struct trap failure = {};
        if (!core_eval_run(steps, plan, &core, &value, &failure) || value.kind != PLAN_VALUE_NUMBER)
            continue;
        uint32_t interval = 0;
        if (!timers_timer_interval(&tasks.at[i], value.number, &interval, error))
            return false;
    }
    return true;
}

// vnext.rs:109-128
struct slice vnext_format_value(const struct plan_value *value) {
    struct builder b = {};
    vnext_put_value(&b, value);
    return built(&b);
}

static void vnext_put_value(struct builder *b, const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        js_push_js(value->number, b);
        return;
    case PLAN_VALUE_BOOL:
        put(b, value->bool_ ? TEXT("true") : TEXT("false"));
        return;
    case PLAN_VALUE_STR:
        put_text_debug(b, value->str);
        return;
    case PLAN_VALUE_UNIT:
        put(b, TEXT("()"));
        return;
    case PLAN_VALUE_OPTION:
        if (!value->option) {
            put(b, TEXT("none"));
            return;
        }
        put(b, TEXT("some("));
        vnext_put_value(b, value->option);
        put_byte(b, ')');
        return;
    case PLAN_VALUE_LIST:
        put_byte(b, '[');
        for (uint32_t i = 0; i < value->list.count; i++) {
            if (i)
                put(b, TEXT(", "));
            vnext_put_value(b, &value->list.at[i]);
        }
        put_byte(b, ']');
        return;
    case PLAN_VALUE_RECORD:
        put_byte(b, '{');
        for (uint32_t i = 0; i < value->record.count; i++) {
            if (i)
                put(b, TEXT(", "));
            vnext_put_value(b, &value->record.at[i]);
        }
        put_byte(b, '}');
        return;
    }
}

// vnext.rs:130-154
static bool vnext_eval_code(const struct plan *plan, struct plan_code code, struct syntax_span span,
                            struct plan_value *out, struct compile_error *error) {
    struct core_eval_step_list steps = {};
    struct slice decode_error = {};
    if (!steps_lower(plan_code(plan, code), &steps, &decode_error)) {
        *error = vnext_assert_err(
            TEXT("assert-eval"), format("failed to decode compile-time assertion bytecode: {}", decode_error),
            span);
        return false;
    }
    struct pure_assert_scope scope = pure_assert_scope_new(plan);
    struct core_eval_scope core = pure_assert_scope_as_core_eval_scope(&scope);
    struct trap failure = {};
    if (core_eval_run(steps, plan, &core, out, &failure))
        return true;
    struct slice id = TEXT("assert-eval");
    switch (failure.kind) {
    case TRAP_ITERATION_LIMIT:
    case TRAP_CALL_LIMIT:
    case TRAP_CALL_DEPTH:
    case TRAP_VALUE_TOO_LARGE:
    case TRAP_VALUE_TOO_DEEP:
        id = TEXT("assert-budget");
        break;
    default:
        break;
    }
    struct builder debug = {};
    trap_debug(&debug, &failure);
    *error = vnext_assert_err(
        id, format("compile-time assertion trapped during evaluation: {}", built(&debug)), span);
    return false;
}

// vnext.rs:156-165
struct compile_error vnext_assert_err(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("assert"), .id = id, .message = message, .span = span};
}

// vnext.rs:170-244
bool vnext_eval_asserts(const struct types_checked *checked, struct compile_error_list *error) {
    struct plan_assert_item_list_pair_option compiled = {};
    struct lower_error_list lower_errors = {};
    if (!asserts_compile_assert_plan(checked, &compiled, &lower_errors)) {
        struct compile_error_list errors = {};
        EACH (e, lower_errors)
            PUSH(&errors, compile_error_from_lower_error(*e));
        *error = errors;
        return false;
    }
    if (!compiled.some)
        return true;
    const struct plan *plan = &compiled.value.first;

    struct compile_error_list errors = {};
    EACH (item, compiled.value.second) {
        struct plan_value lhs = {};
        struct compile_error failure = {};
        if (!vnext_eval_code(plan, item->lhs, item->span, &lhs, &failure)) {
            PUSH(&errors, failure);
            continue;
        }
        if (item->rhs.some) {
            struct plan_value rhs = {};
            if (!vnext_eval_code(plan, item->rhs.value, item->span, &rhs, &failure)) {
                PUSH(&errors, failure);
                continue;
            }
            struct bool_option same = core_eval_equal(&lhs, &rhs);
            if (same.some && same.value)
                continue;
            if (same.some) {
                bool both_nan = lhs.kind == PLAN_VALUE_NUMBER && rhs.kind == PLAN_VALUE_NUMBER
                                && isnan(lhs.number) && isnan(rhs.number);
                struct slice note = both_nan ? TEXT("; note: under IEEE-754, NaN === NaN is always false; "
                                                    "use `assert (x) != (x)` to "
                                                    "check for NaN")
                                             : TEXT("");
                PUSH(&errors,
                     vnext_assert_err(TEXT("assert-failed"),
                                      format("compile-time assertion failed: expected `{}`, got `{}`{}",
                                             vnext_format_value(&rhs), vnext_format_value(&lhs), note),
                                      item->span));
            } else {
                PUSH(&errors, vnext_assert_err(
                                  TEXT("assert-failed"),
                                  format("compile-time assertion failed: incomparable values `{}` and `{}`",
                                         vnext_format_value(&lhs), vnext_format_value(&rhs)),
                                  item->span));
            }
        } else if (!(lhs.kind == PLAN_VALUE_BOOL && lhs.bool_)) {
            PUSH(&errors,
                 vnext_assert_err(TEXT("assert-failed"),
                                  format("compile-time assertion evaluated to `{}` (expected `true`)",
                                         vnext_format_value(&lhs)),
                                  item->span));
        }
    }
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}
