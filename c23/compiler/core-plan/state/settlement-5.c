// engine/core-plan/src/state/settlement.rs
#include "../core-plan.h"

// settlement.rs:70-114
// The scope is `Image<'_, DATA>`, whose SELECT is the default 0 in every call, so the body selects with 0
// (the native body uses UINT32_MAX, which admits component action calls that the Rust refuses).
bool state_state_eval_binding_false(struct state_state *self, const struct plan *plan, size_t index,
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
                    TRY(image_derive(0, scope, id, 0, &value, error));
                    *out = (struct plan_value_size_pair){value, 5};
                    return true;
                }
                if (op == OPCODE_LOAD_SLOT && id < plan->slots.count) {
                    struct plan_value value = {};
                    TRY(image_slot(0, scope, id, 0, &value, error));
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
    struct core_eval_scope as_scope = image_as_core_eval_scope(0, scope);
    bool ran = standard ? core_eval_scratch_run(scratch, steps, plan, &as_scope, &value, error)
                        : self->run(steps, plan, &as_scope, &value, error);
    TRY(ran);
    struct core_eval_step *last = LAST(steps);
    *out = (struct plan_value_size_pair){value, last ? last->pc : 0};
    return true;
}
