// contract/lower/src/atoms/style.rs
#include "../lower.h"

static const struct slice ATOM_STATES_1[] = {TEXT("hover"), TEXT("checked")};
static const struct slice_list ATOM_STATES = {(void *)ATOM_STATES_1, 2, 0};

static const enum generated_style_id BORDER_COLORS_1[] = {
    GENERATED_STYLE_ID_BORDER_COLOR_TOP,
    GENERATED_STYLE_ID_BORDER_COLOR_RIGHT,
    GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM,
    GENERATED_STYLE_ID_BORDER_COLOR_LEFT,
};
static const enum generated_style_id BORDER_RADII_1[] = {
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT,
};

static struct f64_option style_line_width(struct slice word);
static struct slice_option style_px_or_em(struct slice text);
static bool style_measured(struct slice name, const struct ast_attr *row, struct slice state,
                           struct slice what, struct lower_error *error);
static bool style_colour(struct lower_lowerer *self, const struct ast_attr *row,
                         struct generated_style_id_list ids, struct slice text, struct lower_error *error);
static void style_push(struct json_list *rows, enum generated_style_id id, struct json value);
static bool style_shorthand(struct slice name, const struct ast_attr *row, struct slice text,
                            struct slice example, struct f64_option *width, struct bool_option *solid,
                            struct slice_option *ink, struct lower_error *error);

// style.rs:25-32
// CSS's `thin`, `medium` and `thick`, in px (CSS Backgrounds 3 §3.3).
static struct f64_option style_line_width(struct slice word) {
    if (slice_is(word, "thin"))
        return (struct f64_option){true, 1.0};
    if (slice_is(word, "medium"))
        return (struct f64_option){true, 3.0};
    if (slice_is(word, "thick"))
        return (struct f64_option){true, 5.0};
    return style_px(word);
}

