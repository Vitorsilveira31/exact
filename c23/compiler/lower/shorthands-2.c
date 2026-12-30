// contract/lower/src/shorthands.rs
#include "lower.h"

static const enum generated_style_id FONT_LONGHANDS_1[] = {
    GENERATED_STYLE_ID_FONT_STYLE,
    GENERATED_STYLE_ID_FONT_WEIGHT,
    GENERATED_STYLE_ID_FONT_STRETCH,
    GENERATED_STYLE_ID_FONT_SIZE,
    GENERATED_STYLE_ID_LINE_HEIGHT,
    GENERATED_STYLE_ID_FONT_FAMILY,
    GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS,
    GENERATED_STYLE_ID_FONT_OPTICAL_SIZING,
    GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS,
    GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC,
    GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES,
};
static const struct generated_style_id_list FONT_LONGHANDS = {(void *)FONT_LONGHANDS_1, 11, 0};

static struct slice_option shorthands_font_clear(struct slice text);

// shorthands.rs:380-422
bool shorthands_columns(struct slice text, struct syntax_span span, struct expr_x2 *out,
                        struct lower_error *error) {
    struct expr width = {};
    bool has_width = false;
    bool has_count = false;
    uint16_t count = 0;
    uint32_t autos = 0;
    struct slice_list parts = shorthands_words(text);
    EACH (word, parts) {
        struct slice lower = slice_ascii_lower(*word);
        uint16_t n;
        if (slice_is(lower, "auto")) {
            autos++;
        } else if (slice_u16(*word, &n)) {
            if (n == 0 || has_count)
                return error_err(TEXT("lower-css-shorthand"),
                                 TEXT("`columns` takes one positive column count"), span, error);
            count = n;
            has_count = true;
        } else if (!slice_ends(*word, TEXT("%")) && !has_width) {
            struct slice unit = lower;
            slice_strip_suffix(lower, TEXT("px"), &unit);
            struct f64_option css = num_css_f64(unit);
            if (css.some && css.value >= 0.0)
                width = (struct expr){.kind = EXPR_NUMBER, .number = {css.value, span}};
            else
                width = (struct expr){.kind = EXPR_STR, .str = {*word, span}};
            has_width = true;
        } else {
            return error_err(TEXT("lower-css-shorthand"),
                             format("`{}` is not a column width (a length) or count (a positive integer) "
                                    "for `columns`",
                                    *word),
                             span, error);
        }
    }
    if (parts.count == 0 || parts.count > 2 || autos + has_width + has_count != parts.count)
        return error_err(TEXT("lower-css-shorthand"),
                         TEXT("`columns` is `<column-width> || <column-count>`, each `auto` when left out"),
                         span, error);
    if (!has_width)
        width = (struct expr){.kind = EXPR_STR, .str = {TEXT("auto"), span}};
    out->at[0] = width;
    out->at[1] = (struct expr){.kind = EXPR_NUMBER, .number = {(double)count, span}};
    return true;
}

// shorthands.rs:425-450
bool shorthands_columns_longhand(struct slice name, struct slice text, struct syntax_span span,
                                 struct expr *out, struct lower_error *error) {
    struct slice word = slice_ascii_lower(slice_trim(text));
    bool known = false;
    double n = 0;
    if (slice_is(name, "column-count")) {
        uint16_t count = 0;
        if (slice_is(word, "auto")) {
            known = true;
        } else if (slice_u16(word, &count) && count > 0) {
            known = true;
            n = count;
        }
    } else if (slice_is(word, "thin")) {
        known = true;
        n = 1;
    } else if (slice_is(word, "medium")) {
        known = true;
        n = 3;
    } else if (slice_is(word, "thick")) {
        known = true;
        n = 5;
    } else {
        struct slice unit = word;
        slice_strip_suffix(word, TEXT("px"), &unit);
        struct f64_option css = num_css_f64(unit);
        known = css.some && css.value >= 0.0;
        n = css.value;
    }
    if (known) {
        *out = (struct expr){.kind = EXPR_NUMBER, .number = {n, span}};
        return true;
    }
    if (slice_is(name, "column-count"))
        return error_err(TEXT("lower-attr-value"),
                         format("`column-count=\"{}\"`: a positive integer or `auto`", text), span, error);
    return error_err(
        TEXT("lower-attr-value"),
        format("`column-rule-width=\"{}\"`: a length in px, or `thin`, `medium` or `thick`", text), span,
        error);
}

// shorthands.rs:458-482
bool shorthands_font(struct slice text, struct syntax_span span, struct expr_x2 *out,
                     struct lower_error *error) {
    struct slice_option keyword = shorthands_font_clear(text);
    if (keyword.some) {
        out->at[0] = (struct expr){.kind = EXPR_STR, .str = {keyword.value, span}};
        out->at[1] = (struct expr){.kind = EXPR_STR, .str = {keyword.value, span}};
        return true;
    }
    struct u8_option id = relative_text_style(text);
    if (!id.some) {
        struct slice_list names = {};
        EACH (style, TEXT_STYLES) {
            PUSH(&names, format("`-exact-{}`", style->name));
        }
        return error_err(
            TEXT("lower-css-shorthand"),
            format("`font` takes a platform text style ({}, or WebKit's `-apple-system-*` spelling); "
                   "anything else is its longhands, `font-size`, `font-weight`, `font-style`, "
                   "`line-height`",
                   slice_join(names, TEXT(", "))),
            span, error);
    }
    const struct schema_generated_text_style *style = &TEXT_STYLES.at[id.value];
    out->at[0] = (struct expr){.kind = EXPR_STR, .str = {TEXT("normal"), span}};
    out->at[1] = (struct expr){.kind = EXPR_STR, .str = {format("-exact-{}", style->name), span}};
    return true;
}

