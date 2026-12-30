// contract/cli/src/assert_scenarios.rs
#include "driver.h"

static const struct slice ASSERT_SCENARIOS_NAV_VERBS_1[] = {
    TEXT("go"),   TEXT("back"), TEXT("select"), TEXT("replace"),
    TEXT("push"), TEXT("pop"),  TEXT("reset"),  TEXT("open"),
};
const struct slice_list ASSERT_SCENARIOS_NAV_VERBS = {(void *)ASSERT_SCENARIOS_NAV_VERBS_1, 8, 0};

static bool pure_scenario_recompute_derives(struct pure_scenario *self, struct slice *error);

// assert_scenarios.rs:51-56
// The Scope methods `slot`, `derive`, `executable`, `param` and `store` are in assert-scenarios-4.c.

// assert_scenarios.rs:58-64
// The Scope methods `slot`, `derive`, `executable`, `param` and `store` are in assert-scenarios-4.c.

// assert_scenarios.rs:66-68
// The Scope methods `slot`, `derive`, `executable`, `param` and `store` are in assert-scenarios-4.c.

// assert_scenarios.rs:70-72
struct u16_option pure_scope_cut(const struct pure_scope *self, struct u32_option region) {
    (void)self;
    if (region.some)
        return (struct u16_option){};
    return (struct u16_option){true, 0};
}

// assert_scenarios.rs:74-79
// The Scope methods `slot`, `derive`, `executable`, `param` and `store` are in assert-scenarios-4.c.

// assert_scenarios.rs:81-94
// The Scope methods `slot`, `derive`, `executable`, `param` and `store` are in assert-scenarios-4.c.

// The trap of a read that the pure scenario does not take.
static bool pure_scope_malformed(size_t pc, struct trap *error) {
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool pure_scope_bad_scope(uint16_t depth, size_t pc, struct trap *error) {
    *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
    return false;
}

// The methods that `PureScope` implements, as the `exact_core_eval` scope calls them.
static bool pure_scope_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out,
                                                struct trap *error) {
    return pure_scope_slot(self, slot, pc, out, error);
}

static bool pure_scope_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc,
                                                  struct plan_value *out, struct trap *error) {
    return pure_scope_derive(self, index, pc, out, error);
}

static struct core_eval_step_list_option pure_scope_as_core_eval_scope__executable(void *self, uint32_t id) {
    return pure_scope_executable(self, id);
}

static struct u16_option pure_scope_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return pure_scope_cut(self, region);
}

static bool pure_scope_as_core_eval_scope__param(void *self, uint16_t index, size_t pc,
                                                 struct plan_value *out, struct trap *error) {
    return pure_scope_param(self, index, pc, out, error);
}

static bool pure_scope_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value value,
                                                 size_t pc, struct trap *error) {
    return pure_scope_store(self, slot, value, pc, error);
}

// The methods that `PureScope` keeps from the `Scope` trait.
static bool pure_scope_as_core_eval_scope__component_prop(
    [[maybe_unused]] void *self, [[maybe_unused]] const struct plan *plan, [[maybe_unused]] uint32_t derive,
    [[maybe_unused]] size_t pc, [[maybe_unused]] size_t depth, struct plan_value_option *out,
    [[maybe_unused]] struct trap *error) {
    *out = (struct plan_value_option){};
    return true;
}

static bool pure_scope_as_core_eval_scope__indexes_derives([[maybe_unused]] void *self) {
    return false;
}

static struct core_route_routes *pure_scope_as_core_eval_scope__routes([[maybe_unused]] void *self) {
    return nullptr;
}

static void pure_scope_as_core_eval_scope__note_route_reset([[maybe_unused]] void *self) {}

static struct f64_option pure_scope_as_core_eval_scope__clock([[maybe_unused]] void *self) {
    return (struct f64_option){};
}

