// contract/cli/src/symbols/hints.rs
#include "../driver.h"

// hints.rs:7-29
struct compile_error_list hints_authored_action_hints(const struct ast_file *file,
                                                      struct compile_error_list all) {
    struct syntax_span_slice_option_map supplied = {};
    struct compile_error_list errors = {};
    EACH (error, all)
        PUSH(&errors, hints_action_hint(file, *error, &supplied));
    // Only the handler establishes that a supplied value needs an action.
    // Its binding can precede the handler in the diagnostic list.
    EACH (error, errors) {
        if (slice_in(error->id, "type-unknown-name", "type-unknown-function")) {
            struct slice_option *candidate = syntax_span_slice_option_map_get(supplied, error->span);
            if (candidate)
                hints_suggest(error, *candidate);
        }
    }
    return errors;
}

// hints.rs:31-40
void hints_suggest(struct compile_error *error, struct slice_option candidate) {
    uint32_t at = slice_find(error->message, TEXT("; did you mean `"), 0);
    if (at != NONE)
        error->message = slice_to(error->message, at);
    if (candidate.some)
        error->message = format("{}; did you mean `{}`?", error->message, candidate.value);
}