// shorthands.rs:489-495
// `font="inherit"` (or `unset`, the same on these inherited rows): every longhand the shorthand
// sets or resets takes its parent's value (CSS Fonts 4 §2.8, CSS Cascade 4 §7.3), as the common
// reset's `button { font: inherit }` has a control's text match the text around it. A platform
// control's start stops only rows the author did not write (LLP 1104 D4).
static struct slice_option shorthands_font_clear(struct slice text) {
    struct slice lower = slice_ascii_lower(slice_trim(text));
    if (slice_is(lower, "inherit"))
        return (struct slice_option){true, TEXT("inherit")};
    if (slice_is(lower, "unset"))
        return (struct slice_option){true, TEXT("unset")};
    return (struct slice_option){};
}

// The refusal of a `text-box` or `text-box-edge` value (shorthands.rs:517-586, its `refuse`).
static bool text_box_refuse(struct slice name, struct slice why, struct syntax_span span,
                            struct lower_error *error) {
    return error_err(TEXT("lower-css-shorthand"),
                     format("`{}`: {}; write e.g. `trim-both cap alphabetic`", name, why), span, error);
}

// shorthands.rs:517-586
bool shorthands_text_box(struct slice name, struct slice text, struct syntax_span span, struct slice_x2 *out,
                         struct lower_error *error) {
    struct slice_list split = shorthands_words(text);
    struct slice_list words = {};
    EACH (w, split) {
        PUSH(&words, slice_ascii_lower(*w));
    }
    if (words.count == 0)
        return text_box_refuse(name, TEXT("an empty value"), span, error);
    if (slice_is(name, "text-box") && words.count == 1 && slice_is(words.at[0], "normal")) {
        out->at[0] = TEXT("none");
        out->at[1] = TEXT("auto");
        return true;
    }
    EACH (w, words) {
        if (slice_starts(*w, TEXT("ideographic")))
            return error_err(
                TEXT("lower-css-shorthand"),
                format("`{}`: `{}` edges are not implemented; use text, cap, ex or alphabetic", name, *w),
                span, error);
    }
    struct slice_option trim = {};
    struct slice_list edge = {};
    for (uint32_t i = 0; i < words.count; i++) {
        struct slice w = words.at[i];
        if (slice_is(name, "text-box") && slice_in(w, "none", "trim-start", "trim-end", "trim-both")) {
            // The trim stands before or after the edge's words, never between.
            if (trim.some || (edge.count > 0 && i < words.count - 1))
                return text_box_refuse(name, format("`{}` is out of place", w), span, error);
            trim = (struct slice_option){true, w};
        } else {
            PUSH(&edge, w);
        }
    }
    struct slice edge_text;
    if (edge.count == 0 || (edge.count == 1 && slice_is(edge.at[0], "auto"))) {
        edge_text = TEXT("auto");
    } else if (edge.count == 1 && slice_is(edge.at[0], "text")) {
        edge_text = TEXT("text");
    } else if (edge.count == 2 && slice_in(edge.at[0], "text", "cap", "ex")
               && slice_in(edge.at[1], "text", "alphabetic")) {
        edge_text = slice_is(edge.at[1], "alphabetic") ? format("{}-alphabetic", edge.at[0]) : edge.at[0];
    } else if (edge.count == 1 && slice_in(edge.at[0], "cap", "ex")) {
        return text_box_refuse(name,
                               format("`{}` needs its under edge (`{} text` or `{} alphabetic`)", edge.at[0],
                                      edge.at[0], edge.at[0]),
                               span, error);
    } else {
        return text_box_refuse(name, format("`{}` is not a text-box value here", slice_join(edge, TEXT(" "))),
                               span, error);
    }
    struct slice trim_text;
    if (trim.some)
        trim_text = trim.value;
    else
        trim_text = slice_is(name, "text-box") ? TEXT("trim-both") : TEXT("none");
    out->at[0] = trim_text;
    out->at[1] = edge_text;
    return true;
}

