// contract/lower/src/states.rs
#include "lower.h"

static const struct slice RUNNER_ROWS_1[] = {
    TEXT("background-color"), TEXT("color"),      TEXT("border-color"),
    TEXT("opacity"),          TEXT("box-shadow"), TEXT("-exact-tint-color"),
};
static const struct slice_list RUNNER_ROWS = {(void *)RUNNER_ROWS_1, 6, 0};
static const struct slice HOST_ROWS_1[] = {
    TEXT("scale"),         TEXT("background-color"), TEXT("color"),          TEXT("border-color"),
    TEXT("opacity"),       TEXT("box-shadow"),       TEXT("outline"),        TEXT("outline-style"),
    TEXT("outline-width"), TEXT("outline-color"),    TEXT("outline-offset"),
};
static const struct slice_list HOST_ROWS = {(void *)HOST_ROWS_1, 11, 0};
static const enum generated_style_id ACTIVE_ROWS_1[] = {GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR};
static const enum generated_style_id ACTIVE_ROWS_2[] = {GENERATED_STYLE_ID_PRESS_COLOR};
static const enum generated_style_id ACTIVE_ROWS_3[] = {GENERATED_STYLE_ID_PRESS_CURSOR};
static const enum generated_style_id ACTIVE_ROWS_4[] = {GENERATED_STYLE_ID_PRESS_OPACITY_TO};
static const enum generated_style_id ACTIVE_ROWS_5[] = {GENERATED_STYLE_ID_PRESS_SCALE};
static const struct slice_generated_style_id_list_pair ACTIVE_ROWS_6[] = {
    {TEXT("background-color"), {(void *)ACTIVE_ROWS_1, 1, 0}},
    {TEXT("color"), {(void *)ACTIVE_ROWS_2, 1, 0}},
    {TEXT("cursor"), {(void *)ACTIVE_ROWS_3, 1, 0}},
    {TEXT("opacity"), {(void *)ACTIVE_ROWS_4, 1, 0}},
    {TEXT("scale"), {(void *)ACTIVE_ROWS_5, 1, 0}},
};
static const struct slice_generated_style_id_list_pair_list ACTIVE_ROWS = {(void *)ACTIVE_ROWS_6, 5, 0};
static const struct slice STATES_SIDES_1[] = {
    TEXT("border-top-color"),
    TEXT("border-right-color"),
    TEXT("border-bottom-color"),
    TEXT("border-left-color"),
};
const struct slice_list STATES_SIDES = {(void *)STATES_SIDES_1, 4, 0};

static const struct slice STATES_EDGES[] = {
    TEXT("border-top"),
    TEXT("border-right"),
    TEXT("border-bottom"),
    TEXT("border-left"),
};
static const enum generated_style_id STATES_COLOURS[] = {
    GENERATED_STYLE_ID_BORDER_COLOR_TOP,
    GENERATED_STYLE_ID_BORDER_COLOR_RIGHT,
    GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM,
    GENERATED_STYLE_ID_BORDER_COLOR_LEFT,
};

static bool states_unset_in(const struct expr *e);

// states.rs:80-105
struct slice_option states_refused_target(enum state_target target, struct slice state, struct slice row) {
    bool taken = false;
    struct slice why = TEXT("");
    switch (target) {
    case STATE_TARGET_NATIVE_FOCUS_OUTLINE:
        taken =
            slice_is(state, "focus-visible")
            && slice_in(row, "outline", "outline-width", "outline-style", "outline-color", "outline-offset");
        why = TEXT("a native control that accepts only a keyboard focus outline");
        break;
    case STATE_TARGET_NATIVE_CONTROL:
        why = TEXT("a native control");
        break;
    case STATE_TARGET_NATIVE_BUTTON:
        taken = slice_is(state, "active");
        why = TEXT("a native button, whose non-press states are the platform's");
        break;
    case STATE_TARGET_LIST_ROW:
        taken = slice_is(state, "active");
        why = TEXT("a list's row, whose non-press states are the cell's");
        break;
    }
    if (taken)
        return (struct slice_option){};
    return (struct slice_option){
        true,
        format("a state part on {}: its states are the platform's; style it with `accent-color`, or a box of "
               "your own",
               why),
    };
}