// style.rs:35-44
struct f64_option style_px(struct slice text) {
    text = slice_trim(text);
    if (slice_is(text, "0"))
        return (struct f64_option){true, 0.0};
    struct slice number;
    if (!slice_strip_suffix(text, TEXT("px"), &number))
        return (struct f64_option){};
    double n;
    if (!slice_f64(number, &n) || !isfinite(n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// style.rs:47-57
// A length of 0 or more in px or em (`em` the label's size), as the row writes it.
static struct slice_option style_px_or_em(struct slice text) {
    struct slice number;
    double em = 0.0;
    bool has_em =
        slice_strip_suffix(text, TEXT("em"), &number) && slice_f64(number, &em) && isfinite(em) && em >= 0.0;
    struct f64_option px = style_px(text);
    if (px.some && px.value >= 0.0)
        return (struct slice_option){true, format("{}px", px.value)};
    if (has_em)
        return (struct slice_option){true, format("{}em", em)};
    return (struct slice_option){};
}

// style.rs:61-81
struct slice_list style_words(struct slice text) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    bool open = false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (c == '(')
            depth++;
        else if (c == ')')
            depth = depth ? depth - 1 : 0;
        else if (is_whitespace(c) && depth == 0) {
            if (open) {
                PUSH(&out, slice_range(text, start, at));
            }
            open = false;
            continue;
        }
        if (!open) {
            open = true;
            start = at;
        }
    }
    if (open) {
        PUSH(&out, slice_from(text, start));
    }
    return out;
}

// style.rs:83-89
bool style_refuse(struct slice name, const struct ast_attr *attr, struct slice why,
                  struct lower_error *error) {
    return error_err(TEXT("lower-atom-style"), format("`atom {}`'s `{}` {}", name, attr->name, why),
                     attr->span, error);
}

// style.rs:92-98
struct json_list *atom_style_rows(struct atom_style *self, struct slice state) {
    EACH (pair, self->paint)
        if (slice_equal(pair->first, state))
            return &pair->second;
    PUSH(&self->paint, ((struct slice_json_list_pair){state, {}}));
    return &LAST(self->paint)->second;
}

// style.rs:104-132
bool atom_style_finish(const struct atom_style *self, struct slice name, struct json *row,
                       struct lower_error *error) {
    if (self->padding.some)
        json_set(row, TEXT("padding"), json_text(self->padding.value));
    if (self->icon_size.some)
        json_set(row, TEXT("iconSize"), json_text(self->icon_size.value));
    if (self->gap.some)
        json_set(row, TEXT("gap"), json_text(self->gap.value));
    if (self->border_style.some && self->border_style.value.first) {
        double width = self->border_width.some ? self->border_width.value.first : 3.0;
        json_set(row, TEXT("border"), json_f64(width));
    } else if (!self->border_style.some && self->border_width.some && self->border_width.value.first > 0.0) {
        return error_err(TEXT("lower-atom-style"),
                         format("`atom {}` has a border width and no style: a border draws only with "
                                "`border-style=\"solid\"` (CSS's initial `none` draws none), or write "
                                "`border=\"{}px solid <colour>\"`",
                                name, self->border_width.value.first),
                         self->border_width.value.second, error);
    }
    return true;
}

// style.rs:136-344 helpers: the closures of the function, as functions
static bool style_measured(struct slice name, const struct ast_attr *row, struct slice state,
                           struct slice what, struct lower_error *error) {
    if (!state.length)
        return true;
    return style_refuse(
        name, row,
        format("is {}, which moves the text; it belongs on the atom's own line, and `:{}` takes "
               "paint: `color`, `background-color`, `border-color`, `border-radius`, `outline`, "
               "`outline-offset` and `text-decoration-line`",
               what, state),
        error);
}

static bool style_colour(struct lower_lowerer *self, const struct ast_attr *row,
                         struct generated_style_id_list ids, struct slice text, struct lower_error *error) {
    struct ast_attr probe = ast_attr_clone(row);
    probe.value = (struct expr){EXPR_STR, .str = {text, row->span}};
    struct types_ty string_ty = {.kind = TYPES_TY_STRING};
    struct types_scope scope = types_scope_default();
    return lower_lowerer_check_style(self, &probe, ids, &string_ty, (struct font_use_list){}, &scope, error);
}

static void style_push(struct json_list *rows, enum generated_style_id id, struct json value) {
    PUSH(rows, JSON_LIST(json_u64((uint16_t)id), value));
}

// The words of a `border` or `outline` shorthand: at most one width, one `solid` or `none`, one colour.
static bool style_shorthand(struct slice name, const struct ast_attr *row, struct slice text,
                            struct slice example, struct f64_option *width, struct bool_option *solid,
                            struct slice_option *ink, struct lower_error *error) {
    struct slice_list words = style_words(text);
    EACH (word, words) {
        struct f64_option line = style_line_width(*word);
        if ((slice_is(*word, "solid") || slice_is(*word, "none")) && !solid->some)
            *solid = (struct bool_option){true, slice_is(*word, "solid")};
        else if (!width->some && line.some)
            *width = line;
        else if (!ink->some)
            *ink = (struct slice_option){true, *word};
        else
            return style_refuse(
                name, row,
                format("takes a width, `solid` and a colour ({}), or `none`; \"{}\" is not that", example,
                       text),
                error);
    }
    return true;
}

// style.rs:137-344
bool lower_lowerer_atom_style_row(struct lower_lowerer *self, struct slice name, const struct ast_attr *attr,
                                  struct atom_style *style, struct lower_error *error) {
    struct slice state = {};
    struct slice property = attr->name;
    struct slice_slice_pair_option split = state_of(attr->name);
    if (split.some) {
        if (!slice_list_has(ATOM_STATES, split.value.first))
            return error_err(
                TEXT("lower-atom-style"),
                format("`atom {}` takes the `:hover` and `:checked` states (the pointer over it, the "
                       "selection exactly it); `:{}` is not one",
                       name, split.value.first),
                attr->span, error);
        state = split.value.first;
        property = split.value.second;
    }
    struct ast_attr row = ast_attr_clone(attr);
    row.name = property;
    if (attr->value.kind != EXPR_STR)
        return style_refuse(name, &row, TEXT("takes a literal string"), error);
    struct slice text = slice_trim(attr->value.str.text);

