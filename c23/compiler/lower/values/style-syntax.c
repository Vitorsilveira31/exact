// contract/lower/src/values/style_syntax.rs
#include "../lower.h"

static enum style_syntax style_syntax_row_kind(enum generated_style_id row);

// style_syntax.rs:6-53
bool style_syntax_additional(const struct expr *value, const struct expr *waiver, bool controller,
                             struct expr *out, struct lower_error *error) {
    if (waiver && waiver->kind == EXPR_TERNARY) {
        struct expr yes, no;
        if (!style_syntax_additional(value, waiver->ternary.yes, controller, &yes, error))
            return false;
        if (!style_syntax_additional(value, waiver->ternary.no, controller, &no, error))
            return false;
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(waiver->ternary.condition)), BOX(yes),
                                                       BOX(no), waiver->ternary.span}};
        return true;
    }
    struct slice ignore = TEXT("auto");
    if (waiver && waiver->kind == EXPR_STR)
        ignore = waiver->str.text;
    const struct expr *input = style_syntax_style_input(value);
    struct slice words;
    if (input->kind == EXPR_TERNARY) {
        struct expr yes, no;
        if (!style_syntax_additional(input->ternary.yes, waiver, controller, &yes, error))
            return false;
        if (!style_syntax_additional(input->ternary.no, waiver, controller, &no, error))
            return false;
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(input->ternary.condition)), BOX(yes),
                                                       BOX(no), input->ternary.span}};
        return true;
    }
    if (input->kind == EXPR_STR && safe_area_additional(input->str.text).some)
        words = input->str.text;
    else if ((input->kind == EXPR_NUMBER && input->number.value == 0.) || input->kind == EXPR_NONE)
        words = TEXT("0");
    else
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Use one to four signed px lengths or zero for the additional safe area"),
                         expr_span(value), error);
    const char *target = controller ? "controller" : "additional";
    *out = (struct expr){EXPR_STR, .str = {format("{} {} / {}", target, words, ignore), expr_span(value)}};
    return true;
}

// style_syntax.rs:55-73
bool style_syntax_safe_area_padding(const struct expr *value, struct expr *out, struct lower_error *error) {
    const struct expr *input = style_syntax_style_input(value);
    if (input->kind == EXPR_TERNARY) {
        struct expr yes, no;
        if (!style_syntax_safe_area_padding(input->ternary.yes, &yes, error))
            return false;
        if (!style_syntax_safe_area_padding(input->ternary.no, &no, error))
            return false;
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(input->ternary.condition)), BOX(yes),
                                                       BOX(no), input->ternary.span}};
        return true;
    }
    if (input->kind == EXPR_STR && safe_area_padding(input->str.text, 0.f).some) {
        *out = (struct expr){EXPR_STR, .str = {format("padding {}", input->str.text), input->str.span}};
        return true;
    }
    if (input->kind == EXPR_NUMBER && input->number.value == 0.) {
        *out = (struct expr){EXPR_STR, .str = {TEXT("padding 0"), input->number.span}};
        return true;
    }
    return error_err(
        TEXT("lower-attr-value"),
        TEXT("Use one to four safe-area padding values (auto, zero or nonnegative px below 1024px)"),
        expr_span(value), error);
}

// style_syntax.rs:76-83
const struct expr *style_syntax_enum_argument(const struct expr *value) {
    const struct expr *argument = nullptr;
    while (value->kind == EXPR_TYPED && value->typed.type.kind == TYPE_EXPR_ENUM) {
        value = value->typed.value;
        argument = value;
    }
    return argument;
}

// style_syntax.rs:87-89
const struct expr *style_syntax_style_input(const struct expr *value) {
    const struct expr *argument = style_syntax_enum_argument(value);
    return argument ? argument : value;
}

// style_syntax.rs:92-97
const struct expr *style_syntax_style_binding(const struct expr *value) {
    const struct expr *input = style_syntax_style_input(value);
    return input->kind == EXPR_STR ? input : value;
}

static struct fn_decl_ref_expr_ref_pair_option gap_fn_lookup(void *context, struct slice name) {
    struct fn_decl_ref_expr_ref_pair *found =
        slice_fn_decl_ref_expr_ref_pair_map_get(((struct lower_lowerer *)context)->fns, name);
    return found ? (struct fn_decl_ref_expr_ref_pair_option){true, *found}
                 : (struct fn_decl_ref_expr_ref_pair_option){};
}

// style_syntax.rs:102-120
bool lower_lowerer_check_gap_results(struct lower_lowerer *self, const struct ast_attr *a,
                                     bool (*check)(void *context, const struct ast_attr *,
                                                   struct lower_error *error),
                                     void *context, struct lower_error *error) {
    struct expr_ref_list results = components_frames_style_results(&a->value);
    EACH (result, results) {
        struct slice_option text = keyframes_computed_string(*result, gap_fn_lookup, self);
        if (text.some) {
            struct syntax_span span = expr_span(*result);
            struct ast_attr attr = {a->name, (struct expr){EXPR_STR, .str = {text.value, span}}, span,
                                    a->written};
            if (!check(context, &attr, error))
                return false;
        }
    }
    return true;
}

// style_syntax.rs:139-145
enum style_syntax style_syntax(const struct attr_target *target) {
    switch (target->kind) {
    case ATTR_TARGET_FLEX:
    case ATTR_TARGET_SHORTHAND:
        return STYLE_SYNTAX_SHORTHAND;
    case ATTR_TARGET_STYLES:
        return style_syntax_row_syntax(target->styles);
    default:
        return STYLE_SYNTAX_VALUE;
    }
}

