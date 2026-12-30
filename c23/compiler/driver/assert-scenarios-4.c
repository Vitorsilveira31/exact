// contract/cli/src/assert_scenarios.rs
#include "driver.h"

// assert_scenarios.rs:51-56
bool pure_scope_slot(struct pure_scope *self, uint32_t slot, size_t pc, struct plan_value *out,
                     struct trap *error) {
    if (slot >= self->read_slots.count) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    *out = plan_value_clone(&self->read_slots.at[slot]);
    return true;
}

// assert_scenarios.rs:58-64
bool pure_scope_derive(struct pure_scope *self, uint32_t index, size_t pc, struct plan_value *out,
                       struct trap *error) {
    if (index < self->cached_derives->count && self->cached_derives->at[index].some) {
        *out = plan_value_clone(&self->cached_derives->at[index].value);
        return true;
    }
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

// assert_scenarios.rs:66-68
struct core_eval_step_list_option pure_scope_executable(const struct pure_scope *self, uint32_t id) {
    if (id < self->derives.count) {
        // Rc::clone of the steps: the copy shares their memory.
        if (self->derives.at[id].some)
            mark_shared(self->derives.at[id].value.at);
        return self->derives.at[id];
    }
    return (struct core_eval_step_list_option){};
}

// assert_scenarios.rs:74-79
bool pure_scope_param(const struct pure_scope *self, uint16_t index, size_t pc, struct plan_value *out,
                      struct trap *error) {
    if (index >= self->params.count) {
        *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
        return false;
    }
    *out = plan_value_clone(&self->params.at[index]);
    return true;
}

// assert_scenarios.rs:81-94
bool pure_scope_store(struct pure_scope *self, uint32_t slot, struct plan_value val, size_t pc,
                      struct trap *error) {
    if (self->allowed_writes.some) {
        bool allowed = false;
        EACH (x, self->allowed_writes.value)
            allowed |= *x == slot;
        if (!allowed) {
            *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
            return false;
        }
    }
    if (!self->write_slots || slot >= self->write_slots->count) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    self->write_slots->at[slot] = val;
    return true;
}
