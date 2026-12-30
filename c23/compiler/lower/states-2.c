// contract/lower/src/states.rs
#include "lower.h"

struct states_part {
    struct slice state;
    struct ast_attr row;
    bool class;
};
LIST(states_part_list, struct states_part);

struct states_longhand {
    struct slice name;
    struct expr value;
    struct syntax_span span;
    bool written;
    bool by_class;
    struct states_fold fold;
};
LIST(states_longhand_list, struct states_longhand);

struct states_early {
    size_t at;
    struct ast_attr row;
};
LIST(states_early_list, struct states_early);

struct states_late {
    struct ast_attr row;
    bool class;
};
LIST(states_late_list, struct states_late);

static const struct slice STATES_CHECKED_NAMES[] = {TEXT("checked"), TEXT("aria-checked"),
                                                    TEXT("aria-selected"), TEXT("aria-pressed")};

static bool states_press_row(const struct ast_attr *row, struct ast_attr_list base, struct ast_attr *out,
                             struct lower_error *error);
static bool states_press_factors(const struct expr *e, double out[2]);
static const struct expr *states_fold_body(void *context, struct slice name);
static struct expr_option states_written(struct ast_attr_list base, struct slice name);
static struct selection_choice_option states_choice(struct slice_selection_choice_map choices,
                                                    struct slice name);

// states.rs:494-531
// The press row an `:active` row lowers to (LLP 1061 D7). Its `scale` is CSS's: the value the
// node takes while pressed. The hosts multiply the node's own `scale` by the press's one factor,
// so over a written `scale` other than 1 the row is the target over that base, which Contract
// computes from two literals; any others name the fix. Over a `:hover` or `:focus-visible`
// `scale` the page holds the same target, from the press's progress, whatever the factor.
static bool states_press_row(const struct ast_attr *row, struct ast_attr_list base, struct ast_attr *out,
                             struct lower_error *error) {
    if (!slice_is(row->name, "scale")) {
        *out = ast_attr_clone(row);
        return true;
    }
    double own[2] = {1.0, 1.0};
    bool own_some = true;
    for (uint32_t i = base.count; i-- > 0;) {
        if (slice_is(base.at[i].name, "scale")) {
            own_some = states_press_factors(&base.at[i].value, own);
            break;
        }
    }
    double to[2] = {0.0, 0.0};
    bool to_some = states_press_factors(&row->value, to);
    bool own_one = own_some && own[0] == 1.0 && own[1] == 1.0;
    if (own_one && to_some && to[0] != to[1])
        return error_err(TEXT("lower-attr-value"),
                         TEXT("`scale` in `:active`: a press scales the node by one factor for both axes; "
                              "write one number"),
                         row->span, error);
    if (own_one) {
        *out = ast_attr_clone(row);
        return true;
    }
    if (own_some && to_some && own[0] != 0.0 && own[1] != 0.0
        && (float)(to[0] / own[0]) == (float)(to[1] / own[1])) {
        *out = ast_attr_clone(row);
        out->value = (struct expr){EXPR_NUMBER, .number = {to[0] / own[0], expr_span(&row->value)}};
        return true;
    }
    return error_err(
        TEXT("lower-attr-value"),
        TEXT("`scale` in `:active` over the node's own `scale`: the press scales the node's own scale by one "
             "factor for both axes, so Contract writes their quotient, which it computes from two numbers; "
             "write both as numbers, or as pairs in the same proportion (a base of 0 has no quotient), or "
             "leave the base at 1"),
        row->span, error);
}

// The factors of a `scale` value: a number, `none`, or text that `scale_parse` reads.
static bool states_press_factors(const struct expr *e, double out[2]) {
    switch (e->kind) {
    case EXPR_NUMBER:
        out[0] = out[1] = e->number.value;
        return true;
    case EXPR_NONE:
        out[0] = out[1] = 1.0;
        return true;
    case EXPR_STR: {
        if (slice_is(slice_trim(e->str.text), "none")) {
            out[0] = out[1] = 1.0;
            return true;
        }
        struct f32_x2_option pair = scale_parse(e->str.text);
        if (!pair.some)
            return false;
        out[0] = pair.value.at[0];
        out[1] = pair.value.at[1];
        return true;
    }
    default:
        return false;
    }
}

static const struct expr *states_fold_body(void *context, struct slice name) {
    struct fn_decl_ref_expr_ref_pair *found =
        slice_fn_decl_ref_expr_ref_pair_map_get(((struct lower_lowerer *)context)->fns, name);
    return found ? found->second : nullptr;
}

