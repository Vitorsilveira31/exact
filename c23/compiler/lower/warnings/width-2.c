// contract/lower/src/warnings/width.rs
#include "../lower.h"

#define PHONE_WIDTH 320.0

// A fixed bound and the attribute that states it.
struct width_bound {
    double value;
    const struct ast_attr *attr;
};

// The grow and basis that `flex_keeps_width` reads, as the rows are folded in.
struct width_flex_state {
    struct f64_option grow;
    struct bool_option auto_basis;
};

static struct bool_option width_scaling_font(const struct ast_attr *attr, struct bool_option inherited,
                                             struct bool_option em, struct bool_option default_);
static struct f64_option width_fixed_bound(const struct expr *value, const struct ast_attr *font);
static bool width_known_display(struct attr_slice rows);
static bool width_flex_keeps_width(struct attr_slice rows);
static const struct ast_attr *width_proven_width(struct attr_slice rows, const struct ast_attr *font,
                                                 struct bool_option horizontal_flex);
static bool width_element_scales(
    const struct ast_node *node, struct bool_option inherited, struct text_context context,
    const struct width_style_index *styles,
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
    struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out);

// width.rs:467-503
// `inherit` and `unset` use the CSS parent even where `em` uses a native control font. An unknown
// font is not evidence for a warning.
static struct bool_option width_scaling_font(const struct ast_attr *attr, struct bool_option inherited,
                                             struct bool_option em, struct bool_option default_) {
    if (!attr)
        return default_;
    struct expr component;
    const struct expr *value = &attr->value;
    if (slice_is(attr->name, "font")) {
        struct lower_error error;
        if (!shorthands_component(&attr->value, TEXT("font"), 1, &component, &error))
            return (struct bool_option){};
        value = &component;
    }
    if (value->kind == EXPR_NUMBER)
        return (struct bool_option){true, false};
    if (value->kind != EXPR_STR)
        return (struct bool_option){};
    struct slice s = value->str.text;
    if (style_value_text_unsets(s, GENERATED_STYLE_ID_FONT_SIZE))
        return inherited;
    if (width_absolute_length(value).some)
        return (struct bool_option){true, false};
    struct relative_unit_f32_pair_option parsed = relative_parse(s);
    if (!parsed.some)
        return (struct bool_option){};
    if (parsed.value.second == 0.0f)
        return (struct bool_option){true, false};
    switch (parsed.value.first.kind) {
    case RELATIVE_UNIT_REM:
    case RELATIVE_UNIT_TEXT_STYLE:
    case RELATIVE_UNIT_RAMP:
        return (struct bool_option){true, true};
    case RELATIVE_UNIT_EM:
        return em;
    default:
        return (struct bool_option){};
    }
}

// width.rs:507-533
struct f64_option width_absolute_length(const struct expr *value) {
    if (value->kind == EXPR_NUMBER) {
        if (isfinite(value->number.value))
            return (struct f64_option){true, value->number.value};
        return (struct f64_option){};
    }
    if (value->kind != EXPR_STR)
        return (struct f64_option){};
    struct slice token = slice_trim_of(value->str.text, TEXT(" \t\n\r\x0c"));
    struct slice number;
    if (slice_strip_suffix(token, TEXT("px"), &number) || slice_strip_suffix(token, TEXT("PX"), &number)) {
        struct f64_option css = num_css_f64(number);
        if (css.some)
            return (struct f64_option){true, calc_narrow(css.value)};
    }
    if (slice_strip_suffix(token, TEXT("%"), &number) && num_is_css_number(number))
        return (struct f64_option){};
    struct dimension_option calc = dimension_parse_calc(format("calc({})", value->str.text));
    if (calc.some && calc.value.kind == DIMENSION_POINTS && isfinite(calc.value.points))
        return (struct f64_option){true, calc.value.points};
    return (struct f64_option){};
}

// width.rs:536-555
// Relative bounds are only fixed when their basis is an authored absolute font.
static struct f64_option width_fixed_bound(const struct expr *value, const struct ast_attr *font) {
    struct f64_option absolute = width_absolute_length(value);
    if (absolute.some)
        return absolute;
    if (value->kind != EXPR_STR)
        return (struct f64_option){};
    struct relative_unit_f32_pair_option parsed = relative_parse(value->str.text);
    if (!parsed.some)
        return (struct f64_option){};
    if (parsed.value.second == 0.0f)
        return (struct f64_option){true, 0.0};
    if (parsed.value.first.kind != RELATIVE_UNIT_EM || !font)
        return (struct f64_option){};
    struct expr component;
    const struct expr *size = &font->value;
    if (slice_is(font->name, "font")) {
        struct lower_error error;
        if (!shorthands_component(&font->value, TEXT("font"), 1, &component, &error))
            return (struct f64_option){};
        size = &component;
    }
    struct f64_option px = width_absolute_length(size);
    if (!px.some)
        return (struct f64_option){};
    return (struct f64_option){true, (double)parsed.value.second * px.value};
}

