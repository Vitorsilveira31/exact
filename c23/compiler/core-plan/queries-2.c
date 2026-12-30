// engine/core-plan/src/queries.rs
#include "core-plan.h"

// queries.rs:40-48
bool queries_frame_command(struct slice name, size_t arity) {
    return (arity == 2 && slice_in(name, "navigate", "traverseHistory", "reload", "replyMessage"))
           || (arity == 1 && slice_is(name, "stopLoading"));
}

// queries.rs:52-57
bool queries_document_command(struct slice name, size_t arity) {
    return (arity == 3 && slice_is(name, "postMessage")) || (arity == 2 && slice_is(name, "reload"))
           || (arity == 1 && slice_is(name, "openFind"));
}

// queries.rs:202-204
bool queries_binds_dialog(const struct plan *plan) {
    EACH (h, plan->handlers)
        if (queries_closes_bound_dialog(plan, h))
            return true;
    return false;
}

// queries.rs:351-359
bool queries_shows_time(const struct plan *plan) {
    EACH (b, plan->bindings) {
        if (b->kind != BINDING_KIND_PROP)
            continue;
        struct generated_prop_id_option id = generated_prop_id_from_wire(b->id);
        if (id.some
            && (id.value == GENERATED_PROP_ID_DATETIME || id.value == GENERATED_PROP_ID_START
                || id.value == GENERATED_PROP_ID_END))
            return true;
    }
    return false;
}
