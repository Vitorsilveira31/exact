// contract/lower/src/values.rs
#include "lower.h"

static bool values_possible_z_index(struct template_part_list parts);

// The checks of one literal's alternatives, as `check_style_value` runs them on each.
struct values_alt_check {
    struct lower_cx *cx;
    struct generated_style_id_list rows;
    struct font_use_list fonts;
    const struct types_scope *scope;
    const struct types_shapes *shapes;
    enum style_syntax syntax;
};

struct values_token_check {
    const struct ast_attr *a;
    struct values_alt_check *check;
};

struct values_style_check {
    struct lower_lowerer *self;
    struct generated_style_id_list rows;
    const struct types_ty *ty;
    struct font_use_list fonts;
    const struct types_scope *scope;
};

struct values_pending {
    const struct expr *value;
    struct syntax_span span;
};

LIST(values_pending_list, struct values_pending);

static bool values_has_row(struct generated_style_id_list rows, enum generated_style_id row) {
    EACH (r, rows)
        if (*r == row)
            return true;
    return false;
}

static char values_ascii_lower(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
}

static bool values_check_style_attr(void *context, const struct ast_attr *attr, struct lower_error *error) {
    struct values_style_check *check = context;
    return values_check_style_value(&check->self->cx, attr, check->rows, check->ty, check->fonts,
                                    check->scope, &check->self->types->shapes, error);
}

// values.rs:419-435
bool lower_lowerer_check_style(struct lower_lowerer *self, const struct ast_attr *a,
                               struct generated_style_id_list rows, const struct types_ty *ty,
                               struct font_use_list fonts, const struct types_scope *scope,
                               struct lower_error *error) {
    struct values_style_check check = {self, rows, ty, fonts, scope};
    if (!values_check_style_attr(&check, a, error))
        return false;
    if (rows.count
        && (rows.at[0] == GENERATED_STYLE_ID_ROW_GAP || rows.at[0] == GENERATED_STYLE_ID_COLUMN_GAP)
        && types_ty_is_string(ty))
        return lower_lowerer_check_gap_results(self, a, values_check_style_attr, &check, error);
    return true;
}

// values.rs:440-461
bool values_safe_area_ignore(const struct expr *value, struct expr_bool_pair *out,
                             struct lower_error *error) {
    const struct expr *input = style_syntax_style_input(value);
    if (input->kind == EXPR_TERNARY) {
        struct expr_bool_pair yes, no;
        if (!values_safe_area_ignore(input->ternary.yes, &yes, error))
            return false;
        if (!values_safe_area_ignore(input->ternary.no, &no, error))
            return false;
        *out = (struct expr_bool_pair){
            {EXPR_TERNARY, .ternary = {BOX(expr_clone(input->ternary.condition)), BOX(yes.first),
                                       BOX(no.first), input->ternary.span}},
            yes.second || no.second};
        return true;
    }
    if (input->kind == EXPR_STR && slice_is(input->str.text, "none")) {
        *out = (struct expr_bool_pair){{EXPR_STR, .str = {TEXT("auto"), input->str.span}}, false};
        return true;
    }
    struct ignore_option policy = {};
    if (input->kind == EXPR_STR)
        policy = ignore_parse(input->str.text);
    if (policy.some) {
        struct slice words = input->str.text;
        bool has_region = false;
        EACH (word, slice_split_ascii_whitespace(words))
            if (slice_in(*word, "container", "keyboard")) {
                has_region = true;
                break;
            }
        struct slice wire = has_region ? words : format("container keyboard {}", words);
        *out = (struct expr_bool_pair){{EXPR_STR, .str = {wire, input->str.span}}, policy.value.align_bottom};
        return true;
    }
    return error_err(
        TEXT("lower-attr-value"),
        TEXT("`-exact-safe-area-ignore` takes none or distinct literal regions (container, keyboard) and "
             "edges (top, right, bottom, left), with `align bottom` only after a bottom-only request"),
        expr_span(value), error);
}