    if (slice_is(property, "color") || slice_is(property, "background-color")) {
        enum generated_style_id id =
            slice_is(property, "color") ? GENERATED_STYLE_ID_TEXT_COLOR : GENERATED_STYLE_ID_BACKGROUND_COLOR;
        if (!style_colour(self, &row, LIST_OF(struct generated_style_id_list, id), text, error))
            return false;
        style_push(atom_style_rows(style, state), id, json_text(text));
    } else if (slice_is(property, "border-color")) {
        struct generated_style_id_list ids = LIST_AT(struct generated_style_id_list, BORDER_COLORS_1);
        if (!style_colour(self, &row, ids, text, error))
            return false;
        struct json_list *rows = atom_style_rows(style, state);
        EACH (id, ids)
            style_push(rows, *id, json_text(text));
    } else if (slice_is(property, "border-radius")) {
        struct f64_option r = style_px(text);
        if (!r.some || !(r.value >= 0.0))
            return style_refuse(
                name, &row, TEXT("takes one length in px, every corner the same (`border-radius=\"4px\"`)"),
                error);
        struct slice value = format("{}px", r.value);
        struct generated_style_id_list ids = LIST_AT(struct generated_style_id_list, BORDER_RADII_1);
        struct json_list *rows = atom_style_rows(style, state);
        EACH (id, ids)
            style_push(rows, *id, json_text(value));
    } else if (slice_is(property, "text-decoration-line")) {
        if (!(slice_is(text, "underline") || slice_is(text, "none")))
            return style_refuse(name, &row, TEXT("takes `underline` or `none`: the label's underline"),
                                error);
        style_push(atom_style_rows(style, state), GENERATED_STYLE_ID_TEXT_DECORATION_LINE, json_text(text));
    } else if (slice_is(property, "outline")) {
        struct f64_option width = {};
        struct bool_option solid = {};
        struct slice_option ink = {};
        if (!style_shorthand(name, &row, text, TEXT("`outline=\"2px solid #2563eb\"`"), &width, &solid, &ink,
                             error))
            return false;
        struct json_list *rows = atom_style_rows(style, state);
        if (solid.some && solid.value) {
            double w = width.some ? width.value : 3.0;
            if (w < 0.0)
                return style_refuse(name, &row, TEXT("takes a width of 0 or more"), error);
            if (ink.some) {
                if (!style_colour(self, &row,
                                  LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_OUTLINE_COLOR),
                                  ink.value, error))
                    return false;
                style_push(rows, GENERATED_STYLE_ID_OUTLINE_COLOR, json_text(ink.value));
            }
            style_push(rows, GENERATED_STYLE_ID_OUTLINE_WIDTH, json_f64(w));
        } else if (solid.some && !width.some && !ink.some) {
            style_push(rows, GENERATED_STYLE_ID_OUTLINE_WIDTH, json_f64(0.0));
        } else {
            return style_refuse(name, &row,
                                TEXT("draws only with `solid` (CSS's initial `outline-style` is `none`): "
                                     "`outline=\"2px solid #2563eb\"`, or `none`"),
                                error);
        }
    } else if (slice_is(property, "outline-offset")) {
        struct f64_option offset = style_px(text);
        if (!offset.some)
            return style_refuse(
                name, &row,
                TEXT("takes one length in px, negative inside the pill (`outline-offset=\"-2px\"`)"), error);
        style_push(atom_style_rows(style, state), GENERATED_STYLE_ID_OUTLINE_OFFSET, json_f64(offset.value));
    } else if (slice_is(property, "outline-width") || slice_is(property, "outline-color")
               || slice_is(property, "outline-style")) {
        return style_refuse(name, &row, TEXT("is written through `outline`: `outline=\"2px solid #2563eb\"`"),
                            error);
    } else if (slice_is(property, "padding-inline")) {
        if (!style_measured(name, &row, state, TEXT("padding"), error))
            return false;
        struct slice_option padding = style_px_or_em(text);
        if (!padding.some)
            return style_refuse(
                name, &row,
                TEXT("takes one length in px or em, both sides the same (`padding-inline=\"0\"`)"), error);
        style->padding = padding;
    } else if (slice_is(property, "-exact-icon-size")) {
        if (!style_measured(name, &row, state, TEXT("its icon's size"), error))
            return false;
        struct slice_option size = style_px_or_em(text);
        if (!size.some)
            return style_refuse(
                name, &row,
                TEXT("takes one length in px or em, the icon's side (`-exact-icon-size=\"1em\"`)"), error);
        style->icon_size = size;
    } else if (slice_is(property, "gap")) {
        if (!style_measured(name, &row, state, TEXT("the gap after its icon"), error))
            return false;
        struct slice_option gap = style_px_or_em(text);
        if (!gap.some)
            return style_refuse(name, &row,
                                TEXT("takes one length in px or em, the space between its icon and its label "
                                     "(`gap=\"0.2em\"`)"),
                                error);
        style->gap = gap;
    } else if (slice_is(property, "border-width")) {
        if (!style_measured(name, &row, state, TEXT("a border's width"), error))
            return false;
        struct f64_option width = style_line_width(text);
        if (!width.some || !(width.value >= 0.0))
            return style_refuse(name, &row, TEXT("takes one width in px, every side the same"), error);
        style->border_width = (struct f64_syntax_span_pair_option){true, {width.value, attr->span}};
    } else if (slice_is(property, "border-style")) {
        if (!style_measured(name, &row, state, TEXT("a border's style"), error))
            return false;
        if (!(slice_is(text, "solid") || slice_is(text, "none")))
            return style_refuse(name, &row, TEXT("takes `solid` or `none`"), error);
        style->border_style =
            (struct bool_syntax_span_pair_option){true, {slice_is(text, "solid"), attr->span}};
    } else if (slice_is(property, "border")) {
        if (!style_measured(name, &row, state, TEXT("a border"), error))
            return false;
        struct f64_option width = {};
        struct bool_option solid = {};
        struct slice_option ink = {};
        if (!style_shorthand(name, &row, text, TEXT("`border=\"1px solid #d4d4d8\"`"), &width, &solid, &ink,
                             error))
            return false;
        if (!solid.some && (width.some || ink.some))
            return style_refuse(
                name, &row, TEXT("draws only with `solid` (CSS's initial `border-style` is `none`)"), error);
        style->border_style =
            (struct bool_syntax_span_pair_option){true, {solid.some && solid.value, attr->span}};
        style->border_width = width.some
                                  ? (struct f64_syntax_span_pair_option){true, {width.value, attr->span}}
                                  : (struct f64_syntax_span_pair_option){};
        if (ink.some) {
            struct generated_style_id_list ids = LIST_AT(struct generated_style_id_list, BORDER_COLORS_1);
            if (!style_colour(self, &row, ids, ink.value, error))
                return false;
            struct json_list *rows = atom_style_rows(style, state);
            EACH (id, ids)
                style_push(rows, *id, json_text(ink.value));
        }
    } else {
        return style_refuse(
            name, &row,
            TEXT("is not an atom's: an atom takes one form (`link=\"scheme:\"`, `link=\"relative\"` or "
                 "`prefix=\"@\"`), an optional `role` (`button`, `link` or `none`), `color`, "
                 "`background-color`, `padding-inline`, `-exact-icon-size`, `gap`, `border`, "
                 "`border-radius`, `outline`, `outline-offset` and `text-decoration-line`, and the "
                 "`:hover` and `:checked` states; its height and font are its line's"),
            error);
    }
    return true;
}
