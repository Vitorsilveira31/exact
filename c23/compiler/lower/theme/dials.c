// contract/lower/src/theme/dials.rs
#include "../lower.h"

// dials.rs:8-17
void dials_declare(struct plan_builder *b, const struct ast_component *root, const struct ast_binding *derive,
                   uint32_t id) {
    struct slice_option name = dials_dial_name(derive->name);
    if (!name.some)
        return;
    struct slice slot = dials_dial_slot(name.value);
    const struct ast_binding *state = nullptr;
    EACH (s, root->states)
        if (slice_equal(s->name, slot)) {
            state = s;
            break;
        }
    if (state && state->expr.kind == EXPR_NUMBER)
        plan_builder_dial(b, name.value, id, state->expr.number.value);
}