static bool pure_scope_as_core_eval_scope__geometry([[maybe_unused]] void *self,
                                                    [[maybe_unused]] enum stdlib op,
                                                    [[maybe_unused]] struct plan_value_list args, size_t pc,
                                                    [[maybe_unused]] struct plan_value *out,
                                                    struct trap *error) {
    *error = (struct trap){TRAP_MISSING_CAPABILITY,
                           .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool pure_scope_as_core_eval_scope__enter_visit([[maybe_unused]] void *self,
                                                       [[maybe_unused]] const struct plan_value *entry,
                                                       [[maybe_unused]] bool *out, struct trap *error) {
    return pure_scope_malformed(0, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option
pure_scope_as_core_eval_scope__slot_changes([[maybe_unused]] void *self) {
    return (struct bindings_source_plan_value_list_size_plan_value_map_pair_option){};
}

static bool pure_scope_as_core_eval_scope__resource([[maybe_unused]] void *self,
                                                    [[maybe_unused]] uint32_t index,
                                                    [[maybe_unused]] enum resource_part part, size_t pc,
                                                    [[maybe_unused]] struct plan_value *out,
                                                    struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static struct shareable *pure_scope_as_core_eval_scope__shareable([[maybe_unused]] void *self) {
    return nullptr;
}

static struct cache_shared *pure_scope_as_core_eval_scope__values([[maybe_unused]] void *self,
                                                                  [[maybe_unused]] struct u32_option region) {
    return nullptr;
}

static bool pure_scope_as_core_eval_scope__index([[maybe_unused]] void *self, uint16_t depth, size_t pc,
                                                 [[maybe_unused]] struct plan_value *out,
                                                 struct trap *error) {
    return pure_scope_bad_scope(depth, pc, error);
}

static bool pure_scope_as_core_eval_scope__bound([[maybe_unused]] void *self, uint16_t depth, size_t pc,
                                                 [[maybe_unused]] struct plan_value *out,
                                                 struct trap *error) {
    return pure_scope_bad_scope(depth, pc, error);
}

static bool pure_scope_as_core_eval_scope__item([[maybe_unused]] void *self, uint16_t depth, size_t pc,
                                                [[maybe_unused]] struct plan_value *out, struct trap *error) {
    return pure_scope_bad_scope(depth, pc, error);
}

static bool pure_scope_as_core_eval_scope__demand([[maybe_unused]] void *self,
                                                  [[maybe_unused]] size_t resource,
                                                  [[maybe_unused]] enum demand demand, size_t pc,
                                                  struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__mutation([[maybe_unused]] void *self,
                                                    [[maybe_unused]] size_t index,
                                                    [[maybe_unused]] bool failed, size_t pc,
                                                    [[maybe_unused]] struct plan_value *out,
                                                    struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__resource_failure([[maybe_unused]] void *self,
                                                            [[maybe_unused]] size_t index, size_t pc,
                                                            [[maybe_unused]] struct plan_value *out,
                                                            struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__mutation_failure([[maybe_unused]] void *self,
                                                            [[maybe_unused]] size_t index, size_t pc,
                                                            [[maybe_unused]] struct plan_value *out,
                                                            struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__send([[maybe_unused]] void *self, [[maybe_unused]] size_t index,
                                                [[maybe_unused]] struct str_id source,
                                                [[maybe_unused]] struct plan_value_list args, size_t pc,
                                                struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__send_key([[maybe_unused]] void *self,
                                                    [[maybe_unused]] struct plan_value key, size_t pc,
                                                    struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__command([[maybe_unused]] void *self,
                                                   [[maybe_unused]] struct str_id name,
                                                   [[maybe_unused]] struct plan_value_list args, size_t pc,
                                                   struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static bool pure_scope_as_core_eval_scope__call_action_prop([[maybe_unused]] void *self,
                                                            [[maybe_unused]] uint32_t prop,
                                                            [[maybe_unused]] struct plan_value_list args,
                                                            size_t pc, struct trap *error) {
    return pure_scope_malformed(pc, error);
}

static void pure_scope_as_core_eval_scope__refuse([[maybe_unused]] void *self,
                                                  [[maybe_unused]] struct slice intent,
                                                  [[maybe_unused]] struct slice message) {}

static struct siblings_plan_value_mut_size_set_mut_pair_option pure_scope_as_core_eval_scope__siblings(
    [[maybe_unused]] void *self) {
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *pure_scope_as_core_eval_scope__reads([[maybe_unused]] void *self) {
    return nullptr;
}

// The `Scope` of a `PureScope` (assert_scenarios.rs:51-94), as the evaluator takes it.
static struct core_eval_scope pure_scope_as_core_eval_scope(struct pure_scope *self) {
    return (struct core_eval_scope){
        .self = self,
        .component_prop = pure_scope_as_core_eval_scope__component_prop,
        .indexes_derives = pure_scope_as_core_eval_scope__indexes_derives,
        .routes = pure_scope_as_core_eval_scope__routes,
        .note_route_reset = pure_scope_as_core_eval_scope__note_route_reset,
        .clock = pure_scope_as_core_eval_scope__clock,
        .geometry = pure_scope_as_core_eval_scope__geometry,
        .enter_visit = pure_scope_as_core_eval_scope__enter_visit,
        .slot = pure_scope_as_core_eval_scope__slot,
        .slot_changes = pure_scope_as_core_eval_scope__slot_changes,
        .derive = pure_scope_as_core_eval_scope__derive,
        .resource = pure_scope_as_core_eval_scope__resource,
        .executable = pure_scope_as_core_eval_scope__executable,
        .shareable = pure_scope_as_core_eval_scope__shareable,
        .values = pure_scope_as_core_eval_scope__values,
        .cut = pure_scope_as_core_eval_scope__cut,
        .param = pure_scope_as_core_eval_scope__param,
        .index = pure_scope_as_core_eval_scope__index,
        .bound = pure_scope_as_core_eval_scope__bound,
        .item = pure_scope_as_core_eval_scope__item,
        .store = pure_scope_as_core_eval_scope__store,
        .demand = pure_scope_as_core_eval_scope__demand,
        .mutation = pure_scope_as_core_eval_scope__mutation,
        .resource_failure = pure_scope_as_core_eval_scope__resource_failure,
        .mutation_failure = pure_scope_as_core_eval_scope__mutation_failure,
        .send = pure_scope_as_core_eval_scope__send,
        .send_key = pure_scope_as_core_eval_scope__send_key,
        .command = pure_scope_as_core_eval_scope__command,
        .call_action_prop = pure_scope_as_core_eval_scope__call_action_prop,
        .refuse = pure_scope_as_core_eval_scope__refuse,
        .siblings = pure_scope_as_core_eval_scope__siblings,
        .reads = pure_scope_as_core_eval_scope__reads,
    };
}

// The text of a trap, as `{t:?}` gives it.
static struct slice pure_scenario_trap_text(const struct trap *trap) {
    struct builder b = {};
    trap_debug(&b, trap);
    return built(&b);
}

// Whether a slot is one of the locale slots of the plan (`[plan.locale, plan.format]`).
static bool pure_scenario_is_locale_slot(const struct plan *plan, uint32_t slot) {
    return (plan->locale.some && plan->locale.value == slot)
           || (plan->format.some && plan->format.value == slot);
}

// assert_scenarios.rs:98-147
bool pure_scenario_boot(struct plan plan, struct pure_scenario *out, struct slice *error) {
    struct core_eval_step_list_option_list derives = {};
    EACH (d, plan.derives) {
        struct core_eval_step_list steps = {};
        struct slice lower_error = {};
        if (steps_lower(plan_code(&plan, d->body), &steps, &lower_error))
            PUSH(&derives, ((struct core_eval_step_list_option){true, steps}));
        else
            PUSH(&derives, (struct core_eval_step_list_option){});
    }
    struct plan_value_list slots = {};
    for (uint32_t i = 0; i < plan.slots.count; i++)
        PUSH(&slots, ((struct plan_value){.kind = PLAN_VALUE_UNIT}));
    struct plan_value_option_list cached_derives = {};
    for (uint32_t i = 0; i < plan.derives.count; i++)
        PUSH(&cached_derives, (struct plan_value_option){});
    // An initializer can read a locale slot that lowering allocated after it.
    const struct u32_option locale_slots[] = {plan.locale, plan.format};
    const struct locales_row *base = FIRST(plan.locales);
    if (base) {
        for (size_t k = 0; k < 2; k++) {
            if (locale_slots[k].some)
                slots.at[locale_slots[k].value] = plan_value_str(plan_str(&plan, base->name));
        }
    }
    for (uint32_t i = 0; i < plan.slots.count; i++) {
        const struct slots_row *slot = &plan.slots.at[i];
        // A state of a region or a shared body starts when that is mounted, which a scenario does not do.
        if (slot->init.len == 0 || slot->owner.some || pure_scenario_is_locale_slot(&plan, i))
            continue;
        struct core_eval_step_list steps = {};
        struct slice lower_error = {};
        if (!steps_lower(plan_code(&plan, slot->init), &steps, &lower_error)) {
            *error = lower_error;
            return false;
        }
        struct pure_scope scope = {
            .read_slots = slots,
            .derives = derives,
            .cached_derives = &cached_derives,
        };
        struct core_eval_scope core = pure_scope_as_core_eval_scope(&scope);
        struct plan_value val = {};
        struct trap trap = {};
        if (!core_eval_run(steps, &plan, &core, &val, &trap)) {
            *error = pure_scenario_trap_text(&trap);
            return false;
        }
        if (!plan_value_conforms(&val, &plan, slot->ty)) {
            *error = format("slot `{}` initial value does not conform to its declared type",
                            plan_str(&plan, slot->name));
            return false;
        }
        slots.at[i] = val;
    }
    *out = (struct pure_scenario){
        .plan = plan,
        .slots = slots,
        .derives = derives,
        .cached_derives = cached_derives,
    };
    return pure_scenario_recompute_derives(out, error);
}

// assert_scenarios.rs:149-177
static bool pure_scenario_recompute_derives(struct pure_scenario *self, struct slice *error) {
    for (uint32_t k = 0; k < self->cached_derives.count; k++)
        self->cached_derives.at[k] = (struct plan_value_option){};
    for (uint32_t i = 0; i < self->plan.derives.count; i++) {
        const struct derives_row *d = &self->plan.derives.at[i];
        if (d->owner.some || !self->derives.at[i].some)
            continue;
        // Rc::clone of the steps: the copy shares their memory.
        struct core_eval_step_list steps = self->derives.at[i].value;
        mark_shared(steps.at);
        struct pure_scope scope = {
            .read_slots = self->slots,
            .derives = self->derives,
            .cached_derives = &self->cached_derives,
        };
        struct core_eval_scope core = pure_scope_as_core_eval_scope(&scope);
        struct plan_value val = {};
        struct trap trap = {};
        if (!core_eval_run(steps, &self->plan, &core, &val, &trap)) {
            *error = pure_scenario_trap_text(&trap);
            return false;
        }
        if (!plan_value_conforms(&val, &self->plan, d->ty)) {
            *error = format("derive `{}` value does not conform to its declared type",
                            plan_str(&self->plan, d->name));
            return false;
        }
        self->cached_derives.at[i] = (struct plan_value_option){true, val};
    }
    return true;
}

// assert_scenarios.rs:179-186
const struct plan_value *pure_scenario_slot(const struct pure_scenario *self, struct slice name) {
    for (uint32_t i = 0; i < self->plan.slots.count; i++) {
        const struct slots_row *slot = &self->plan.slots.at[i];
        if (!slot->owner.some && slice_equal(plan_str(&self->plan, slot->name), name))
            return i < self->slots.count ? &self->slots.at[i] : nullptr;
    }
    return nullptr;
}

// assert_scenarios.rs:188-195
const struct plan_value *pure_scenario_derive(const struct pure_scenario *self, struct slice name) {
    for (uint32_t i = 0; i < self->plan.derives.count; i++) {
        const struct derives_row *derive = &self->plan.derives.at[i];
        if (!derive->owner.some && slice_equal(plan_str(&self->plan, derive->name), name)) {
            if (i < self->cached_derives.count && self->cached_derives.at[i].some)
                return &self->cached_derives.at[i].value;
            return nullptr;
        }
    }
    return nullptr;
}

// assert_scenarios.rs:197-260
bool pure_scenario_act(struct pure_scenario *self, struct slice name, struct plan_value_list params,
                       struct slice *error) {
    const struct actions_row *action = nullptr;
    for (uint32_t i = 0; i < self->plan.actions.count && !action; i++) {
        if (slice_equal(plan_str(&self->plan, self->plan.actions.at[i].name), name))
            action = &self->plan.actions.at[i];
    }
    if (!action) {
        *error = format("unknown action `{}`", name);
        return false;
    }
    size_t expected = action->params.len;
    if (params.count != expected) {
        *error = format("action `{}` expects {} arguments, got {}", name, expected, params.count);
        return false;
    }
    for (uint32_t k = 0; k < action->params.len; k++) {
        const struct params_row *p = plan_param(&self->plan, action->params.start + k);
        if (!plan_value_conforms(&params.at[k], &self->plan, p->ty)) {
            *error = format("argument to action `{}` does not conform to its declared type", name);
            return false;
        }
    }
    struct u32_list allowed_writes = {};
    for (uint32_t k = 0; k < action->writes.len; k++)
        PUSH(&allowed_writes, plan_write(&self->plan, action->writes.start + k)->slot);
    struct core_eval_step_list steps = {};
    struct slice lower_error = {};
    if (!steps_lower(plan_code(&self->plan, action->body), &steps, &lower_error)) {
        *error = lower_error;
        return false;
    }
    struct plan_value_list saved = plan_value_list_clone(self->slots);
    struct plan_value_list next_slots = plan_value_list_clone(self->slots);
    struct pure_scope scope = {
        .read_slots = self->slots,
        .write_slots = &next_slots,
        .derives = self->derives,
        .cached_derives = &self->cached_derives,
        .params = params,
        .allowed_writes = {true, allowed_writes},
    };
    struct core_eval_scope core = pure_scope_as_core_eval_scope(&scope);
    struct plan_value out = {};
    struct trap trap = {};
    if (!core_eval_run(steps, &self->plan, &core, &out, &trap)) {
        self->slots = saved;
        *error = pure_scenario_trap_text(&trap);
        return false;
    }
    EACH (sid, allowed_writes) {
        const struct slots_row *slot = &self->plan.slots.at[*sid];
        if (!plan_value_conforms(&next_slots.at[*sid], &self->plan, slot->ty)) {
            self->slots = saved;
            *error = format("slot `{}` write does not conform to its declared type",
                            plan_str(&self->plan, slot->name));
            return false;
        }
    }
    self->slots = next_slots;
    struct slice derive_error = {};
    if (!pure_scenario_recompute_derives(self, &derive_error)) {
        self->slots = saved;
        struct slice ignored = {};
        pure_scenario_recompute_derives(self, &ignored);
        *error = derive_error;
        return false;
    }
    return true;
}

// assert_scenarios.rs:265-281
bool assert_scenarios_eval_scenarios(const struct types_checked *checked, struct compile_error_list *error) {
    struct assert_scenario_decl_list scenarios = ast_file_assert_scenarios(checked->file);
    if (!scenarios.count)
        return true;
    struct compile_error_list errors = {};
    EACH (sc, scenarios) {
        struct compile_error e;
        if (!assert_scenarios_eval_one(checked, sc, &e))
            PUSH(&errors, e);
    }
    if (!errors.count)
        return true;
    *error = errors;
    return false;
}
