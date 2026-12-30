// contract/lower/src/warnings/transform_drag.rs
#include "../lower.h"

static struct slice_list static_style_box_rules(const struct static_style *self, bool target);

// Whether a length is zero: `0` in points or in percent.
static bool is_zero_length(struct dimension d) {
    return (d.kind == DIMENSION_POINTS && d.points == 0) || (d.kind == DIMENSION_PERCENT && d.percent == 0);
}

// Whether a padding is zero or negative, which lays out as zero (`zero_insets` admits it).
static bool is_nonpositive_length(struct dimension d) {
    return (d.kind == DIMENSION_POINTS && d.points <= 0) || (d.kind == DIMENSION_PERCENT && d.percent <= 0);
}

// Whether one of `ids` sets a length that is not zero; `auto` counts as zero when `auto_is_zero`.
static bool any_nonzero_length(const struct static_style *self, const enum generated_style_id *ids,
                               size_t count, bool auto_is_zero) {
    for (size_t i = 0; i < count; i++) {
        struct dimension_option d = static_style_dimension(self, ids[i]);
        if (d.some && !is_zero_length(d.value) && !(auto_is_zero && d.value.kind == DIMENSION_AUTO))
            return true;
    }
    return false;
}

// Whether one of `ids` sets a padding that is not zero or negative.
static bool any_padding(const struct static_style *self, const enum generated_style_id *ids, size_t count) {
    for (size_t i = 0; i < count; i++) {
        struct dimension_option d = static_style_dimension(self, ids[i]);
        if (d.some && !is_nonpositive_length(d.value))
            return true;
    }
    return false;
}

// Adds a repair when the row is set and is not exactly 100%.
static void require_full_size(struct slice_list *out, const struct static_style *self,
                              enum generated_style_id id, struct slice name) {
    struct dimension full = {.kind = DIMENSION_PERCENT, .percent = 100};
    struct dimension_option d = static_style_dimension(self, id);
    if (d.some && !dimension_equal(&d.value, &full))
        PUSH(out, format("needs `{}` exactly 100%; write `{}=\"100%\"`", name, name));
}

// Whether an inert or disabled attribute is `true`.
static void inert_repair(struct slice_list *repairs, const struct transform_drag_element *element,
                         struct slice prop) {
    const struct ast_attr *attr = transform_drag_element_attr(element, prop);
    if (attr && attr->value.kind == EXPR_BOOL && attr->value.bool_.value)
        PUSH(repairs, format("is `{}=true`; write `{}=false` before enabling the handle", prop, prop));
}

// lower/src/warnings/transform_drag.rs:12-21
void transform_drag_check(struct ast_node_list view, struct style_decl_list styles,
                          struct lower_error_list *out) {
    struct transform_drag_element_list path = {};
    struct syntax_span_slice_slice_triple_set seen = {};
    transform_drag_walk(view, styles, &path, true, &seen, out);
}

// transform_drag.rs:30-32
const struct ast_attr *transform_drag_element_attr(const struct transform_drag_element *self,
                                                   struct slice name) {
    if (!self->rows.some)
        return nullptr;
    EACH_BACK (attr, self->rows.value) {
        if (slice_equal(attr->name, name))
            return attr;
    }
    return nullptr;
}

// transform_drag.rs:35-70
void transform_drag_walk(struct ast_node_list view, struct style_decl_list styles,
                         struct transform_drag_element_list *path, bool rooted,
                         struct syntax_span_slice_slice_triple_set *seen, struct lower_error_list *out) {
    EACH (node, view) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct ast_attr_list_option rows =
                warnings_styled_attrs(node->element.tag, node->element.attrs, styles);
            PUSH(path, {node->element.tag, rows, node->element.span});
            transform_drag_binding(*path, rooted, seen, out);
            transform_drag_walk(node->element.children, styles, path, rooted, seen, out);
            POP(path);
        } else if (node->kind == AST_NODE_USE) {
            struct transform_drag_element_list fresh = {};
            transform_drag_walk(node->use.children, styles, &fresh, false, seen, out);
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (kids, lists)
                transform_drag_walk(*kids, styles, path, rooted, seen, out);
        }
    }
}

// transform_drag.rs:72-77
struct slice_option transform_drag_literal(const struct transform_drag_element *element, struct slice name) {
    const struct ast_attr *attr = transform_drag_element_attr(element, name);
    if (!attr || attr->value.kind != EXPR_STR)
        return (struct slice_option){};
    return (struct slice_option){true, attr->value.str.text};
}

