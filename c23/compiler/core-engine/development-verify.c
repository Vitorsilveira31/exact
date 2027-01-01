// engine/core-engine/src/development/mod.rs failure_read and pending_more
#include "development-verify.h"
#include "../core-plan/state/failure-read.h"
#include "../core-plan/core-plan.h"

bool core_engine_core_engine_pending_more(struct core_engine_core_engine *self, struct slice name) {
    if (!self->session.some)
        return false;
    return state_session_pending_more(&self->session.value, name);
}

bool core_engine_core_engine_failure_read(struct core_engine_core_engine *self,
                                          const struct u32_list *visible,
                                          struct u32_option resource, struct u32_option mutation,
                                          bool *out, struct slice *error) {
    *out = false;
    if (!self->session.some || !visible || !visible->count)
        return true;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id *slots = allocate(visible->count * sizeof *slots);
    uint32_t count = 0;
    EACH (node, *visible) {
        struct slot_id_option resolved =
            node_numbers_resolve(&self->view.numbers, &reader, *node);
        if (resolved.some)
            slots[count++] = resolved.value;
    }
    struct size_option r = {resource.some, resource.value};
    struct size_option m = {mutation.some, mutation.value};
    return state_session_failure_read_target(session, slots, count, r, m, out, error);
}