static bool values_check_alt(void *context, const struct ast_attr *alt, struct lower_error *error) {
    struct values_alt_check *check = context;
    struct types_ty alt_ty = {.kind = alt->value.kind == EXPR_NUMBER ? TYPES_TY_NUMBER : TYPES_TY_STRING};
    return lower_values_style_value(check->cx, alt, check->rows, &alt_ty, check->fonts, check->scope,
                                    check->shapes, check->syntax, error);
}

static bool values_token_accepts(void *context, struct expr value) {
    struct values_token_check *token = context;
    struct ast_attr alt = *token->a;
    alt.value = value;
    struct lower_error ignored = {};
    return values_check_alt(token->check, &alt, &ignored);
}

// values.rs:463-516
bool values_check_style_value(struct lower_cx *cx, const struct ast_attr *a,
                              struct generated_style_id_list rows, const struct types_ty *ty,
                              struct font_use_list fonts, const struct types_scope *scope,
                              const struct types_shapes *shapes, struct lower_error *error) {
    struct expr out = {};
    struct expr_bool_pair ignore_out = {};
    if (slice_is(a->name, "-exact-additional-safe-area"))
        return style_syntax_additional(&a->value, NULL, false, &out, error);
    if (slice_is(a->name, "-exact-safe-area-padding"))
        return style_syntax_safe_area_padding(&a->value, &out, error);
    if (slice_is(a->name, "-exact-safe-area-ignore"))
        return values_safe_area_ignore(&a->value, &ignore_out, error);
    // Bytecode inference can join a missing arm with an unknown inner
    // choice as option<?>. In a style, a missing arm clears the row.
    struct types_ty inferred = {};
    bool has_inferred = false;
    if (ty->kind == TYPES_TY_OPTION && ty->option->kind == TYPES_TY_UNKNOWN
        && (a->value.kind == EXPR_NONE || a->value.kind == EXPR_TERNARY || a->value.kind == EXPR_LET)) {
        struct type_error ignored = {};
        has_inferred = checks_values_style_value(&a->value, scope, shapes, &inferred, &ignored);
    }
    if (has_inferred)
        ty = &inferred;
    // A pin names the design's axes, which the runner resolves (LLP 1121 D5).
    enum style_syntax syntax = style_syntax_row_syntax(rows);
    if (syntax == STYLE_SYNTAX_MODE_PINS)
        return theme_mode_pins(cx, a, error);
    // A length or number token in a row of another kind (LLP 1121 D3).
    struct values_alt_check check = {cx, rows, fonts, scope, shapes, syntax};
    if (!theme_measure_row(cx, a, rows, types_ty_is_string(ty), values_check_alt, &check, error))
        return false;
    // A name the design lacks, or a colour token in another row (LLP 1121 D3).
    struct lower_error refusal = {};
    if (lower_values_style_value(cx, a, rows, ty, fonts, scope, shapes, syntax, &refusal))
        return true;
    struct values_token_check token = {a, &check};
    *error = theme_token_error(cx, a, rows, refusal, values_token_accepts, &token);
    return false;
}

// A substitution can add digits, but cannot remove a decimal point or a unit.
// values.rs:519-540
static bool values_possible_z_index(struct template_part_list parts) {
    struct builder literal = {};
    EACH (part, parts)
        if (part->kind == TEMPLATE_PART_TEXT)
            put(&literal, part->text);
    struct slice text = slice_trim_of(built(&literal), TEXT(" \t\n\f\r"));
    struct slice digits = text;
    if (text.length && (text.at[0] == '+' || text.at[0] == '-'))
        digits = slice_from(text, 1);
    bool all_digits = true;
    for (uint32_t i = 0; i < digits.length; i++)
        if (!is_ascii_digit(digits.at[i])) {
            all_digits = false;
            break;
        }
    if (all_digits)
        return true;
    // A hole can supply any missing letters of the keyword.
    uint32_t next = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        bool found = false;
        while (!found && next < 4) {
            found = values_ascii_lower(text.at[i]) == values_ascii_lower("auto"[next]);
            next++;
        }
        if (!found)
            return false;
    }
    return true;
}

