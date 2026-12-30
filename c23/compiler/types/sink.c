// contract/types/src/sink.rs
#include "types.h"

// sink.rs:26-33
struct type_error type_error_new(struct slice id, struct slice message, struct syntax_span span) {
    return (struct type_error){.id = id, .message = message, .span = span, .dependent = false};
}

// sink.rs:35-38
struct type_error type_error_dependent_if(struct type_error self, bool dependent) {
    self.dependent = dependent;
    return self;
}

// sink.rs:47-53
bool sink_err(struct slice id, struct slice message, struct syntax_span span, struct type_error *error) {
    *error = type_error_new(id, message, span);
    return false;
}

// sink.rs:55-62
bool sink_err_for_type(const struct types_ty *ty, struct slice id, struct slice message,
                       struct syntax_span span, struct type_error *error) {
    return sink_err_dependent(ty->kind == TYPES_TY_UNKNOWN, id, message, span, error);
}

// sink.rs:64-71
bool sink_err_dependent(bool dependent, struct slice id, struct slice message, struct syntax_span span,
                        struct type_error *error) {
    *error = type_error_dependent_if(type_error_new(id, message, span), dependent);
    return false;
}

// The id a refusal is compared by: the use checks' refusal of a missing prop or an unknown component
// repeats expansion's at the same use.
static struct slice sink_same_id(struct slice id) {
    if (slice_is(id, "type-missing-prop"))
        return TEXT("syntax-missing-prop");
    if (slice_is(id, "type-unknown-component"))
        return TEXT("syntax-unknown-component");
    return id;
}

// sink.rs:83-103
void sink_sink_push(struct sink_sink *self, struct type_error e) {
    bool is_hole = slice_is(e.id, "type-hole");
    if (!is_hole && self->errors.count && e.dependent)
        return;
    EACH (x, self->errors)
        if (slice_equal(sink_same_id(x->id), sink_same_id(e.id)) && syntax_span_equal(x->span, e.span))
            return;
    PUSH(&self->errors, e);
}

// sink.rs:106-111
struct types_ty sink_sink_keep(struct sink_sink *self, struct types_ty_type_error_result result) {
    if (result.ok)
        return result.value;
    sink_sink_push(self, result.error);
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// sink.rs:113-117
void sink_sink_keep_unit(struct sink_sink *self, struct unit_type_error_result result) {
    if (!result.ok)
        sink_sink_push(self, result.error);
}
