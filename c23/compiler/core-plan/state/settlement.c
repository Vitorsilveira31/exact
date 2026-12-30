// engine/core-plan/src/state/settlement.rs
#include "../core-plan.h"

// The `writes` and `before_settlement` callbacks of a settlement, each usable once: a second call of
// either is a fault, as the Rust `Option::take` makes it.
typedef bool settlement_writes(void *context, const struct plan *, struct state_state *,
                               struct action_intents *out, struct action_fault_u32_event_error_trap *error);
typedef bool settlement_before(void *context, struct core_turn *, struct state_state *,
                               struct core_fault *error);

struct once_writes {
    settlement_writes *writes;
    void *context;
};

struct once_before {
    settlement_before *before;
    void *context;
};

static bool once_writes_call(void *context, const struct plan *plan, struct state_state *state,
                             struct action_intents *out, struct action_fault_u32_event_error_trap *error) {
    struct once_writes *once = context;
    if (!once->writes) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    settlement_writes *writes = once->writes;
    void *writes_context = once->context;
    once->writes = nullptr;
    return writes(writes_context, plan, state, out, error);
}

static bool once_before_call(void *context, struct core_turn *turn, struct state_state *state,
                             struct core_fault *error) {
    struct once_before *once = context;
    if (!once->before) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    settlement_before *before = once->before;
    void *before_context = once->context;
    once->before = nullptr;
    return before(before_context, turn, state, error);
}

#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
// One reply or clock sample can commit several actions before the two host drains.
// settlement.rs:8-23
void settlement_pair_modal_blurs(struct slice_plan_value_list_pair_list *commands) {
    const struct plan_value *modal = nullptr;
    EACH_BACK (command, *commands) {
        if (slice_is(command->first, "showModal")) {
            modal = FIRST(command->second);
        } else if (slice_in(command->first, "focus", "selectText", "setRangeText", "format")
                   && command->second.count) {
            modal = nullptr;
        } else if (slice_is(command->first, "blur") && !command->second.count) {
            const struct plan_value *target = modal;
            modal = nullptr;
            if (target) {
                command->first = BLUR_BEFORE_MODAL;
                PUSH(&command->second, plan_value_clone(target));
            }
        }
    }
}
#endif

// settlement.rs:26-53
bool style_target_publish(const struct style_target *self, const struct plan *plan, struct paint_rows *paint,
                          struct core_turn *turn, const struct plan_value *value, struct slice_list *journal,
                          struct u32_option *refused, struct core_fault *error) {
    if (!value) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    struct style_write write = {plan, paint, turn, self->first, self->second, journal, self->fourth};
    bool published = self->third->publish(self->third->self, value, write, error);
    struct unit_core_fault_result result = published ? (struct unit_core_fault_result){.ok = true}
                                                     : (struct unit_core_fault_result){.error = *error};
    if ((!published && error->kind == CORE_FAULT_MALFORMED_STYLE) || field_unreadable(self->second, result))
        *refused = (struct u32_option){true, self->fifth};
    return published;
}

// settlement.rs:57-60
bool mounted_region_reads_any(struct mounted_region *self, struct size_set changed) {
    if (self->rows.some && self->rows.value.first.fns->reads_any(self->rows.value.second, changed))
        return true;
    return mounted_region_has_sites(self)
           && siblings_subscriptions_plan_value_reads_any(&self->reads, changed);
}

// settlement.rs:64-66
// Whether the region renders through its root's sites, whose reads it holds: all of it, or the content
// around the lists it keeps.
bool mounted_region_has_sites(struct mounted_region *self) {
    return !self->rows.some || self->rows.value.first.fns->around;
}