// transform_drag.rs:79-164
void transform_drag_binding(struct transform_drag_element_list path, bool rooted,
                            struct syntax_span_slice_slice_triple_set *seen, struct lower_error_list *out) {
    const struct transform_drag_element *handle = &path.at[path.count - 1];
    struct slice_option found = transform_drag_literal(handle, TEXT("transformDragFor"));
    if (!found.some || !found.value.length)
        return;
    struct slice name = found.value;
    uint32_t ancestors = path.count - 1, targets = 0, target = 0;
    for (uint32_t i = 0; i < ancestors; i++) {
        const struct transform_drag_element *ancestor = &path.at[i];
        if (!ancestor->rows.some)
            return;
        struct slice_option id = transform_drag_literal(ancestor, TEXT("id"));
        if (transform_drag_element_attr(ancestor, TEXT("id")) && !id.some)
            return;
        if (id.some && slice_equal(id.value, name)) {
            targets++;
            target = i;
        }
    }
    if (targets != 1)
        return;
    bool has_clip = target > 0;
    bool defaults_known = rooted;
    for (uint32_t i = 0; i < path.count; i++) {
        const struct transform_drag_element *element = &path.at[i];
        struct tag_option tag = tags_tag(element->tag);
        bool plain = tag.some && tag.value.node_type == GENERATED_NODE_TYPE_VIEW;
        // A grouped list's sheet puts rows under the author's on the elements
        // below it (`grouped.rs`); a list row that says `delete=` takes its
        // swipe's (`swipe_rows.rs`).
        struct ast_attr_list rows = element->rows.some ? element->rows.value : (struct ast_attr_list){};
        struct slice_option grouped = {};
        struct lower_error grouped_error = {};
        bool grouped_ok = grouped_style(element->tag, rows, &grouped, &grouped_error);
        if (!(grouped_ok && !grouped.some))
            defaults_known = false;
        bool sheeted = !defaults_known || transform_drag_element_attr(element, TEXT("delete"));
        struct slice_option id = transform_drag_literal(element, TEXT("id"));
        bool is_target = i == target;
        bool is_clip = has_clip && i == target - 1;
        struct slice label;
        if (is_target)
            label = format("target `{}`", name);
        else if (is_clip)
            label = id.some ? format("clip `{}`", id.value)
                            : format("clip (the target's direct `{}` parent)", element->tag);
        else
            label = id.some ? format("path element `{}`", id.value)
                            : format("`{}` on the handle's path", element->tag);
        struct static_style style = static_style_new(element->tag, element->rows, !sheeted);
        struct slice_list repairs = static_style_path(&style, is_target);
        if (is_target || is_clip) {
            if (plain)
                EXTEND(&repairs, static_style_box_rules(&style, is_target));
            else if (tag.some)
                PUSH(&repairs,
                     is_target
                         ? TEXT("must be a plain View; move the target id and transform to a `column` or "
                                "`box` around this element")
                         : TEXT("must be a plain View; insert a `column` or `box` with `overflow=\"hidden\" "
                                "padding=0 border-width=0` between this parent and the target"));
        }
        if (is_target && !has_clip && rooted)
            PUSH(&repairs, TEXT("has no clipping parent; wrap it in a `column` or `box` with "
                                "`overflow=\"hidden\" padding=0 border-width=0`"));
        inert_repair(&repairs, element, TEXT("inert"));
        inert_repair(&repairs, element, TEXT("disabled"));
        EACH (repair, repairs) {
            struct syntax_span_slice_slice_triple key = {element->span, name, *repair};
            if (syntax_span_slice_slice_triple_set_add(seen, key))
                PUSH(out, {TEXT("lower-transform-drag-ineligible"),
                           format("`transformDragFor=\"{}\"` cannot bind: {} {}", name, label, *repair),
                           element->span});
        }
    }
}

// transform_drag.rs:172-225
struct static_style static_style_new(struct slice tag, struct ast_attr_list_option rows,
                                     bool defaults_known) {
    struct static_style s = {.unknown = STYLE_MASK_EMPTY};
    if (!rows.some) {
        s.unknown = STYLE_MASK_ALL;
        return s;
    }
    struct tag_option found = tags_tag(tag);
    if (found.some) {
        EACH (fixed, found.value.fixed_styles) {
            struct expr text = {.kind = EXPR_STR, .str = {fixed->second, {}}};
            static_style_set(&s, fixed->first, &text);
        }
    }
    // A sheet the lowering adds (a grouped list's, a swipe's) sits under authored rows.
    if (!defaults_known)
        s.unknown = STYLE_MASK_ALL;
    struct ast_attr_list_option boxed = {};
    struct lower_error refused = {};
    bool lowered = box_transform_lower(tag, false, rows.value, false, &boxed, &refused);
    struct ast_attr_list attrs = lowered && boxed.some ? boxed.value : rows.value;
    EACH (attr, attrs) {
        if (state_of(attr->name).some)
            continue;
        struct generated_style_id_expr_pair_list values = {};
        struct lower_error error = {};
        if (shorthands_style_values(attr->name, &attr->value, &values, &error)) {
            EACH (pair, values)
                static_style_set(&s, pair->first, &pair->second);
        } else {
            EACH (id, valued_rows(attr))
                style_mask_set(&s.unknown, *id);
        }
    }
    // A state part may replace a base row at runtime, regardless of source order.
    EACH (attr, attrs) {
        if (state_child_of(attr->name).some)
            continue;
        struct slice_slice_pair_option state = state_of(attr->name);
        if (!state.some)
            continue;
        struct ast_attr row = *attr;
        row.name = state.value.second;
        EACH (id, valued_rows(&row))
            style_mask_set(&s.unknown, *id);
    }
    return s;
}