// width.rs:558-563
bool width_literal_word(const struct ast_attr *attr, struct slice_list words) {
    if (attr->value.kind != EXPR_STR)
        return false;
    struct slice trimmed = slice_trim(attr->value.str.text);
    EACH (word, words) {
        if (slice_equal_ignore_case(trimmed, *word))
            return true;
    }
    return false;
}

// width.rs:566-569
bool width_in_flow(struct attr_slice rows) {
    const struct ast_attr *position = attr_slice_last(rows, TEXT("position"));
    return !position
           || width_literal_word(position, LIST_OF(struct slice_list, TEXT("static"), TEXT("relative"),
                                                   TEXT("sticky"), TEXT("initial"), TEXT("unset")));
}

// width.rs:571-574
static bool width_known_display(struct attr_slice rows) {
    const struct ast_attr *display = attr_slice_last(rows, TEXT("display"));
    return !display
           || width_literal_word(display, LIST_OF(struct slice_list, TEXT("block"), TEXT("flex"),
                                                  TEXT("grid"), TEXT("initial"), TEXT("unset")));
}

// The text of the last row called `name`, else the tag default for `id`, else `initial`. False when
// that row is not a literal text, which proves nothing.
static bool width_word(struct ast_attr_list rows, struct generated_style_id_slice_pair_list defaults,
                       struct slice name, enum generated_style_id id, struct slice initial,
                       struct slice *out) {
    const struct ast_attr *found = nullptr;
    EACH_BACK (attr, rows) {
        if (slice_equal(attr->name, name)) {
            found = attr;
            break;
        }
    }
    if (!found) {
        EACH (pair, defaults) {
            if (pair->first == id) {
                *out = pair->second;
                return true;
            }
        }
        *out = initial;
        return true;
    }
    if (found->value.kind != EXPR_STR)
        return false;
    *out = slice_trim(found->value.str.text);
    return true;
}

// width.rs:578-620
struct bool_option width_horizontal_flex(struct generated_style_id_slice_pair_list defaults,
                                         struct ast_attr_list rows) {
    struct slice display;
    if (!width_word(rows, defaults, TEXT("display"), GENERATED_STYLE_ID_DISPLAY, TEXT("block"), &display))
        return (struct bool_option){};
    if (slice_equal_ignore_case(display, TEXT("block")) || slice_equal_ignore_case(display, TEXT("grid"))
        || slice_equal_ignore_case(display, TEXT("initial"))
        || slice_equal_ignore_case(display, TEXT("unset")))
        return (struct bool_option){true, false};
    if (slice_equal_ignore_case(display, TEXT("flex"))) {
        struct slice dir;
        if (!width_word(rows, defaults, TEXT("flex-direction"), GENERATED_STYLE_ID_FLEX_DIRECTION,
                        TEXT("row"), &dir))
            return (struct bool_option){};
        if (slice_equal_ignore_case(dir, TEXT("row")) || slice_equal_ignore_case(dir, TEXT("row-reverse"))
            || slice_equal_ignore_case(dir, TEXT("initial")) || slice_equal_ignore_case(dir, TEXT("unset")))
            return (struct bool_option){true, true};
        if (slice_equal_ignore_case(dir, TEXT("column"))
            || slice_equal_ignore_case(dir, TEXT("column-reverse")))
            return (struct bool_option){true, false};
    }
    return (struct bool_option){};
}

// Folds one row into the grow and basis of `flex_keeps_width`.
static void width_flex_visit(void *context, const struct ast_attr *attr) {
    struct width_flex_state *state = context;
    if (slice_is(attr->name, "flex")) {
        struct f64_f64_slice_triple_option longhands = values_flex_longhands(&attr->value);
        if (longhands.some) {
            state->grow = (struct f64_option){true, longhands.value.first};
            state->auto_basis = (struct bool_option){
                true, slice_equal_ignore_case(slice_trim(longhands.value.third), TEXT("auto"))};
        } else {
            state->grow = (struct f64_option){};
            state->auto_basis = (struct bool_option){};
        }
    } else if (slice_is(attr->name, "flex-grow")) {
        if (width_literal_word(attr, LIST_OF(struct slice_list, TEXT("initial"), TEXT("unset"))))
            state->grow = (struct f64_option){true, 0.0};
        else
            state->grow = values_numeric_literal(&attr->value);
    } else if (slice_is(attr->name, "flex-basis")) {
        state->auto_basis =
            (struct bool_option){true, width_literal_word(attr, LIST_OF(struct slice_list, TEXT("auto"),
                                                                        TEXT("initial"), TEXT("unset")))};
    }
}

