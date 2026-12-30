// contract/lower/src/values.rs
#include "lower.h"

// Whether the text leaves every row of `rows` unset, as a `Text` value does.
static bool text_unsets_all(struct slice text, struct generated_style_id_list rows) {
    struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = text};
    EACH (row, rows)
        if (!style_value_unsets(&value, *row))
            return false;
    return true;
}

static bool has_row(struct generated_style_id_list rows, enum generated_style_id row) {
    EACH (x, rows)
        if (*x == row)
            return true;
    return false;
}

// Longhand `index` of a `flex` value, or false when it is malformed (`.ok()` of the syntax function).
static bool flex_part(const struct expr *value, size_t index, struct expr *out) {
    struct syntax_span span;
    return flex_component(value, index, out, &span);
}

// `scope.probe(e, shapes).unwrap_or(Ty::Unknown)`.
static struct types_ty probe_or_unknown(const struct types_scope *scope, const struct expr *e,
                                        const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct slice_syntax_span_pair error;
    if (types_scope_probe(scope, e, shapes, &ty, &error))
        return ty;
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// `matches!(scope.probe(e, shapes), Ok(Ty::String | Ty::Enum(_)))`.
static bool probes_text(const struct types_scope *scope, const struct expr *e,
                        const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct slice_syntax_span_pair error;
    return types_scope_probe(scope, e, shapes, &ty, &error)
           && (ty.kind == TYPES_TY_STRING || ty.kind == TYPES_TY_ENUM);
}

// `match scope.probe(e, shapes)`: a text or enum has its span, a refusal of branches its own, else none.
static struct syntax_span_option probe_span(const struct types_scope *scope, const struct expr *e,
                                            const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct slice_syntax_span_pair error;
    if (types_scope_probe(scope, e, shapes, &ty, &error)) {
        if (ty.kind == TYPES_TY_STRING || ty.kind == TYPES_TY_ENUM)
            return (struct syntax_span_option){true, expr_span(e)};
        return (struct syntax_span_option){};
    }
    if (slice_is(error.first, "type-branches"))
        return (struct syntax_span_option){true, error.second};
    return (struct syntax_span_option){};
}

// values.rs:1012-1024
bool values_css_wide_branches(const struct expr *e, struct generated_style_id_list rows) {
    switch (e->kind) {
    case EXPR_STR:
        return text_unsets_all(e->str.text, rows);
    case EXPR_TERNARY:
        return values_css_wide_branches(e->ternary.yes, rows)
               && values_css_wide_branches(e->ternary.no, rows);
    case EXPR_MATCH:
        return values_css_wide_branches(e->match.some, rows) && values_css_wide_branches(e->match.none, rows);
    case EXPR_LET:
        return values_css_wide_branches(e->let.body, rows);
    case EXPR_TYPED:
        return values_css_wide_branches(e->typed.value, rows);
    default:
        return false;
    }
}

// values.rs:1032-1112
struct syntax_span_option values_computed_string_arm(const struct expr *e, const struct types_scope *scope,
                                                     const struct types_shapes *shapes,
                                                     struct generated_style_id_list rows,
                                                     struct values_bound_list bound) {
    switch (e->kind) {
    case EXPR_TERNARY: {
        struct syntax_span_option result =
            values_computed_string_arm(e->ternary.yes, scope, shapes, rows, bound);
        if (result.some)
            return result;
        return values_computed_string_arm(e->ternary.no, scope, shapes, rows, bound);
    }
    case EXPR_MATCH: {
        struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
        struct types_ty probed = {};
        struct slice_syntax_span_pair probe_error;
        if (types_scope_probe(scope, e->match.subject, shapes, &probed, &probe_error)) {
            if (probed.kind == TYPES_TY_OPTION)
                ty = *probed.option;
        } else if (slice_is(probe_error.first, "type-branches")) {
            return (struct syntax_span_option){true, probe_error.second};
        }
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->match.var, {.kind = REF_LOCAL, .local = 0}, ty});
        types_scope_push(&inner, names);
        struct values_bound_list bound_some = values_bound_list_clone(bound);
        PUSH(&bound_some, {.name = e->match.var,
                           .value = nullptr,
                           .scope = types_scope_clone(scope),
                           .checked = NEW(struct syntax_span_option_option)});
        struct syntax_span_option result =
            values_computed_string_arm(e->match.some, &inner, shapes, rows, bound_some);
        if (result.some)
            return result;
        return values_computed_string_arm(e->match.none, scope, shapes, rows, bound);
    }
    case EXPR_LET: {
        struct types_ty ty = probe_or_unknown(scope, e->let.value, shapes);
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->let.name, {.kind = REF_LOCAL, .local = 0}, ty});
        types_scope_push(&inner, names);
        struct values_bound_list bound_body = values_bound_list_clone(bound);
        PUSH(&bound_body, {.name = e->let.name,
                           .value = e->let.value,
                           .scope = types_scope_clone(scope),
                           .checked = NEW(struct syntax_span_option_option)});
        return values_computed_string_arm(e->let.body, &inner, shapes, rows, bound_body);
    }
    case EXPR_IDENT: {
        // The last binding of the name; a binding of a `let` value is computed once and cached.
        uint32_t position = bound.count;
        while (position > 0 && !slice_equal(bound.at[position - 1].name, e->ident.name))
            position--;
        if (position > 0) {
            const struct values_bound *binding = &bound.at[position - 1];
            if (binding->value) {
                if (binding->checked->some)
                    return binding->checked->value;
                struct syntax_span_option result = values_computed_string_arm(
                    binding->value, &binding->scope, shapes, rows, SUBLIST(bound, 0, position - 1));
                *binding->checked = (struct syntax_span_option_option){true, result};
                return result;
            }
        }
        if (probes_text(scope, e, shapes))
            return (struct syntax_span_option){true, expr_span(e)};
        return (struct syntax_span_option){};
    }
    case EXPR_TYPED:
        return values_computed_string_arm(e->typed.value, scope, shapes, rows, bound);
    case EXPR_STR:
        if (text_unsets_all(e->str.text, rows))
            return (struct syntax_span_option){};
        return probe_span(scope, e, shapes);
    default:
        return probe_span(scope, e, shapes);
    }
}