// settlement.rs:70-114
bool state_state_eval_binding(struct state_state *self, const struct plan *plan, size_t index,
                              const struct destination *target, struct image *scope,
                              struct core_eval_scratch *scratch, struct plan_value_size_pair *out,
                              struct trap *error) {
    if (!self->run) {
        *error = (struct trap){.kind = TRAP_MALFORMED};
        return false;
    }
    bool standard = self->run == core_eval_run;
    struct core_eval_step_list steps = {};
    struct core_eval_step_list *patched = size_core_eval_step_list_map_get(self->patched_bodies, index);
    if (patched) {
        steps = core_eval_step_list_clone(*patched);
    } else {
        struct plan_code code = {};
        switch (target->kind) {
        case DESTINATION_DERIVE:
            code = plan_derive(plan, target->derive.third)->body;
            break;
        case DESTINATION_PROPERTY:
            code = plan_binding(plan, target->property.third).expr;
            break;
        case DESTINATION_STYLE:
            code = plan_binding(plan, target->style->fifth).expr;
            break;
        case DESTINATION_RESOURCE:
            *error = (struct trap){.kind = TRAP_MALFORMED};
            return false;
        }
        if (standard) {
            // A body that only loads a derive or a slot and returns it is read without running.
            struct u8_list bytes = plan_code_at(plan, code);
            if (bytes.count == 6 && bytes.at[5] == OPCODE_RETURN) {
                uint8_t op = bytes.at[0];
                uint32_t id = (uint32_t)bytes.at[1] | ((uint32_t)bytes.at[2] << 8)
                              | ((uint32_t)bytes.at[3] << 16) | ((uint32_t)bytes.at[4] << 24);
                if (op == OPCODE_LOAD_DERIVE && id < plan->derives.count && !plan_unsettled_body(plan, id)) {
                    struct plan_value value = {};
                    TRY(image_derive(UINT32_MAX, scope, id, 0, &value, error));
                    *out = (struct plan_value_size_pair){value, 5};
                    return true;
                }
                if (op == OPCODE_LOAD_SLOT && id < plan->slots.count) {
                    struct plan_value value = {};
                    TRY(image_slot(UINT32_MAX, scope, id, 0, &value, error));
                    *out = (struct plan_value_size_pair){value, 5};
                    return true;
                }
            }
        }
        struct slice ignored = {};
        if (!mounted_bodies_resolve(&self->bodies, plan, code, &steps, &ignored)) {
            *error = (struct trap){.kind = TRAP_MALFORMED};
            return false;
        }
    }
    struct plan_value value = {};
    struct core_eval_scope as_scope = image_as_core_eval_scope(UINT32_MAX, scope);
    bool ran = standard ? core_eval_scratch_run(scratch, steps, plan, &as_scope, &value, error)
                        : self->run(steps, plan, &as_scope, &value, error);
    TRY(ran);
    struct core_eval_step *last = LAST(steps);
    *out = (struct plan_value_size_pair){value, last ? last->pc : 0};
    return true;
}

// settlement.rs:117-138
bool settlement_check_derive(const struct plan *plan, uint32_t ty, uint32_t id, const struct plan_value *v,
                             size_t pc, struct action_fault_u32_event_error_trap *error) {
    if (plan_value_conforms(v, plan, ty))
        return true;
    if (plan_value_typed(v, plan, ty)) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE,
            .non_finite_derive = {.name = plan_str(plan, plan_derive(plan, id)->name)},
        };
        return false;
    }
    struct trap invalid = {.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {.pc = pc, .op = OPCODE_RETURN}};
    *error = (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
        .trap = trap_at(invalid, (struct read_site){.kind = READ_SITE_DERIVE, .derive = id}),
    };
    return false;
}

// settlement.rs:141-157
bool state_session_settle(struct state_session *self, const struct instances_context_plan_value *context,
                          bool (*writes)(void *context, const struct plan *, struct state_state *,
                                         struct action_intents *out,
                                         struct action_fault_u32_event_error_trap *error),
                          void *writes_context,
                          bool (*before_settlement)(void *context, struct core_turn *, struct state_state *,
                                                    struct core_fault *error),
                          void *before_settlement_context, struct u32_list *out,
                          struct action_fault_u32_event_error_trap *error) {
    struct size_plan_value_pair_list overlays = {};
    struct size_core_plan_data_sample_pair_list samples = {};
    return state_session_settle_with_reply(
        self, context, writes, writes_context, before_settlement, before_settlement_context,
        (struct core_data_capability_plan_value_core_data_failure_result_pair_option){}, false, overlays,
        &samples, out, error);
}

// settlement.rs:159-190
bool state_session_settle_with_reply(
    struct state_session *self, const struct instances_context_plan_value *context,
    bool (*writes)(void *context, const struct plan *, struct state_state *, struct action_intents *out,
                   struct action_fault_u32_event_error_trap *error),
    void *writes_context,
    bool (*before_settlement)(void *context, struct core_turn *, struct state_state *,
                              struct core_fault *error),
    void *before_settlement_context,
    struct core_data_capability_plan_value_core_data_failure_result_pair_option reply, bool landed,
    struct size_plan_value_pair_list overlays, struct size_core_plan_data_sample_pair_list *samples,
    struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    struct once_writes once_writes_ = {writes, writes_context};
    struct once_before once_before_ = {before_settlement, before_settlement_context};
#if !CORE_PLAN_APP_MODULES
    // Without app modules the Rust takes no samples, which is the same as an empty list.
    struct size_core_plan_data_sample_pair_list none = {};
    samples = &none;
#endif
    return state_session_settle_turn(self, context, once_writes_call, &once_writes_, once_before_call,
                                     &once_before_, reply, landed, overlays, samples, out, error);
}
