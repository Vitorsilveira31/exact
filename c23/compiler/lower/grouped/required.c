// contract/lower/src/grouped/required.rs
#include "../lower.h"

// required.rs:14-68
bool lower_lowerer_check_required_row(struct lower_lowerer *self, const struct ast_node *row,
                                      struct ast_attr_list attrs, struct ast_attr_list expanded, bool placed,
                                      bool native, struct lower_error *error) {
    const struct ast_attr *required = nullptr;
    EACH (a, attrs)
        if (!required && slice_equal(a->name, REQUIRES))
            required = a;
    if (!required)
        return true;
    struct slice layout = {};
    if (required->value.kind == EXPR_STR)
        layout = required->value.str.text;
    if (row->kind == AST_NODE_ELEMENT && slice_is(row->element.tag, "header")) {
        if (slice_is(layout, "navigation-bar"))
            return true;
        return error_err(TEXT("lower-route-bar"),
                         TEXT("On a `header`, `requires` takes `\"navigation-bar\"`."), required->span,
                         error);
    }
    if (!slice_is(layout, "value-row"))
        return error_err(
            TEXT("lower-grouped-list"),
            TEXT("`requires` takes `\"value-row\"`, a title and a value as direct `text` children or as "
                 "the `dt` and `dd` of one `dl`."),
            required->span, error);
    if (!placed)
        return error_err(
            TEXT("lower-grouped-list"),
            TEXT("Put `requires=\"value-row\"` on a row of a `list` with a grouped `listStyle`."),
            required->span, error);
    struct slice value = {};
    struct syntax_span_slice_pair refusal = {};
    if (native)
        refusal = (struct syntax_span_slice_pair){required->span, TEXT("the platform draws this button")};
    else if (cell_value_row(&self->cx, row, expanded, &value, &refusal))
        return true;
    return error_err(
        TEXT("lower-grouped-list"),
        format("This row requires `value-row`, but {}. Change that or remove `requires`.", refusal.second),
        refusal.first, error);
}