// transform_drag.rs:227-255
void static_style_set(struct static_style *self, enum generated_style_id id, const struct expr *expr) {
    struct style_value_option value = {};
    if (expr->kind == EXPR_STR && slice_equal_ignore_case(slice_trim(expr->str.text), TEXT("auto"))
        && generated_style_id_codec(id) != STYLE_CODEC_ENUM) {
        value = (struct style_value_option){true, {.kind = STYLE_VALUE_AUTO}};
    } else if (expr->kind == EXPR_STR) {
        value = (struct style_value_option){true, {.kind = STYLE_VALUE_TEXT, .text = expr->str.text}};
    } else if (expr->kind == EXPR_NONE) {
        value = (struct style_value_option){true, {.kind = STYLE_VALUE_TEXT, .text = TEXT("unset")}};
    } else {
        struct f64_option number = values_numeric_literal(expr);
        if (number.some)
            value = (struct style_value_option){true, {.kind = STYLE_VALUE_NUMBER, .number = number.value}};
    }
    style_mask_set(&self->unknown, id);
    if (!value.some)
        return;
    if ((value.value.kind == STYLE_VALUE_TEXT && theme_names(slice_trim(value.value.text)))
        || metrics_of(id, &value.value).some)
        return;
    if (style_value_unsets(&value.value, id)) {
        style_props_clear(&self->props, style_mask_of(id));
        style_mask_clear(&self->unknown, id);
    } else {
        struct style_value_error refused = {};
        if (style_props_set_dynamic(&self->props, id, &value.value, &refused)
            && !relative_get(&self->props.relative, id).some)
            style_mask_clear(&self->unknown, id);
    }
}

// transform_drag.rs:257-259
bool static_style_known(const struct static_style *self, enum generated_style_id id) {
    return !style_mask_has(self->unknown, id);
}

// The row's stored value, which the kernel compares as it is: a `calc()`,
// `env()` or viewport length is never 100% or zero, whatever it resolves to.
// transform_drag.rs:263-268
struct dimension_option static_style_dimension(const struct static_style *self, enum generated_style_id id) {
    struct row_value row = style_props_get(&self->props, id);
    if (row.kind == ROW_VALUE_DIMENSION && static_style_known(self, id))
        return (struct dimension_option){true, row.dimension};
    return (struct dimension_option){};
}

// transform_drag.rs:270-308
struct slice_list static_style_path(const struct static_style *self, bool target) {
    const struct ordinary_rows *o = style_props_deref(&self->props);
    const struct cold_rows *c = cold_deref(&o->cold);
    struct slice_list out = {};
    if (static_style_known(self, GENERATED_STYLE_ID_DISPLAY) && o->display == DISPLAY_NONE)
        PUSH(&out, TEXT("is `display=\"none\"`; show it before enabling the handle"));
    if (static_style_known(self, GENERATED_STYLE_ID_ROTATE) && c->rotate != 0)
        PUSH(
            &out,
            TEXT("has rotation; write `rotate=0` and put the rotation on a child outside the handle's path"));
    if (static_style_known(self, GENERATED_STYLE_ID_TRANSFORM) && c->transform.value.count != 0)
        PUSH(&out, TEXT("has a `transform` list; put the list on a child outside the handle's path"));
    if (static_style_known(self, GENERATED_STYLE_ID_SCALE)
        && (c->scale.x <= 0 || c->scale.y <= 0 || (!target && (c->scale.x != 1 || c->scale.y != 1))))
        PUSH(&out, target ? TEXT("needs a positive scale; write `scale=1`")
                          : TEXT("must have an identity transform; write `scale=1`"));
    bool percent = static_style_known(self, GENERATED_STYLE_ID_TRANSLATE_PERCENT)
                   && (c->translate_percent.x != 0 || c->translate_percent.y != 0);
    bool moved = !target && static_style_known(self, GENERATED_STYLE_ID_TRANSLATE)
                 && (c->translate.x != 0 || c->translate.y != 0);
    if (percent || moved)
        PUSH(&out, target ? TEXT("needs pixel translation; replace percentage `translate` values with px")
                          : TEXT("must have an identity transform; write `translate=\"0px 0px\"`"));
    return out;
}

