// engine/core-eval/src/keys.rs
#include "core-eval.h"

// keys.rs:6-15
bool keys_key(struct core_eval_frame *f, const struct core_eval_step *s, struct size_plan_value_pair *out,
              struct trap *error) {
    uint32_t index;
    if (!core_eval_frame_index(f, s, f->plan->mutations.count, &index, error))
        return false;
    struct plan_value key;
    if (!core_eval_frame_pop(f, s->pc, &key, error))
        return false;
    struct u32_option ty = plan_send_key_type(f->plan, index);
    if (ty.some && plan_value_conforms(&key, f->plan, ty.value)) {
        *out = (struct size_plan_value_pair){index, key};
        return true;
    }
    *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
    return false;
}

// keys.rs:17-20
bool keys_send_key(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct size_plan_value_pair key;
    if (!keys_key(f, s, &key, error))
        return false;
    return f->scope->send_key(f->scope->self, key.second, s->pc, error);
}

// keys.rs:23-29
bool keys_pending_key(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct size_plan_value_pair key;
    if (!keys_key(f, s, &key, error))
        return false;
    struct plan_value held;
    if (!f->scope->mutation(f->scope->self, key.first, false, s->pc, &held, error))
        return false;
    bool pending = false;
    if (held.kind == PLAN_VALUE_LIST) {
        EACH (item, held.list) {
            if (plan_value_equal(item, &key.second)) {
                pending = true;
                break;
            }
        }
    }
    PUSH(&f->stack, ((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = pending}));
    return true;
}