// values.rs:1114-1127
// The string literals `e` can be: itself, or the arms of a `?:`, `match` or `let`.
void values_string_leaves(const struct expr *e, struct slice_syntax_span_pair_list *out) {
    switch (e->kind) {
    case EXPR_STR:
        PUSH(out, {e->str.text, e->str.span});
        return;
    case EXPR_TERNARY:
        values_string_leaves(e->ternary.yes, out);
        values_string_leaves(e->ternary.no, out);
        return;
    case EXPR_MATCH:
        values_string_leaves(e->match.some, out);
        values_string_leaves(e->match.none, out);
        return;
    case EXPR_LET:
        values_string_leaves(e->let.body, out);
        return;
    case EXPR_TYPED:
        values_string_leaves(e->typed.value, out);
        return;
    default:
        return;
    }
}

// values.rs:1129-1132
// CSS flex shorthand, projected into the three longhands before bytecode.
bool values_flex_component(const struct expr *value, size_t index, struct expr *out,
                           struct lower_error *error) {
    struct syntax_span span;
    if (flex_component(value, index, out, &span))
        return true;
    return error_err(TEXT("lower-attr-value"), FLEX_SYNTAX, span, error);
}

// values.rs:1136-1148
// A literal `flex` (a number or the CSS shorthand's text) as its three longhands; `None` for a
// computed one, which the bake's measured-layout lint judges.
struct f64_f64_slice_triple_option values_flex_longhands(const struct expr *value) {
    value = style_syntax_style_input(value);
    if (value->kind != EXPR_STR && !values_numeric_literal(value).some)
        return (struct f64_f64_slice_triple_option){};
    struct expr part;
    if (!flex_part(value, 0, &part))
        return (struct f64_f64_slice_triple_option){};
    struct f64_option grow = values_numeric_literal(&part);
    if (!grow.some)
        return (struct f64_f64_slice_triple_option){};
    if (!flex_part(value, 1, &part))
        return (struct f64_f64_slice_triple_option){};
    struct f64_option shrink = values_numeric_literal(&part);
    if (!shrink.some)
        return (struct f64_f64_slice_triple_option){};
    if (!flex_part(value, 2, &part) || part.kind != EXPR_STR)
        return (struct f64_f64_slice_triple_option){};
    return (struct f64_f64_slice_triple_option){true, {grow.value, shrink.value, part.str.text}};
}

// values.rs:1151-1161
// Whether a literal flex basis is a definite length: not `auto`, a content keyword or a zero percentage.
bool values_flex_basis_bounds(struct slice basis) {
    basis = slice_ascii_lower(slice_trim(basis));
    bool intrinsic = slice_in(basis, "auto", "content", "min-content", "max-content", "fit-content");
    bool zero_percent = false;
    struct slice number;
    if (slice_strip_suffix(basis, TEXT("%"), &number)) {
        struct f64_option value = num_css_f64(slice_trim(number));
        zero_percent = value.some && value.value == 0.0;
    }
    return !(intrinsic || zero_percent);
}

// values.rs:1163-1200
// Why a multi-column or break value is refused (LLP 1093 §1), if it is.
struct slice_option values_multicol_value(struct generated_style_id_list rows, struct slice v) {
    if (has_row(rows, GENERATED_STYLE_ID_COLUMN_RULE_STYLE)
        && slice_in(v, "dashed", "dotted", "double", "groove", "ridge", "inset", "outset"))
        return (struct slice_option){true,
                                     TEXT("the native hosts paint only `none`, `hidden` and `solid` column "
                                          "rules; Chrome would paint this one and they would not")};
    if ((has_row(rows, GENERATED_STYLE_ID_BREAK_BEFORE) || has_row(rows, GENERATED_STYLE_ID_BREAK_AFTER))
        && slice_in(v, "page", "left", "right", "recto", "verso", "always", "all", "region", "avoid-page",
                    "avoid-region"))
        return (struct slice_option){true,
                                     TEXT("is a page or region break, and exact3 fragments only into columns "
                                          "(pages and regions stay out); use `column`, `avoid-column`, "
                                          "`avoid` or `auto`")};
    if (has_row(rows, GENERATED_STYLE_ID_BREAK_INSIDE) && slice_in(v, "avoid-page", "avoid-region"))
        return (struct slice_option){true, TEXT("is a page or region value, and exact3 fragments only into "
                                                "columns; use `avoid-column`, `avoid` or `auto`")};
    if (has_row(rows, GENERATED_STYLE_ID_COLUMN_FILL) && slice_is(v, "balance-all"))
        return (struct slice_option){true,
                                     TEXT("balances every fragment of paged media, which exact3 does not "
                                          "have; use `balance` or `auto`")};
    if (has_row(rows, GENERATED_STYLE_ID_COLUMN_WIDTH) && slice_ends(v, TEXT("%")))
        return (struct slice_option){true,
                                     TEXT("CSS `column-width` is a length or `auto`, never a percentage; use "
                                          "`column-count` to divide the width")};
    return (struct slice_option){};
}