// shorthands.rs:588-616
bool shorthands_decoration(struct slice text, struct syntax_span span, struct slice *out,
                           struct lower_error *error) {
    struct slice_list tokens = shorthands_words(text);
    if (tokens.count == 0)
        return error_err(TEXT("lower-css-shorthand"), TEXT("text-decoration needs a CSS component"), span,
                         error);
    bool none = false;
    bool underline = false;
    bool strike = false;
    EACH (word, tokens) {
        struct slice lower = slice_ascii_lower(*word);
        if (slice_is(lower, "none") && !none && !underline && !strike) {
            none = true;
        } else if (slice_is(lower, "underline") && !underline && !none) {
            underline = true;
        } else if (slice_is(lower, "line-through") && !strike && !none) {
            strike = true;
        } else if (slice_in(lower, "solid", "currentcolor", "auto")) {
            continue;
        } else if (slice_is(lower, "underline-line-through")) {
            return error_err(
                TEXT("lower-css-shorthand"),
                TEXT("`underline-line-through` is spelled `underline line-through`, CSS's two keywords"),
                span, error);
        } else {
            struct role_edit_option role = edits_role_hint(*word, false);
            struct slice hint = role.some ? format("; {}", role_edit_clause(&role.value)) : TEXT("");
            return error_err(
                TEXT("lower-css-shorthand"),
                format("CSS text-decoration component `{}` is not implemented; native text painters "
                       "support underline and line-through with solid currentcolor at the platform's "
                       "default thickness{}",
                       *word, hint),
                span, error);
        }
    }
    if (underline && strike)
        *out = TEXT("underline line-through");
    else if (underline)
        *out = TEXT("underline");
    else if (strike)
        *out = TEXT("line-through");
    else
        *out = TEXT("none");
    return true;
}

// A shorthand's component with its typed code, as the border shorthand checks each one.
struct shorthands_part {
    struct ast_attr attr;
    struct plan_code code;
    struct types_ty ty;
};

// shorthands.rs:619-698
bool lower_lowerer_bind_shorthand(struct lower_lowerer *self, const struct ast_attr *a,
                                  const struct types_scope *scope, uint16_t locals, struct font_use_list font,
                                  struct bindings_row_list *bindings, struct lower_error *error) {
    const struct expr *input = style_syntax_style_input(&a->value);
    if (slice_is(a->name, "font") && input->kind == EXPR_STR) {
        struct slice_option keyword = shorthands_font_clear(input->str.text);
        if (keyword.some) {
            struct ast_attr clear = *a;
            clear.value = (struct expr){.kind = EXPR_STR, .str = {keyword.value, input->str.span}};
            struct plan_code_types_ty_pair typed;
            TRY(lower_lowerer_typed_code(self, &clear.value, scope, locals, &typed, error));
            TRY(lower_lowerer_check_style(self, &clear, FONT_LONGHANDS, &typed.second, font, scope, error));
            EACH (row, FONT_LONGHANDS) {
                PUSH(bindings, lower_style_row(*row, typed.first, a->written));
            }
            return true;
        }
    }
    // Type tokens write only their longhands (stage 6 C).
    bool type_tokens = false;
    if (slice_is(a->name, "font")) {
        TRY(lower_lowerer_type_font(self, a, scope, locals, font, bindings, &type_tokens, error));
    }
    if (type_tokens)
        return true;
    if (slice_in(a->name, "border", "border-top", "border-right", "border-bottom", "border-left",
                 "column-rule", "outline")
        && input->kind == EXPR_STR) {
        struct expr_x3 parts;
        TRY(shorthands_border(a->name, input->str.text, input->str.span, &parts, error));
        struct shorthands_part compiled[3] = {};
        for (uint32_t i = 0; i < 3; i++) {
            compiled[i].attr = (struct ast_attr){
                .name = a->name, .value = parts.at[i], .span = a->span, .written = a->written};
            struct plan_code_types_ty_pair typed;
            TRY(lower_lowerer_typed_code(self, &compiled[i].attr.value, scope, locals, &typed, error));
            compiled[i].code = typed.first;
            compiled[i].ty = typed.second;
        }
        struct generated_style_id_list border_rows = shorthands_rows(a->name);
        for (uint32_t index = 0; index < border_rows.count; index++) {
            enum generated_style_id row = border_rows.at[index];
            struct shorthands_part *part = &compiled[index % 3];
            struct generated_style_id_list one = {&row, 1, 0};
            TRY(lower_lowerer_check_style(self, &part->attr, one, &part->ty, font, scope, error));
            PUSH(bindings, lower_style_row(row, part->code, a->written));
        }
        return true;
    }
    struct generated_style_id_list rows_list = shorthands_rows(a->name);
    for (uint32_t index = 0; index < rows_list.count; index++) {
        enum generated_style_id row = rows_list.at[index];
        struct expr value = {};
        TRY(shorthands_component(&a->value, a->name, index, &value, error));
        struct ast_attr component = {.name = a->name, .value = value, .span = a->span, .written = a->written};
        struct plan_code_types_ty_pair typed;
        TRY(lower_lowerer_typed_code(self, &component.value, scope, locals, &typed, error));
        struct generated_style_id_list one = {&row, 1, 0};
        TRY(lower_lowerer_check_style(self, &component, one, &typed.second, font, scope, error));
        PUSH(bindings, lower_style_row(row, typed.first, a->written));
    }
    if (slice_is(a->name, "font")) {
        struct plan_value marked_value = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
        struct plan_code marked = plan_builder_constant(&self->b, &marked_value);
        PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_FONT_SHORTHAND, marked, IMPLIED));
    }
    return true;
}