// A row item can shrink from its width, but cannot grow past it with a zero grow and auto basis.
// Shorthands replace both earlier longhands.
static bool width_flex_keeps_width(struct attr_slice rows) {
    struct width_flex_state state = {{true, 0.0}, {true, true}};
    attr_slice_for_each(rows, width_flex_visit, &state);
    return state.grow.some && state.grow.value == 0.0 && state.auto_basis.some && state.auto_basis.value;
}

// Whether the row `name` holds a finite, non-negative length that the author wrote.
static bool width_fixed(struct attr_slice rows, const struct ast_attr *font, struct slice name,
                        struct width_bound *out) {
    const struct ast_attr *attr = attr_slice_last(rows, name);
    if (!attr)
        return false;
    struct f64_option n = width_fixed_bound(&attr->value, font);
    if (!n.some || !isfinite(n.value) || n.value < 0.0 || !attr->written)
        return false;
    *out = (struct width_bound){n.value, attr};
    return true;
}

// Prove a fixed ceiling, not an exact used width. CSS 2.2 §10.4 applies max-width before
// min-width, so an unknown minimum can lift either cap.
// https://www.w3.org/TR/CSS22/visudet.html#min-max-widths
static const struct ast_attr *width_proven_width(struct attr_slice rows, const struct ast_attr *font,
                                                 struct bool_option horizontal_flex) {
    const struct ast_attr *position = attr_slice_last(rows, TEXT("position"));
    bool absolute = position && width_literal_word(position, LIST_OF(struct slice_list, TEXT("absolute")));
    if (!width_known_display(rows) || !(width_in_flow(rows) || absolute))
        return nullptr;
    struct width_bound width;
    bool has_width =
        (absolute || (horizontal_flex.some && !horizontal_flex.value) || width_flex_keeps_width(rows))
        && width_fixed(rows, font, TEXT("width"), &width);
    struct width_bound maximum;
    bool has_max = width_fixed(rows, font, TEXT("max-width"), &maximum);
    struct width_bound ceiling;
    if (has_width && has_max)
        ceiling = maximum.value < width.value ? maximum : width;
    else if (has_width)
        ceiling = width;
    else if (has_max)
        ceiling = maximum;
    else
        return nullptr;
    // The automatic minimum cannot exceed a definite maximum or preferred width.
    const struct ast_attr *minimum = attr_slice_last(rows, TEXT("min-width"));
    if (minimum && !width_literal_word(minimum, LIST_OF(struct slice_list, TEXT("auto")))
        && !(minimum->value.kind == EXPR_STR
             && style_value_text_unsets(minimum->value.str.text, GENERATED_STYLE_ID_MIN_WIDTH))) {
        struct f64_option n = width_fixed_bound(&minimum->value, font);
        if (!n.some)
            return nullptr;
        if (n.value > ceiling.value)
            ceiling = (struct width_bound){n.value, minimum};
    }
    // A box one pixel wide holds text for a screen reader alone.
    if (ceiling.value > 1.0 && ceiling.value < PHONE_WIDTH && ceiling.attr->written)
        return ceiling.attr;
    return nullptr;
}

// Whether a row sets the font: `font` or `font-size`.
static bool width_font_row(void *, const struct ast_attr *attr) {
    return slice_in(attr->name, "font", "font-size");
}