// The last of `base` that writes `name`, as an owned value.
static struct expr_option states_written(struct ast_attr_list base, struct slice name) {
    for (uint32_t i = base.count; i-- > 0;) {
        if (slice_equal(base.at[i].name, name))
            return (struct expr_option){true, expr_clone(&base.at[i].value)};
    }
    return (struct expr_option){};
}

static struct selection_choice_option states_choice(struct slice_selection_choice_map choices,
                                                    struct slice name) {
    struct selection_choice *found = slice_selection_choice_map_get(choices, name);
    if (!found)
        return (struct selection_choice_option){};
    return (struct selection_choice_option){true, selection_choice_clone(found)};
}

// states.rs:540-832
bool lower_lowerer_fold_states(struct lower_lowerer *self, struct ast_attr_list expanded,
                               struct state_target_option target, struct slice_expr_pair_list implied,
                               size_t class_len, const struct types_scope *scope, uint16_t locals,
                               struct slice_selection_choice_map choices, struct states_folded_option *out,
                               struct lower_error *error) {
    // Each part's row, and whether its class (or sheet) wrote it.
    struct states_part_list parts = {};
    for (uint32_t i = 0; i < expanded.count; i++) {
        struct slice_slice_pair_option split = state_of(expanded.at[i].name);
        if (!split.some)
            continue;
        struct ast_attr row = ast_attr_clone(&expanded.at[i]);
        row.name = split.value.second;
        PUSH(&parts, {split.value.first, row, i < class_len});
    }
    if (!parts.count) {
        *out = (struct states_folded_option){};
        return true;
    }
    const struct ast_attr *first = &parts.at[0].row;
    if (target.some) {
        for (uint32_t i = 0; i < parts.count; i++) {
            struct slice_option why =
                states_refused_target(target.value, parts.at[i].state, parts.at[i].row.name);
            if (why.some)
                return error_err(TEXT("lower-state-target"), why.value, parts.at[i].row.span, error);
        }
    }
    struct ast_attr_list base = {};
    for (uint32_t i = 0; i < expanded.count; i++) {
        if (!state_of(expanded.at[i].name).some)
            PUSH(&base, ast_attr_clone(&expanded.at[i]));
    }
    for (uint32_t i = 0; i < parts.count; i++) {
        const struct states_part *part = &parts.at[i];
        if (slice_is(part->row.name, "border-color")
            && !shorthands_computed_list(part->row.name, &part->row.value, states_fold_body, self, error))
            return false;
        struct lower_error_option refusal = states_refusal(part->state, &part->row, true);
        if (refusal.some) {
            *error = refusal.value;
            return false;
        }
    }
    // `:active` is the press D7's pressed paint shows on: the same paint said twice is
    // refused, naming both.
    for (uint32_t i = 0; i < parts.count; i++) {
        const struct states_part *part = &parts.at[i];
        if (!slice_is(part->state, "active") || !slice_is(part->row.name, "opacity"))
            continue;
        struct slice paint = TEXT("-exact-press-opacity");
        bool both = false;
        for (uint32_t j = 0; j < base.count && !both; j++)
            both = slice_equal(base.at[j].name, paint);
        if (both)
            return error_err(TEXT("lower-state-press-paint"),
                             format("`{}` in `:{}` and `{}` both say the press's look: keep one spelling",
                                    part->row.name, part->state, paint),
                             part->row.span, error);
    }
    // The conditions, from what the node writes; a state it never
    // writes never holds (`lower-state-dead`, a lint).
    struct expr_option disabled = states_written(base, TEXT("disabled"));
    struct expr_option checked = {};
    struct syntax_span span = first->span;
    for (size_t k = 0; k < sizeof STATES_CHECKED_NAMES / sizeof STATES_CHECKED_NAMES[0]; k++) {
        struct slice name = STATES_CHECKED_NAMES[k];
        struct expr_option written_value = states_written(base, name);
        if (!written_value.some)
            continue;
        struct expr v = written_value.value;
        struct attr_target_option attr_target = tags_attr(name);
        if (attr_target.some && attr_target.value.kind == ATTR_TARGET_PROP
            && prop_syntax(name, attr_target.value.prop).kind == PROP_SYNTAX_ARIA_BOOL) {
            struct expr_option literal = prop_value_aria_bool_literal(&v);
            if (literal.some)
                v = literal.value;
        }
        if (slice_is(name, "aria-pressed")) {
            if (v.kind == EXPR_STR) {
                bool pressed_true = slice_is(v.str.text, "true");
                struct syntax_span at = v.str.span;
                v = (struct expr){EXPR_BOOL, .bool_ = {pressed_true, at}};
            } else if (v.kind != EXPR_BOOL) {
                struct asm_ code = asm__new();
                uint16_t local_slots = locals;
                struct types_ty ty = {};
                if (!expr_compile(self, &code, &v, scope, &local_slots, &ty, error))
                    return false;
                if (ty.kind != TYPES_TY_BOOL) {
                    struct syntax_span at = expr_span(&v);
                    struct expr literal_true = {EXPR_STR, .str = {TEXT("true"), at}};
                    struct expr *left = BOX(expr_clone(&v));
                    struct expr *right = BOX(literal_true);
                    v = (struct expr){EXPR_BINARY, .binary = {BIN_OP_EQ, left, right, at}};
                }
            }
        }
        if (checked.some) {
            struct expr *left = BOX(checked.value);
            struct expr *right = BOX(v);
            checked.value = (struct expr){EXPR_BINARY, .binary = {BIN_OP_OR, left, right, span}};
        } else {
            checked = (struct expr_option){true, v};
        }
    }
    // Each folded longhand: its value, where, written, and whether its
    // class wrote every state row in it.
    struct states_longhand_list folded = {};
    struct slice_ast_attr_list_pair_list looks = {};
    for (uint32_t i = 0; i < parts.count; i++) {
        const struct states_part *part = &parts.at[i];
        if (slice_in(part->state, "disabled", "checked", "active"))
            continue;
        uint32_t at = 0;
        while (at < looks.count && !slice_equal(looks.at[at].first, part->state))
            at++;
        if (at == looks.count)
            PUSH(&looks, {part->state, {}});
        struct ast_attr_list *rows = &looks.at[at].second;
        struct slice_expr_pair_list pairs = {};
        if (!states_longhands(&part->row, &pairs, error))
            return false;
        for (uint32_t j = 0; j < pairs.count; j++) {
            struct slice l = pairs.at[j].first;
            RETAIN(r, rows, !slice_equal(r->name, l));
            struct ast_attr attr = ast_attr_clone(&part->row);
            attr.name = l;
            attr.value = pairs.at[j].second;
            PUSH(rows, attr);
        }
    }
    // `:checked` under `:disabled`: each state's rows in their order,
    // the class's then the node's.
    for (int k = 0; k < 2; k++) {
        struct slice state = k ? TEXT("disabled") : TEXT("checked");
        struct expr_option condition_option = k ? disabled : checked;
        if (!condition_option.some)
            continue;
        struct expr condition = condition_option.value;
        for (uint32_t i = 0; i < parts.count; i++) {
            const struct states_part *part = &parts.at[i];
            if (!slice_equal(part->state, state))
                continue;
            struct slice_expr_pair_list pairs = {};
            if (!states_longhands(&part->row, &pairs, error))
                return false;
            for (uint32_t j = 0; j < pairs.count; j++) {
                struct slice l = pairs.at[j].first;
                struct expr v = pairs.at[j].second;
                struct expr under = {};
                bool by_class = false;
                struct states_fold fold = {};
                uint32_t found = folded.count;
                for (uint32_t f = folded.count; f-- > 0;) {
                    if (slice_equal(folded.at[f].name, l)) {
                        found = f;
                        break;
                    }
                }
                if (found < folded.count) {
                    struct states_longhand taken = folded.at[found];
                    REMOVE(&folded, found, 1);
                    under = taken.value;
                    by_class = taken.by_class && part->class;
                    fold = taken.fold;
                } else {
                    struct expr_size_pair_option base_hit = {};
                    if (!states_base_of(base, l, &base_hit, error))
                        return false;
                    by_class = part->class;
                    // The base's, else what the node takes unwritten (a link's colour), else no row.
                    if (base_hit.some) {
                        const struct ast_attr *a = &base.at[base_hit.value.second];
                        under = base_hit.value.first;
                        if (a->written)
                            fold.base = (struct syntax_span_slice_pair_option){true, {a->span, a->name}};
                        fold.selection = states_choice(choices, a->name);
                    } else {
                        under = (struct expr){EXPR_NONE, .none = part->row.span};
                        for (uint32_t c = implied.count; c-- > 0;) {
                            if (slice_equal(implied.at[c].first, l)) {
                                under = expr_clone(&implied.at[c].second);
                                break;
                            }
                        }
                    }
                }
                // The author's row owns what it folds, unless its base is
                // a metric the compiler writes, which no author may (a
                // grouped list's ground): then the fold stays implied.
                bool metric = states_metric_in(&under);
                if (metric)
                    fold.base = (struct syntax_span_slice_pair_option){};
                // (Two parts of one state each stay: a later one with a
                // `none` arm, or over fewer sides, leaves the earlier's.)
                PUSH(&fold.parts, {state, part->row.span});
                if (self->sites) {
                    struct selection_choice_option taken_base = TAKE(&fold.selection);
                    struct selection_choice base_choice = {};
                    if (taken_base.some)
                        base_choice = taken_base.value;
                    else if (fold.base.some)
                        base_choice = selection_choice_row(&under, fold.base.value.first);
                    else
                        base_choice = selection_choice_unwritten(part->row.span);
                    struct selection_choice_option named = {};
                    if (part->class) {
                        struct slice attr_name = state_attr(format(":{}", state), part->row.name);
                        named = states_choice(choices, attr_name);
                    }
                    struct selection_choice selected = {};
                    if (named.some)
                        selected = named.value;
                    else
                        selected = selection_choice_row(&v, part->row.span);
                    struct selection_choice chosen = {};
                    if (!selection_choice_choose(
                            expr_clone(&condition), selected, base_choice, (struct slice_option){true, state},
                            (struct syntax_span_syntax_span_pair_option){}, &chosen, error))
                        return false;
                    fold.selection = (struct selection_choice_option){true, chosen};
                }
                struct expr value = {};
                if (!states_choose(expr_clone(&condition), v, under, part->row.span, &value, error))
                    return false;
                PUSH(&folded, {l, value, part->row.span, part->row.written && !metric, by_class, fold});
            }
        }
    }
    bool disabled_look = false;
    for (uint32_t i = 0; i < parts.count; i++) {
        if (slice_is(parts.at[i].state, "disabled"))
            disabled_look = true;
    }
    bool base_styled = lower_lowerer_styles_disabled(self, base, scope);
    size_t expanded_class_len = class_len;
    size_t class_rows = 0;
    for (size_t i = 0; i < class_len && i < expanded.count; i++) {
        if (!state_of(expanded.at[i].name).some)
            class_rows++;
    }
    // `:active`'s rows as the press paint's. The node's own row written
    // before one of its own rows lowers at its written place; every
    // other follows the base rows and the folds. Of one row written
    // twice the later holds, wherever the earlier stood: the class's
    // under the node's, and the node's own in the order written.
    struct states_early_list early = {};
    struct states_late_list late = {};
    for (uint32_t i = 0; i < expanded.count; i++) {
        struct slice_slice_pair_option split = state_of(expanded.at[i].name);
        if (!split.some || !slice_is(split.value.first, "active"))
            continue;
        struct ast_attr source = ast_attr_clone(&expanded.at[i]);
        source.name = split.value.second;
        struct ast_attr row = {};
        if (!states_press_row(&source, base, &row, error))
            return false;
        row.name = expanded.at[i].name;
        bool class = i < expanded_class_len;
        bool followed = false;
        for (uint32_t j = i + 1; j < expanded.count && !followed; j++)
            followed = !state_of(expanded.at[j].name).some;
        RETAIN(e, &early, !slice_equal(e->row.name, row.name));
        RETAIN(l, &late, !slice_equal(l->row.name, row.name));
        if (!class && followed) {
            size_t at = 0;
            for (uint32_t j = 0; j < i; j++) {
                if (!state_of(expanded.at[j].name).some)
                    at++;
            }
            PUSH(&early, {at, row});
        } else {
            PUSH(&late, {row, class});
        }
    }
    struct ast_attr_list attrs = {};
    struct size_list placed = {};
    uint32_t next = 0;
    for (uint32_t i = 0; i < base.count; i++) {
        while (next < early.count && early.at[next].at == i) {
            PUSH(&placed, attrs.count);
            PUSH(&attrs, early.at[next].row);
            next++;
        }
        PUSH(&attrs, base.at[i]);
    }
    size_t base_len = attrs.count;
    struct bool_list by_class_list = {};
    struct states_fold_list folds = {};
    for (uint32_t i = 0; i < folded.count; i++) {
        struct states_longhand *f = &folded.at[i];
        struct ast_attr attr = {.name = f->name, .value = f->value, .span = f->span, .written = f->written};
        PUSH(&attrs, attr);
        PUSH(&by_class_list, f->by_class);
        PUSH(&folds, f->fold);
    }
    size_t pressed = attrs.count;
    for (uint32_t i = 0; i < late.count; i++) {
        PUSH(&attrs, late.at[i].row);
        PUSH(&by_class_list, late.at[i].class);
    }
    struct states_folded result = {
        .attrs = attrs,
        .looks = looks,
        .disabled_look = disabled_look || base_styled,
        .class_len = class_rows,
        .base_len = base_len,
        .pressed = pressed,
        .early = placed,
        .by_class = by_class_list,
        .folds = folds,
    };
    *out = (struct states_folded_option){true, result};
    return true;
}