// transform_drag.rs:310-400
static struct slice_list static_style_box_rules(const struct static_style *self, bool target) {
    const struct ordinary_rows *o = style_props_deref(&self->props);
    const struct cold_rows *c = cold_deref(&o->cold);
    struct slice_list out = {};
    static const enum generated_style_id MARGINS[] = {
        GENERATED_STYLE_ID_MARGIN_TOP,          GENERATED_STYLE_ID_MARGIN_RIGHT,
        GENERATED_STYLE_ID_MARGIN_BOTTOM,       GENERATED_STYLE_ID_MARGIN_LEFT,
        GENERATED_STYLE_ID_MARGIN_INLINE_START, GENERATED_STYLE_ID_MARGIN_INLINE_END,
    };
    static const enum generated_style_id INSETS[] = {
        GENERATED_STYLE_ID_TOP,
        GENERATED_STYLE_ID_RIGHT,
        GENERATED_STYLE_ID_BOTTOM,
        GENERATED_STYLE_ID_LEFT,
    };
    static const enum generated_style_id PADDINGS[] = {
        GENERATED_STYLE_ID_PADDING_TOP,          GENERATED_STYLE_ID_PADDING_RIGHT,
        GENERATED_STYLE_ID_PADDING_BOTTOM,       GENERATED_STYLE_ID_PADDING_LEFT,
        GENERATED_STYLE_ID_PADDING_INLINE_START, GENERATED_STYLE_ID_PADDING_INLINE_END,
    };
    static const enum generated_style_id BORDER_WIDTHS[] = {
        GENERATED_STYLE_ID_BORDER_WIDTH_TOP,
        GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT,
        GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM,
        GENERATED_STYLE_ID_BORDER_WIDTH_LEFT,
    };
    static const enum generated_style_id BORDER_STYLES[] = {
        GENERATED_STYLE_ID_BORDER_STYLE_TOP,
        GENERATED_STYLE_ID_BORDER_STYLE_RIGHT,
        GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM,
        GENERATED_STYLE_ID_BORDER_STYLE_LEFT,
    };
    if (target) {
        require_full_size(&out, self, GENERATED_STYLE_ID_WIDTH, TEXT("width"));
        require_full_size(&out, self, GENERATED_STYLE_ID_HEIGHT, TEXT("height"));
        if (static_style_known(self, GENERATED_STYLE_ID_BOX_SIZING) && o->box_sizing != BOX_SIZING_BORDER_BOX)
            PUSH(&out, TEXT("needs a border box; write `box-sizing=\"border-box\"`"));
        if (static_style_known(self, GENERATED_STYLE_ID_TRANSFORM_ORIGIN)
            && !transform_origin_centred(&c->transform_origin))
            PUSH(&out, TEXT("needs a centred transform origin; write `transform-origin=\"50% 50%\"`"));
        if (any_nonzero_length(self, MARGINS, sizeof MARGINS / sizeof MARGINS[0], false))
            PUSH(&out, TEXT("needs zero margin; write `margin=0`"));
        if (any_nonzero_length(self, INSETS, sizeof INSETS / sizeof INSETS[0], true))
            PUSH(&out, TEXT("needs zero inset; write `inset=0`"));
    } else {
        if (static_style_known(self, GENERATED_STYLE_ID_OVERFLOW_X)
            && o->overflow_x != GENERATED_OVERFLOW_HIDDEN)
            PUSH(&out, TEXT("must clip both axes; write `overflow-x=\"hidden\"`"));
        if (static_style_known(self, GENERATED_STYLE_ID_OVERFLOW_Y)
            && o->overflow_y != GENERATED_OVERFLOW_HIDDEN)
            PUSH(&out, TEXT("must clip both axes; write `overflow-y=\"hidden\"`"));
    }
    // A negative padding lays out as zero, as `zero_insets` admits.
    if (any_padding(self, PADDINGS, sizeof PADDINGS / sizeof PADDINGS[0]))
        PUSH(&out, TEXT("needs zero effective padding; write `padding=0`"));
    struct f32_x4 widths = style_props_border_widths(&self->props);
    for (size_t i = 0; i < 4; i++) {
        if (static_style_known(self, BORDER_WIDTHS[i]) && static_style_known(self, BORDER_STYLES[i])
            && widths.at[i] != 0) {
            PUSH(&out,
                 TEXT("needs zero effective border; write `border-width=0` or `border-style=\"none\"`"));
            break;
        }
    }
    return out;
}