// values.rs:542-548
struct lower_error values_shadow_text(const struct ast_attr *a, struct syntax_span span) {
    return (struct lower_error){TEXT("lower-attr-type"),
                                format("`{}` takes a string, as CSS writes a shadow", a->name), span};
}

static bool values_text_indent_keyword(struct slice v) {
    EACH (word, slice_split_ascii_whitespace(v))
        if (slice_equal_ignore_case(*word, TEXT("hanging"))
            || slice_equal_ignore_case(*word, TEXT("each-line")))
            return true;
    return false;
}

// Whether `v` names a `--exact-*` custom property that the host does not set. The author writes
// `-exact-` names instead.
static bool values_exact_name_refused(struct slice v) {
    for (uint32_t i = 0; i + 8 <= v.length; i++) {
        bool matches = true;
        for (uint32_t k = 0; k < 8 && matches; k++)
            matches = values_ascii_lower(v.at[i + k]) == values_ascii_lower("--exact-"[k]);
        if (!matches)
            continue;
        struct slice suffix = slice_from(v, i + 2);
        uint32_t end = suffix.length;
        for (uint32_t j = 0; j < suffix.length;) {
            uint32_t at = j;
            uint32_t c = next_code_point(suffix, &j);
            if (!(is_alphanumeric(c) || c == '-' || c == '_')) {
                end = at;
                break;
            }
        }
        if (!var_tokens_host_property(slice_to(suffix, end)))
            return true;
    }
    return false;
}

static bool values_is_token(struct lower_cx *cx, const struct ast_attr *a, struct slice v) {
    return theme_measure_named(cx, v).some || (!a->written && metrics_sheet(v).some);
}