// states.rs:108-111
struct attr_target_option states_active_target(struct slice row) {
    EACH (pair, ACTIVE_ROWS)
        if (slice_equal(pair->first, row))
            return (struct attr_target_option){true, {.kind = ATTR_TARGET_STYLES, .styles = pair->second}};
    return (struct attr_target_option){};
}

// states.rs:164-175
bool states_admitted(struct slice name, struct slice state) {
    if (slice_list_has(STATES_SIDES, name))
        name = TEXT("border-color");
    if (slice_in(state, "disabled", "checked"))
        return slice_list_has(RUNNER_ROWS, name);
    if (slice_is(state, "active")) {
        EACH (pair, ACTIVE_ROWS)
            if (slice_equal(pair->first, name))
                return true;
        return false;
    }
    return slice_list_has(HOST_ROWS, name);
}

// states.rs:178-180
bool states_literal_rows(struct slice state) {
    return !slice_in(state, "active", "disabled", "checked");
}

// The rows a state takes, as the names it is refused against.
static struct slice_list states_state_rows(struct slice state) {
    if (!slice_is(state, "active"))
        return slice_in(state, "disabled", "checked") ? RUNNER_ROWS : HOST_ROWS;
    struct slice_list rows = {};
    EACH (pair, ACTIVE_ROWS)
        PUSH(&rows, pair->first);
    return rows;
}

// states.rs:186-213
struct lower_error_option states_refusal(struct slice state, const struct ast_attr *row, bool values) {
    if (!states_admitted(row->name, state)) {
        struct slice_list quoted = {};
        EACH (r, states_state_rows(state))
            PUSH(&quoted, format("`{}`", *r));
        struct slice why = TEXT("");
        if (slice_is(state, "active"))
            why = slice_in(row->name, "border-color", "box-shadow")
                      ? TEXT(" and is the host's press, whose paint draws no border or shadow yet")
                      : TEXT(" and is the host's press");
        return (struct lower_error_option){
            true,
            {
                TEXT("lower-state-row"),
                format("`{}` in `:{}`: a state part takes paint rows only, so a state never lays out{}; "
                       "`:{}` takes {}",
                       row->name, state, why, state, slice_join(quoted, TEXT(", "))),
                row->span,
            },
        };
    }
    if (!states_literal_rows(state))
        return (struct lower_error_option){};
    return states_look_refusal(state, row, values);
}

// states.rs:216-239
struct lower_error_option states_look_refusal(struct slice state, const struct ast_attr *row, bool values) {
    // A look's colour stands in for the node's own, which its subtree takes,
    // so `inherit` and `currentcolor` say nothing there; `:active` refuses
    // them too.
    if (slice_is(row->name, "color") && row->value.kind == EXPR_STR) {
        struct slice value = row->value.str.text;
        if (slice_in(slice_ascii_lower(slice_trim(value)), "inherit", "currentcolor"))
            return (struct lower_error_option){
                true,
                {
                    TEXT("lower-attr-value"),
                    format("`:{} color=\"{}\"`: a look's colour stands in for the node's own, so it names a "
                           "colour or a "
                           "token's name; write the value",
                           state, value),
                    row->value.str.span,
                },
            };
    }
    if (values
        && !(row->value.kind == EXPR_STR || row->value.kind == EXPR_NUMBER || row->value.kind == EXPR_BOOL))
        return (struct lower_error_option){
            true,
            {
                TEXT("lower-state-literal"),
                format("`{}` in `:{}` is computed: the host applies its state on its own, with no round trip "
                       "to the "
                       "runner, so its rows are literals (a token's name is one)",
                       row->name, state),
                expr_span(&row->value),
            },
        };
    return (struct lower_error_option){};
}

// states.rs:245-251
struct slice states_checked_as(struct slice state, struct slice row) {
    if (slice_is(state, "active") && !slice_is(row, "opacity"))
        return state_attr(TEXT(":active"), row);
    return row;
}