// Whether an element and its subtree hold text whose font scales. An element that the walk skips
// contributes nothing.
static bool width_element_scales(
    const struct ast_node *node, struct bool_option inherited, struct text_context context,
    const struct width_style_index *styles,
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
    struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out) {
    const struct slice tag = node->element.tag;
    const struct ast_attr_list attrs = node->element.attrs;
    bool svg = context.svg || slice_is(tag, "svg");
    if (svg && slice_in(tag, "defs", "symbol", "clipPath", "mask", "pattern", "marker"))
        return false;
    struct resolved_attrs_option resolved = width_resolve_attrs(attrs, styles);
    bool known_class = resolved.some;
    struct ast_attr_ref_list fallback = {};
    struct attr_slice all;
    if (resolved.some) {
        all = resolved.value.kind == RESOLVED_ATTRS_PLAIN
                  ? (struct attr_slice){.kind = ATTR_SLICE_DIRECT, .direct = resolved.value.plain}
                  : (struct attr_slice){.kind = ATTR_SLICE_REFS, .refs = resolved.value.merged};
    } else {
        EACH (attr, attrs) {
            if (!slice_is(attr->name, "class"))
                PUSH(&fallback, attr);
        }
        all = (struct attr_slice){.kind = ATTR_SLICE_REFS, .refs = fallback};
    }
    const struct lower_text_styles_text_style_option *effective =
        syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map_get(
            lowered, (struct syntax_span_u32_slice_triple){node->element.span, node->element.instance, tag});
    struct attr_slice layout = all;
    if (effective && effective->some)
        layout = (struct attr_slice){.kind = ATTR_SLICE_DIRECT, .direct = effective->value.layout};
    const struct ast_attr *display = attr_slice_last(layout, TEXT("display"));
    if ((effective && !effective->some)
        || (display && width_literal_word(display, LIST_OF(struct slice_list, TEXT("none")))))
        return false;
    const struct ast_attr *role = attr_slice_last(all, TEXT("role"));
    bool heading = slice_is(tag, "text") && role && role->value.kind == EXPR_STR
                   && slice_is(role->value.str.text, "heading");
    bool field = slice_in(tag, "input", "textarea") && !controls_input_control(tag, attrs).some;
    struct bool_option base = inherited;
    if ((slice_is(tag, "button") || field) && !context.web_only) {
        struct bool_option native =
            effective && effective->some ? effective->value.native : (struct bool_option){};
        base = (struct bool_option){};
        if (native.some && known_class) {
            if (native.value)
                base = (struct bool_option){true, true};
            else
                base = inherited;
        }
    }
    struct bool_option def = {};
    if (!known_class)
        def = (struct bool_option){};
    else if (heading)
        def = (struct bool_option){true, true};
    else
        def = base;
    const struct ast_attr *font_row = nullptr;
    if (effective && effective->some)
        font_row = effective->value.font.some ? &effective->value.font.value : nullptr;
    else
        font_row = attr_slice_find_last(all, width_font_row, nullptr);
    struct bool_option font = {};
    if (!(effective && !effective->some))
        font = width_scaling_font(font_row, inherited, base, def);
    struct text_context child = {
        .inline_ = !svg && slice_is(tag, "text"),
        .svg = svg && !slice_is(tag, "foreignObject"),
        .web_only = context.web_only || slice_is(tag, "foreignObject"),
    };
    bool child_scales = width_text_widths(node->element.children, font, child, styles, lowered, seen, out);
    if (svg)
        return false;
    const struct expr *text = FIRST(node->element.positional);
    if (!text) {
        const struct ast_attr *text_attr = attr_slice_last(all, TEXT("text"));
        if (text_attr)
            text = &text_attr->value;
    }
    bool text_scales;
    if (slice_is(tag, "text") && text)
        text_scales = font.some && font.value && !(text->kind == EXPR_STR && text->str.text.length == 0);
    else
        text_scales = (field && font.some && font.value) || child_scales;
    struct bool_option parent_axis = {};
    if (effective && effective->some)
        parent_axis = effective->value.parent_horizontal_flex;
    const struct ast_attr *bound = width_proven_width(layout, font_row, parent_axis);
    if (bound && text_scales && known_class && !(slice_is(tag, "text") && context.inline_)
        && u32_u32_u32_u32_tuple_set_add(
            seen, (struct u32_u32_u32_u32_tuple){node->element.span.source_id, node->element.span.line,
                                                 node->element.span.col, node->element.span.end_col})) {
        struct lower_error err = {
            .id = TEXT("lower-text-px-width"),
            .message = format("this box's absolute `{}` keeps its width bounded while its text can grow at "
                              "accessibility sizes "
                              "and may overrun it: express the width and its bounds in `rem` (for example, "
                              "`{}=\"3rem\"`) so they "
                              "follow the root font, or let the content determine the width. Native Apple "
                              "controls use the Apple "
                              "control font, which can scale with Dynamic Type; web controls inherit, and "
                              "Linux control defaults "
                              "are fixed",
                              bound->name, bound->name),
            .span = node->element.span,
        };
        PUSH(out, err);
    }
    return text_scales && known_class && width_known_display(layout) && width_in_flow(layout)
           && !slice_is(tag, "dialog") && !attr_slice_last(layout, TEXT("popover"));
}

// width.rs:701-842
// Returns whether this subtree contains text whose known font scales.
bool width_text_widths(struct ast_node_list nodes, struct bool_option inherited, struct text_context context,
                       const struct width_style_index *styles,
                       struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
                       struct u32_u32_u32_u32_tuple_set *seen, struct lower_error_list *out) {
    bool scales = false;
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            scales |= width_element_scales(node, inherited, context, styles, lowered, seen, out);
        } else if (node->kind == AST_NODE_USE) {
            scales |= width_text_widths(node->use.children, (struct bool_option){}, (struct text_context){},
                                        styles, lowered, seen, out);
        } else {
            // Every list is walked, so not `any`.
            EACH (child, ast_node_child_lists(node)) {
                scales |= width_text_widths(*child, inherited, context, styles, lowered, seen, out);
            }
        }
    }
    return scales;
}