// values.rs:550-1011
bool lower_values_style_value(struct lower_cx *cx, const struct ast_attr *a,
                              struct generated_style_id_list rows, const struct types_ty *ty,
                              struct font_use_list fonts, const struct types_scope *scope,
                              const struct types_shapes *shapes, enum style_syntax syntax,
                              struct lower_error *error) {
    switch (syntax) {
    case STYLE_SYNTAX_CONTENT_VISIBILITY:
        if (!containment_check_content_visibility(&a->value, a->name, a->span, error))
            return false;
        break;
    case STYLE_SYNTAX_PORTABLE_KEYWORDS:
        if (!shorthands_portable_literal(&a->value, a->name, error))
            return false;
        break;
    default:
        break;
    }
    if (syntax == STYLE_SYNTAX_SIDES) {
        struct expr_list_option sides = {};
        if (!shorthands_sides(a->name, &a->value, &sides, error))
            return false;
        if (sides.some) {
            for (uint32_t i = 0; i < rows.count && i < sides.value.count; i++) {
                struct ast_attr side = {a->name, sides.value.at[i], a->span, a->written};
                struct generated_style_id_list one = LIST_OF(struct generated_style_id_list, rows.at[i]);
                if (!values_check_style_value(cx, &side, one, ty, fonts, scope, shapes, error))
                    return false;
            }
            return true;
        }
    }
    if (!values_scheme_colour(a, rows, error))
        return false;
    // Validate every authored literal result, including inactive branches.
    // Only the whole expression is type-checked here: match arms bind their
    // own local names, which the type pass resolves in the proper scope.
    struct values_pending_list pending = {};
    struct values_pending current = {&a->value, a->span};
    for (;;) {
        const struct expr *arg = style_syntax_enum_argument(current.value);
        const struct expr *value = arg ? arg : current.value;
        struct syntax_span span = arg ? expr_span(arg) : current.span;
        switch (value->kind) {
        case EXPR_TERNARY:
            PUSH(&pending, (struct values_pending){value->ternary.no, expr_span(value->ternary.no)});
            PUSH(&pending, (struct values_pending){value->ternary.yes, expr_span(value->ternary.yes)});
            break;
        case EXPR_MATCH:
            PUSH(&pending, (struct values_pending){value->match.none, expr_span(value->match.none)});
            PUSH(&pending, (struct values_pending){value->match.some, expr_span(value->match.some)});
            break;
        case EXPR_LET:
            PUSH(&pending, (struct values_pending){value->let.body, expr_span(value->let.body)});
            break;
        // @ref LLP 1095 D3 — a plan's platform colours are its literals:
        // never built from a template, a concatenation or a call. A
        // metric's name is the compiler's alone (LLP 1115.002 D6).
        case EXPR_STR:
            if (!metrics_refuse_authored(a, value, span, error))
                return false;
            break;
        default:
            if (values_builds_platform_color(value))
                return error_err(
                    TEXT("lower-platform-color-literal"),
                    format("`{}`: write `-exact-platform-color(…)` whole, as a string literal (a branch of "
                           "`?:` or `match` may be one); it is never built from a template, a "
                           "concatenation or data, so the platform colours a plan names are fixed when it "
                           "compiles",
                           a->name),
                    span, error);
            break;
        }
        if (value->kind == EXPR_TEMPLATE) {
            if (values_has_row(rows, GENERATED_STYLE_ID_Z_INDEX)
                && !values_possible_z_index(value->template.parts))
                return error_err(TEXT("lower-attr-value"),
                                 TEXT("Write `z-index` as an integer or `auto`, for example `z-index=2`"),
                                 expr_span(value), error);
            // Refuse gradient functions named in a template as in a literal. Otherwise a
            // native host can drop the computed gradient while a browser paints it.
            if (values_has_row(rows, GENERATED_STYLE_ID_BACKGROUND_IMAGE)
                || values_has_row(rows, GENERATED_STYLE_ID_MASK_IMAGE)) {
                struct builder words = {};
                EACH (part, value->template.parts) {
                    if (part->kind == TEMPLATE_PART_TEXT)
                        put(&words, part->text);
                    else
                        put(&words, TEXT(" "));
                }
                struct slice_option why = gradient_refused_function(built(&words));
                if (why.some)
                    return error_err(
                        TEXT("lower-attr-value"),
                        format("`{}=…`: {} — no host but the browser paints it, so the native ones would "
                               "drop it",
                               a->name, why.value),
                        span, error);
            }
        }
        // @ref LLP 1043.000 §3 D1 — keep the full wire vocabulary, narrow authoring.
        if (value->kind == EXPR_STR) {
            struct slice v = value->str.text;
            // @ref LLP 1081 D2 — an old spelling is refused with its new one.
            struct slice_slice_pair_option renamed = style_names_renamed_token(v, rows);
            if (renamed.some)
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}` is spelled `{}`: `{}=\"{}\"`", renamed.value.first,
                                        renamed.value.second, a->name, v),
                                 span, error);
            // @ref LLP 1081 D5 — `--exact-*` names are the web host's own,
            // but for the safe area an author reads (LLP 1123 D9).
            if (values_exact_name_refused(v))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`--exact-*` names are the host's own; write the author's `-exact-` name: "
                           "`{}=\"{}\"`",
                           a->name, v),
                    span, error);
        }
        if (syntax == STYLE_SYNTAX_INTRINSIC_HEIGHT && value->kind != EXPR_TERNARY
            && value->kind != EXPR_MATCH && value->kind != EXPR_LET) {
            if (!containment_check_contain_intrinsic_height_leaf(value, a->name, span, error))
                return false;
            struct values_pending *next = POP(&pending);
            if (!next)
                return true;
            current = *next;
            continue;
        }
        if (value->kind == EXPR_STR) {
            struct slice v = value->str.text;
            // @ref LLP 1043.000 §3 D1 — the schema's `refused` keywords, which
            // the wire keeps and `contract vocab` leaves out.
            for (uint32_t i = 0; i < rows.count; i++) {
                enum generated_style_id row = rows.at[i];
                if (slice_list_has(generated_style_id_refused_enum_names(row), slice_trim(v)))
                    return values_refused_keyword(row, a->name, slice_trim(v), span, error);
            }
            if (values_has_row(rows, GENERATED_STYLE_ID_POSITION_AREA)
                && !slice_list_has(generated_style_id_enum_names(GENERATED_STYLE_ID_POSITION_AREA),
                                   slice_trim(v)))
                return error_err(
                    TEXT("lower-css-position-area"),
                    format("`position-area=\"{}\"`: exact3 places an invoker's popover in a subset of CSS "
                           "`position-area`: {}",
                           v,
                           slice_join(generated_style_id_enum_names(GENERATED_STYLE_ID_POSITION_AREA),
                                      TEXT(", "))),
                    span, error);
            if (values_has_row(rows, GENERATED_STYLE_ID_FLEX_BASIS)
                && slice_in(slice_trim(v), "content", "min-content", "max-content", "fit-content"))
                return error_err(
                    TEXT("lower-flex-basis"),
                    format("CSS flex-basis `{}` requires intrinsic basis sizing; exact3 dimension rows "
                           "represent auto, lengths and percentages, and do not implement that intrinsic "
                           "sizing mode. Use auto for a basis taken from the main-size property",
                           v),
                    span, error);
            if (values_has_row(rows, GENERATED_STYLE_ID_TRANSITION)) {
                struct transitions parsed = {};
                struct parse_error reason = {};
                if (!transitions_parse(v, &parsed, &reason)) {
                    struct slice supported =
                        TEXT("translate, scale, rotate, opacity; color, background-color, border-color (and "
                             "each side), "
                             "-exact-tint-color, box-shadow; SVG fill, stroke, stroke-dashoffset, r, cx, cy, "
                             "x, y, rx, ry, "
                             "d; numeric height on admitted height owners; filter and transform on the web");
                    struct slice why = {};
                    if (reason.kind == PARSE_ERROR_UNKNOWN_PROPERTY) {
                        struct slice_option layout =
                            motion_layout_property_refusal(reason.unknown_property, supported);
                        why = layout.some
                                  ? layout.value
                                  : format(
                                        "`{}` is not a supported transition property: transitions animate {}",
                                        reason.unknown_property, supported);
                    } else {
                        why = format("invalid transition components: {}; supported properties: {}",
                                     parse_error_text(&reason), supported);
                    }
                    return error_err(TEXT("lower-attr-value"), format("`transition=\"{}\"`: {}", v, why),
                                     span, error);
                }
            }
            // @ref LLP 1053 §0 G4 — the rest of CSS's list, refused by name.
            if (values_has_row(rows, GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC)) {
                bool found = false;
                struct slice word = {};
                EACH (w, slice_split_ascii_whitespace(v))
                    if (slice_in(*w, "lining-nums", "oldstyle-nums", "proportional-nums",
                                 "diagonal-fractions", "stacked-fractions", "ordinal", "slashed-zero")) {
                        word = *w;
                        found = true;
                        break;
                    }
                if (found)
                    return error_err(
                        TEXT("lower-attr-value"),
                        format("`font-variant-numeric: {}` is CSS, but exact3 implements only `normal` "
                               "and `tabular-nums`",
                               word),
                        span, error);
            }
            // @ref LLP 1066, LLP 1077 — the kernel's parse says why, by name.
            // A shadow token's name: its values were checked as this row's
            // (`theme::measure_row`), not the name's own text.
            // A metric's name in a sheet the compiler wrote is its platform's value (LLP 1115.002 D6).
            struct slice why = {};
            bool refused = false;
            if (values_has_row(rows, GENERATED_STYLE_ID_BACKGROUND_IMAGE) && !values_is_token(cx, a, v)) {
                struct background_image image = {};
                refused = !background_image_check(v, &image, &why);
            } else if (values_has_row(rows, GENERATED_STYLE_ID_MASK_IMAGE) && !values_is_token(cx, a, v)) {
                struct background_image image = {};
                refused = !background_image_check_mask(v, &image, &why);
            } else if (values_has_row(rows, GENERATED_STYLE_ID_TEXT_SHADOW) && !values_is_token(cx, a, v)) {
                struct text_shadow shadow = {};
                refused = !text_shadow_check(v, &shadow, &why);
            } else if (values_has_row(rows, GENERATED_STYLE_ID_CORNER_SHAPE) && !values_is_token(cx, a, v)) {
                struct corner_shape corner = {};
                refused = !corner_shape_check(v, &corner, &why);
            }
            if (refused) {
                struct role_edit_option hint = edits_role_hint(v, false);
                struct slice suffix = hint.some ? format("; {}", role_edit_clause(&hint.value)) : TEXT("");
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}=\"{}\"`: {}{}", a->name, v, why, suffix), span, error);
            }
            if (values_has_row(rows, GENERATED_STYLE_ID_TEXT_INDENT) && !theme_measure_named(cx, v).some
                && (slice_ends(slice_trim(v), TEXT("%")) || values_text_indent_keyword(v)))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`text-indent=\"{}\"`: exact3 implements a length (a number of pixels, or `rem` "
                           "or `em`; negative hangs the first line); a percentage of the containing block "
                           "and the `hanging` and `each-line` keywords are not implemented. For a hanging "
                           "indent write a negative length with the same `padding-left`",
                           v),
                    span, error);
            // @ref LLP 1093 §1 — each refused by what it would need.
            struct slice_option multicol = values_multicol_value(rows, slice_trim(v));
            if (multicol.some)
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}=\"{}\"`: {}", a->name, v, multicol.value), span, error);
            // @ref LLP 1001 §6: CSS's `text-wrap-style` keywords the hosts lack.
            if (values_has_row(rows, GENERATED_STYLE_ID_TEXT_WRAP_STYLE)
                && slice_in(slice_trim(v), "pretty", "stable"))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`{}=\"{}\"`: exact3 implements `auto` and `balance`; Chrome's `pretty` and "
                           "`stable` line breakers are not implemented on the native hosts. Use `auto` for "
                           "ordinary wrapping",
                           a->name, v),
                    span, error);
            // @ref LLP 1019 D12: WebKit's keywords no native host draws.
            if (values_has_row(rows, GENERATED_STYLE_ID_FONT_SMOOTHING)
                && slice_in(slice_trim(v), "none", "subpixel-antialiased"))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`{}=\"{}\"`: exact3 implements `auto` and `antialiased`; `none` (aliased "
                           "glyphs) and `subpixel-antialiased` are not implemented. `auto` is the "
                           "platform's own smoothing",
                           a->name, v),
                    span, error);
            // @ref LLP 1034 §8: `light` or `dark`. CSS's `normal` means the
            // page's schemes, not the parent's, and `light dark` and `only`
            // ask a browser to choose: none is implemented; leaving the
            // attribute off follows the surrounding scheme.
            if (values_has_row(rows, GENERATED_STYLE_ID_COLOR_SCHEME)
                && !slice_in(slice_trim(v), "light", "dark"))
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`color-scheme=\"{}\"`: exact3 implements `light` and `dark` on a subtree; "
                           "leave it off to follow the surrounding scheme. CSS's `normal`, `light dark` "
                           "and `only` are not implemented. A Theme setting (Auto, Light, Dark) is "
                           "`setScheme(\"system\" | \"light\" | \"dark\")` in the action; `color-scheme` "
                           "fixes a subtree's scheme",
                           v),
                    span, error);
            if (values_has_row(rows, GENERATED_STYLE_ID_SHAPE_MARGIN) && slice_ends(slice_trim(v), TEXT("%")))
                return error_err(
                    TEXT("lower-attr-value"),
                    TEXT("percentage `shape-margin` is not implemented in exact3 v1; use a nonnegative "
                         "length in points/px"),
                    span, error);
        }
        struct f64_option number = values_numeric_literal(value);
        // @ref LLP 1093 D4 — a positive integer, as CSS says.
        if ((values_has_row(rows, GENERATED_STYLE_ID_WIDOWS)
             || values_has_row(rows, GENERATED_STYLE_ID_ORPHANS))
            && number.some && number.value < 1.0)
            return error_err(TEXT("lower-attr-value"), format("`{}` is a positive integer", a->name), span,
                             error);
        if (number.some) {
            struct slice_option why = style_names_press_refusal(rows, number.value, a->name);
            if (why.some)
                return error_err(TEXT("lower-attr-value"), why.value, span, error);
        }
        // @ref LLP 1064 D1 — a shadow is text; a number is no shadow.
        if (values_has_row(rows, GENERATED_STYLE_ID_BOX_SHADOW)
            && (number.some || (value == &a->value && ty->kind == TYPES_TY_NUMBER))) {
            *error = values_shadow_text(a, span);
            return false;
        }
        // The compiler checks every row's grammar (LLP 1053.000 §2).
        struct style_value literal = {};
        bool has_literal = false;
        if (number.some) {
            literal = (struct style_value){.kind = STYLE_VALUE_NUMBER, .number = number.value};
            has_literal = true;
        } else if (value->kind == EXPR_STR) {
            struct slice s = value->str.text;
            // A keyword row's `auto` stays text (as in the runner): an
            // enum's, or one of a row of keyword bits (`-exact-safe-area`).
            // Other codecs retain their existing dimension/keyword handling.
            // A keyword is ASCII case-insensitive, as the runner reads it.
            bool every_row_has_enum = true;
            for (uint32_t i = 0; i < rows.count; i++)
                if (generated_style_id_enum_names(rows.at[i]).count == 0) {
                    every_row_has_enum = false;
                    break;
                }
            struct slice rest = {};
            struct f64_option percent = {};
            if (slice_strip_suffix(s, TEXT("%"), &rest))
                percent = num_css_f64(rest);
            if (slice_equal_ignore_case(slice_trim_of(s, TEXT("\t\n\f\r ")), TEXT("auto"))
                && !every_row_has_enum)
                literal = (struct style_value){.kind = STYLE_VALUE_AUTO};
            else if (percent.some)
                literal = (struct style_value){.kind = STYLE_VALUE_PERCENT, .percent = percent.value};
            else
                literal = (struct style_value){.kind = STYLE_VALUE_TEXT, .text = s};
            has_literal = true;
        } else if (value->kind == EXPR_BOOL) {
            return error_err(TEXT("lower-attr-value"),
                             format("`{}={}` — a style value is a number or a string, not a bool", a->name,
                                    value->bool_.value),
                             span, error);
        }
        if (has_literal) {
            for (uint32_t i = 0; i < rows.count; i++) {
                enum generated_style_id row = rows.at[i];
                // `unset`, or `inherit` on an inherited row: the row is
                // cleared where it binds.
                if (style_value_unsets(&literal, row))
                    continue;
                if (literal.kind == STYLE_VALUE_TEXT
                    && slice_equal_ignore_case(slice_trim(literal.text), TEXT("inherit")))
                    return error_err(
                        TEXT("lower-attr-value"),
                        format("`{}=\"inherit\"`: `{}` does not inherit, and exact3 inherits only the rows "
                               "CSS inherits; write the value",
                               a->name, a->name),
                        span, error);
                struct style_value_error e = {};
                if (style_validation_cache_check(&cx->style_cache, row, &literal, &e))
                    continue;
                struct syntax_span at = span;
                if (slice_is(a->name, "border-width") || slice_is(a->name, "z-index"))
                    at = expr_span(value);
                // @ref LLP 1116.014 D1 — the edit leads when the fix is one.
                struct slice_option edit = edits_value_edit(a->name, value, rows, &e);
                if (edit.some)
                    return error_err(TEXT("lower-attr-value"), edit.value, at, error);
                struct slice hint = {};
                if (value->kind == EXPR_STR) {
                    struct slice t = value->str.text;
                    // A notification haptic reports a task's outcome, which a
                    // press has not had at touch-down.
                    if (rows.count == 1 && rows.at[0] == GENERATED_STYLE_ID_PRESS_HAPTIC
                        && slice_in(t, "success", "warning", "error"))
                        hint = format(
                            "; \"{}\" is an outcome, which a press has not had at touch-down: play it from "
                            "the action that has it, `haptic(\"{}\")`",
                            t, t);
                    else {
                        struct role_edit_option near = edits_role_hint(t, false);
                        if (near.some)
                            hint = format("; {}", role_edit_clause(&near.value));
                    }
                }
                struct slice_option reason = svg_animation_reason(&e, value);
                if (!reason.some)
                    reason = values_named(&e, &literal);
                struct slice why = reason.some ? reason.value : values_describe(&e);
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}={}` is not a valid `{}`: {}{}", a->name,
                                        values_literal_text(value), a->name, why, hint),
                                 at, error);
            }
        } else if (value == &a->value
                   && !(ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_STRING
                        || ty->kind == TYPES_TY_ENUM || ty->kind == TYPES_TY_UNKNOWN))
            return error_err(TEXT("lower-attr-type"),
                             format("`{}` takes a number or a string; this expression is `{}`", a->name,
                                    types_ty_text(ty)),
                             span, error);
        EACH (font, fonts) {
            const struct declared_font *declared = &font->font;
            if (values_has_row(rows, GENERATED_STYLE_ID_FONT_STYLE) && value->kind == EXPR_STR) {
                bool requested = false;
                bool italic = false;
                if (slice_is(value->str.text, "normal"))
                    requested = true;
                else if (slice_is(value->str.text, "italic")) {
                    requested = true;
                    italic = true;
                }
                if (requested) {
                    bool found = false;
                    EACH (face, declared->faces)
                        if (face->second == italic) {
                            found = true;
                            break;
                        }
                    if (!found)
                        return error_err(
                            TEXT("lower-font-face"),
                            format("this family declares no real {} face; v1 never synthesizes one",
                                   italic ? TEXT("italic") : TEXT("normal")),
                            span, error);
                }
            }
            if (values_has_row(rows, GENERATED_STYLE_ID_FONT_WEIGHT) && value->kind == EXPR_NUMBER
                && font->italic.some) {
                double weight = value->number.value;
                bool italic = font->italic.value;
                if (weight >= 600.0) {
                    bool found = false;
                    EACH (face, declared->faces)
                        if (face->second == italic && face->first >= 600) {
                            found = true;
                            break;
                        }
                    if (!found)
                        return error_err(
                            TEXT("lower-font-face"),
                            format("this family has no real {} face for font-weight={}; v1 never "
                                   "synthesizes one",
                                   italic ? TEXT("italic bold") : TEXT("bold"), weight),
                            span, error);
                }
            }
        }
        struct values_pending *next = POP(&pending);
        if (!next)
            break;
        current = *next;
    }
    // A metric in a sheet the compiler wrote is a string that every host
    // reads as its platform's number (LLP 1115.002 D6).
    bool metric = !a->written && metrics_names(&a->value);
    // So is a number token's name, which the runner reads as its number
    // (LLP 1121 D3).
    // A computed string may name one too, when the design has one (D7).
    bool token = theme_names_measures(cx, &a->value);
    if (!token && theme_number_tokens(cx)) {
        token = true;
        for (uint32_t i = 0; i < rows.count; i++)
            if (!theme_admits(THEME_KIND_NUMBER, rows.at[i])) {
                token = false;
                break;
            }
    }
    bool takes_text = false;
    for (uint32_t i = 0; i < rows.count; i++)
        if (style_takes_text(rows.at[i])) {
            takes_text = true;
            break;
        }
    if (!metric && !token && !takes_text) {
        struct syntax_span_option offending =
            values_computed_string_arm(&a->value, scope, shapes, rows, (struct values_bound_list){});
        if (!offending.some && types_ty_is_string(ty) && !values_css_wide_branches(&a->value, rows))
            offending = (struct syntax_span_option){true, expr_span(&a->value)};
        if (offending.some)
            return error_err(
                TEXT("lower-attr-type"),
                format("`{}` takes a number in every branch; this arm is `string`, which a native host "
                       "does not read on this row",
                       a->name),
                offending.value, error);
    }
    return true;
}