// states.rs:255-278
bool states_longhands(const struct ast_attr *row, struct slice_expr_pair_list *out,
                      struct lower_error *error) {
    *out = (struct slice_expr_pair_list){};
    if (slice_is(row->name, "outline")) {
        static const struct slice OUTLINE_PARTS[] = {TEXT("outline-width"), TEXT("outline-style"),
                                                     TEXT("outline-color")};
        for (uint32_t i = 0; i < 3; i++) {
            struct expr value = {};
            if (!shorthands_component(&row->value, TEXT("outline"), i, &value, error))
                return false;
            PUSH(out, {OUTLINE_PARTS[i], value});
        }
        return true;
    }
    if (!slice_is(row->name, "border-color")) {
        PUSH(out, {row->name, expr_clone(&row->value)});
        return true;
    }
    struct expr_list_option sides = {};
    if (!shorthands_sides(TEXT("border-color"), &row->value, &sides, error))
        return false;
    uint32_t count = sides.some ? sides.value.count : STATES_SIDES.count;
    for (uint32_t i = 0; i < count && i < STATES_SIDES.count; i++) {
        const struct expr *value = sides.some ? &sides.value.at[i] : &row->value;
        PUSH(out, {STATES_SIDES.at[i], expr_clone(value)});
    }
    return true;
}

// The index of the side longhand `l` names, or -1.
static int states_side_index(struct slice l) {
    for (uint32_t i = 0; i < STATES_SIDES.count; i++)
        if (slice_equal(STATES_SIDES.at[i], l))
            return (int)i;
    return -1;
}

// states.rs:283-320
bool states_base_of(struct ast_attr_list base, struct slice l, struct expr_size_pair_option *out,
                    struct lower_error *error) {
    *out = (struct expr_size_pair_option){};
    for (uint32_t i = 0; i < base.count; i++) {
        const struct ast_attr *a = &base.at[i];
        if (slice_equal(a->name, l)) {
            *out = (struct expr_size_pair_option){true, {expr_clone(&a->value), i}};
            continue;
        }
        int side = states_side_index(l);
        if (side < 0)
            continue;
        struct slice edge = STATES_EDGES[side];
        if (slice_is(a->name, "border-color")) {
            struct expr_list_option sides = {};
            if (!shorthands_sides(TEXT("border-color"), &a->value, &sides, error))
                return false;
            struct expr value = expr_clone(sides.some ? &sides.value.at[side] : &a->value);
            *out = (struct expr_size_pair_option){true, {value, i}};
        } else if (slice_is(a->name, "border") || slice_equal(a->name, edge)) {
            struct generated_style_id_list rows = shorthands_rows(a->name);
            for (uint32_t k = 0; k < rows.count; k++) {
                if (rows.at[k] != STATES_COLOURS[side])
                    continue;
                struct expr value = {};
                if (!shorthands_component(&a->value, a->name, k, &value, error))
                    return false;
                *out = (struct expr_size_pair_option){true, {value, i}};
                break;
            }
        }
    }
    return true;
}

// Whether `name` is read by `under` where it is not rebound there, so an arm binding it would hide it.
static bool states_hides(struct slice name, const struct expr *under) {
    struct slice_list bound = {};
    struct slice_list reads = {};
    disabled_look_free_reads(under, &bound, &reads);
    return slice_list_has(reads, name);
}

// Binds `under` as the base beside `value`, under a name no source spells, so that an
// arm's own binding does not hide it.
static struct expr states_bind_under(struct expr value, const struct expr *under);

// states.rs:327-379
struct expr states_over(struct expr value, const struct expr *under) {
    switch (value.kind) {
    case EXPR_NONE:
        return expr_clone(under);
    case EXPR_LET:
        if (states_hides(value.let.name, under))
            return states_bind_under(value, under);
        value.let.body = BOX(states_over(*value.let.body, under));
        return value;
    case EXPR_MATCH:
        if (states_hides(value.match.var, under))
            return states_bind_under(value, under);
        value.match.some = BOX(states_over(*value.match.some, under));
        value.match.none = BOX(states_over(*value.match.none, under));
        return value;
    case EXPR_TERNARY:
        value.ternary.yes = BOX(states_over(*value.ternary.yes, under));
        value.ternary.no = BOX(states_over(*value.ternary.no, under));
        return value;
    default:
        return value;
    }
}
static struct expr states_bind_under(struct expr value, const struct expr *under) {
    struct syntax_span span = expr_span(&value);
    struct expr base = {EXPR_IDENT, .ident = {STATES_BASE, span}};
    return (struct expr){
        EXPR_LET,
        .let = {.name = STATES_BASE,
                .value = BOX(expr_clone(under)),
                .body = BOX(states_over(value, &base)),
                .span = span},
    };
}