// style_syntax.rs:147-170
static bool style_syntax_priority(enum generated_style_id row, uint8_t *priority, enum style_syntax *syntax) {
    *syntax = style_syntax_row_kind(row);
    switch (*syntax) {
    case STYLE_SYNTAX_MOTION:
        *priority = 0;
        return true;
    case STYLE_SYNTAX_GRID:
        *priority = 1;
        return true;
    case STYLE_SYNTAX_CONTENT_VISIBILITY:
        *priority = 2;
        return true;
    case STYLE_SYNTAX_PORTABLE_KEYWORDS:
        *priority = 3;
        return true;
    case STYLE_SYNTAX_ENUM_KEYWORDS:
        *priority = 4;
        return true;
    default:
        break;
    }
    if (generated_style_id_codec(row) == STYLE_CODEC_ENUM) {
        *priority = 4;
        *syntax = STYLE_SYNTAX_ENUM_KEYWORDS;
        return true;
    }
    return false;
}

enum style_syntax style_syntax_row_syntax(struct generated_style_id_list rows) {
    if (rows.count == 1)
        return style_syntax_row_kind(rows.at[0]);
    if (values_four_sided(rows))
        return STYLE_SYNTAX_SIDES;
    // The first row with the lowest priority wins, as Rust's min_by_key.
    bool found = false;
    uint8_t best_priority = 0;
    enum style_syntax best = STYLE_SYNTAX_VALUE;
    EACH (row, rows) {
        uint8_t priority;
        enum style_syntax syntax;
        if (style_syntax_priority(*row, &priority, &syntax) && (!found || priority < best_priority)) {
            found = true;
            best_priority = priority;
            best = syntax;
        }
    }
    return best;
}

// style_syntax.rs:172-188
static enum style_syntax style_syntax_row_kind(enum generated_style_id row) {
    switch (row) {
    case GENERATED_STYLE_ID_FONT_FAMILY:
        return STYLE_SYNTAX_FONT_FAMILY;
    case GENERATED_STYLE_ID_TRANSITION:
    case GENERATED_STYLE_ID_ANIMATION:
    case GENERATED_STYLE_ID_EXIT_ANIMATION:
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
        return STYLE_SYNTAX_MOTION;
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS:
        return STYLE_SYNTAX_GRID;
    case GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT:
        return STYLE_SYNTAX_INTRINSIC_HEIGHT;
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY:
        return STYLE_SYNTAX_CONTENT_VISIBILITY;
    case GENERATED_STYLE_ID_MODE:
        return STYLE_SYNTAX_MODE_PINS;
    case GENERATED_STYLE_ID_RESIZE:
    case GENERATED_STYLE_ID_USER_SELECT:
        return STYLE_SYNTAX_PORTABLE_KEYWORDS;
    default:
        if (generated_style_id_codec(row) == STYLE_CODEC_ENUM)
            return STYLE_SYNTAX_ENUM_KEYWORDS;
        return STYLE_SYNTAX_VALUE;
    }
}

// Byte offset of the first ASCII letter, or the length when there is none.
static uint32_t style_syntax_first_letter(struct slice text) {
    uint32_t i = 0;
    while (i < text.length && !is_ascii_letter((unsigned char)text.at[i]))
        i++;
    return i;
}

// The inner `write` of grid_tokens: a text's length tokens are written in place.
static void style_syntax_grid_write(struct lower_cx *cx, struct expr *e, bool *changed) {
    switch (e->kind) {
    case EXPR_STR: {
        struct builder out = {};
        struct slice rest = e->str.text;
        for (uint32_t start = style_syntax_first_letter(rest); start < rest.length;
             start = style_syntax_first_letter(rest)) {
            struct slice before = slice_to(rest, start);
            struct slice word = slice_from(rest, start);
            uint32_t end = 0;
            while (end < word.length) {
                unsigned char c = word.at[end];
                if (!(is_ascii_alphanumeric(c) || c == '-' || c == '_' || c == '.'))
                    break;
                end++;
            }
            // A word that follows a digit is the number's unit (`1fr`, `9.5rem`).
            unsigned char last = before.length ? before.at[before.length - 1] : 0;
            bool unit = before.length && (is_ascii_digit(last) || last == '.');
            struct slice name = slice_to(word, end);
            put(&out, before);
            struct measure_kind_slice_list_pair_option measured = theme_measure_written(cx, name);
            if (measured.some && !unit && measured.value.first == MEASURE_KIND_LENGTH
                && measured.value.second.count == 1) {
                put(&out, measured.value.second.at[0]);
                *changed = true;
            } else {
                put(&out, name);
            }
            rest = slice_from(word, end);
        }
        put(&out, rest);
        e->str.text = built(&out);
        break;
    }
    case EXPR_TERNARY:
        style_syntax_grid_write(cx, e->ternary.yes, changed);
        style_syntax_grid_write(cx, e->ternary.no, changed);
        break;
    case EXPR_MATCH:
        style_syntax_grid_write(cx, e->match.some, changed);
        style_syntax_grid_write(cx, e->match.none, changed);
        break;
    case EXPR_LET:
        style_syntax_grid_write(cx, e->let.body, changed);
        break;
    default:
        break;
    }
}

// style_syntax.rs:195-240
struct ast_attr_option style_syntax_grid_tokens(struct lower_cx *cx, const struct ast_attr *a) {
    struct ast_attr out = ast_attr_clone(a);
    bool changed = false;
    style_syntax_grid_write(cx, &out.value, &changed);
    return changed ? (struct ast_attr_option){true, out} : (struct ast_attr_option){};
}
