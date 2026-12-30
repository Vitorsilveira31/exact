// contract/lower/src/error.rs
#include "lower.h"

// error.rs:23-29
struct lower_error_list error_err_one(struct slice id, struct slice message, struct syntax_span span) {
    struct lower_error_list out = {};
    PUSH(&out, {id, message, span});
    return out;
}

// error.rs:31-41
bool error_err(struct slice id, struct slice message, struct syntax_span span, struct lower_error *error) {
    *error = (struct lower_error){id, message, span};
    return false;
}

// error.rs:51-61
bool error_operand(size_t n, struct syntax_span span, struct slice (*what)(void *context, uint64_t),
                   void *context, struct lower_error *error) {
    // Every operand checked here is a `u16`.
    if (n <= UINT16_MAX)
        return true;
    *error = (struct lower_error){OPERAND_LIMIT, what(context, UINT16_MAX), span};
    return false;
}

// error.rs:65-71
bool error_next_local(uint16_t *locals, struct syntax_span span, uint16_t *out, struct lower_error *error) {
    uint16_t at = *locals;
    if (at == UINT16_MAX)
        return error_err(
            OPERAND_LIMIT,
            format("this expression binds a local past the {} one action or view body holds at once: "
                   "move part of it into an action or a shared function",
                   (uint64_t)UINT16_MAX),
            span, error);
    *locals = at + 1;
    *out = at;
    return true;
}

// error.rs:75-77
struct lower_error_list error_merge_refusals(struct lower_error_list all, struct lower_error_list fatal) {
    struct lower_error_list joined = {};
    EXTEND(&joined, all);
    EXTEND(&joined, fatal);
    return error_distinct_errors(joined);
}

// The key of `error_distinct_errors`: the id, the span's source, line and column, and the message.
static bool error_same(const struct lower_error *a, const struct lower_error *b) {
    return slice_equal(a->id, b->id) && a->span.source_id == b->span.source_id && a->span.line == b->span.line
           && a->span.col == b->span.col && slice_equal(a->message, b->message);
}

// error.rs:80-96
struct lower_error_list error_distinct_errors(struct lower_error_list errors) {
    struct lower_error_list out = {};
    EACH (e, errors) {
        bool seen = false;
        EACH (kept, out)
            seen = seen || error_same(kept, e);
        if (!seen)
            PUSH(&out, *e);
    }
    return out;
}