// states.rs:384-394
bool states_metric_in(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return metrics_sheet(e->str.text).some;
    case EXPR_TERNARY:
        return states_metric_in(e->ternary.yes) || states_metric_in(e->ternary.no);
    case EXPR_MATCH:
        return states_metric_in(e->match.some) || states_metric_in(e->match.none);
    case EXPR_LET:
        return states_metric_in(e->let.body);
    default:
        return false;
    }
}

// Whether `e` is a choice with no value somewhere in it.
static bool states_unset_in(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return states_unset_in(e->ternary.yes) || states_unset_in(e->ternary.no);
    case EXPR_MATCH:
        return states_unset_in(e->match.some) || states_unset_in(e->match.none);
    default:
        return false;
    }
}

// `condition && b`, or `b` without a condition.
static struct expr states_and(const struct expr_option *condition, struct expr b, struct syntax_span span) {
    if (!condition->some)
        return b;
    return (struct expr){
        EXPR_BINARY,
        .binary = {.op = BIN_OP_AND,
                   .left = BOX(expr_clone(&condition->value)),
                   .right = BOX(b),
                   .span = span},
    };
}

// states.rs:409-432
bool states_cases(const struct expr *value, struct expr_option condition, struct syntax_span span,
                  struct expr_option_expr_pair_list *out) {
    if (value->kind == EXPR_NONE)
        return true;
    if (value->kind == EXPR_TERNARY) {
        struct expr negated = {
            EXPR_UNARY,
            .unary = {.op = UN_OP_NOT, .operand = BOX(expr_clone(value->ternary.condition)), .span = span},
        };
        struct expr_option yes = {true, states_and(&condition, expr_clone(value->ternary.condition), span)};
        struct expr_option no = {true, states_and(&condition, negated, span)};
        return states_cases(value->ternary.yes, yes, span, out)
               && states_cases(value->ternary.no, no, span, out);
    }
    if (states_unset_in(value))
        return false;
    PUSH(out, {condition, expr_clone(value)});
    return true;
}

// states.rs:438-467
bool states_choose(struct expr condition, struct expr value, struct expr under, struct syntax_span span,
                   struct expr *out, struct lower_error *error) {
    if (under.kind != EXPR_NONE || !states_unset_in(&value)) {
        struct expr chosen = states_over(value, &under);
        *out = (struct expr){
            EXPR_TERNARY,
            .ternary = {.condition = BOX(condition), .yes = BOX(chosen), .no = BOX(under), .span = span},
        };
        return true;
    }
    struct expr_option_expr_pair_list chosen = {};
    if (!states_cases(&value, (struct expr_option){true, condition}, span, &chosen))
        return error_err(
            TEXT("lower-state-row"),
            TEXT("a state's row chooses no value in a `match` arm, and the node writes no base row for it "
                 "to keep: write the row on the node too, or give each arm a value"),
            expr_span(&value), error);
    struct expr rest = under;
    for (uint32_t i = chosen.count; i-- > 0;) {
        struct expr_option c = chosen.at[i].first;
        struct expr v = chosen.at[i].second;
        if (c.some) {
            struct expr tail = rest;
            rest = (struct expr){
                EXPR_TERNARY,
                .ternary = {.condition = BOX(c.value), .yes = BOX(v), .no = BOX(tail), .span = span},
            };
        } else {
            rest = v;
        }
    }
    *out = rest;
    return true;
}

// states.rs:470-485
struct slice_option states_row_name(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_TEXT_COLOR:
        return (struct slice_option){true, TEXT("color")};
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
        return (struct slice_option){true, TEXT("background-color")};
    case GENERATED_STYLE_ID_OPACITY:
        return (struct slice_option){true, TEXT("opacity")};
    case GENERATED_STYLE_ID_BOX_SHADOW:
        return (struct slice_option){true, TEXT("box-shadow")};
    case GENERATED_STYLE_ID_TINT_COLOR:
        return (struct slice_option){true, TEXT("-exact-tint-color")};
    case GENERATED_STYLE_ID_PRESS_SCALE:
        return (struct slice_option){true, TEXT("scale")};
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
        return (struct slice_option){true, STATES_SIDES.at[0]};
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
        return (struct slice_option){true, STATES_SIDES.at[1]};
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
        return (struct slice_option){true, STATES_SIDES.at[2]};
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
        return (struct slice_option){true, STATES_SIDES.at[3]};
    default:
        return (struct slice_option){};
    }
}
