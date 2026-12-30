// contract/lower/src/contain.rs
#include "lower.h"

static const enum generated_style_id CONTAINS_ABSOLUTE_1[] = {
    GENERATED_STYLE_ID_OVERFLOW_X,
    GENERATED_STYLE_ID_OVERFLOW_Y,
    GENERATED_STYLE_ID_TRANSLATE,
    GENERATED_STYLE_ID_SCALE,
    GENERATED_STYLE_ID_ROTATE,
    GENERATED_STYLE_ID_TRANSFORM,
    GENERATED_STYLE_ID_FILTER,
    GENERATED_STYLE_ID_BACKDROP_FILTER,
    GENERATED_STYLE_ID_ANIMATION,
    GENERATED_STYLE_ID_TRANSITION,
    GENERATED_STYLE_ID_LAYOUT_TRANSITION,
    GENERATED_STYLE_ID_EXIT_ANIMATION,
    GENERATED_STYLE_ID_PRESS_SCALE,
    GENERATED_STYLE_ID_DRAG_TIMELINE,
    GENERATED_STYLE_ID_ANIMATION_TIMELINE,
    GENERATED_STYLE_ID_PERSPECTIVE,
};
static const struct generated_style_id_list CONTAINS_ABSOLUTE = {(void *)CONTAINS_ABSOLUTE_1, 16, 0};

static bool contain_contains_absolute(struct slice name, const struct expr *value);
static bool contain_always_positioned(const struct expr *value);

// contain.rs:43-55
// Whether an attribute makes its box a containing block (see `CONTAINS_ABSOLUTE`): one of those
// rows, a material (a backdrop filter), a navigation screen or modal (which the host moves), or a
// context preview (which the host transforms).
static bool contain_contains_absolute(struct slice name, const struct expr *value) {
    if (value->kind == EXPR_STR
        && (slice_is(value->str.text, "visible") || slice_is(value->str.text, "none")))
        return false;
    struct attr_target_option target = tags_attr(name);
    if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
        EACH (row, target.value.styles)
            EACH (id, CONTAINS_ABSOLUTE)
                if (*row == *id)
                    return true;
        return false;
    }
    return slice_in(name, "backgroundMaterial", "navigationKey", "navigationPresentation", "contextTarget");
}

// contain.rs:72-73
static bool contain_literal(const struct ast_attr *a, const char *text) {
    return a->value.kind == EXPR_STR && slice_is(a->value.str.text, text);
}

// contain.rs:82
static bool contain_is_markdown(const struct ast_attr *a) {
    return slice_is(a->name, "markup") && contain_literal(a, "markdown");
}

// contain.rs:116-131
static bool contain_holds_row(const struct ast_attr *a) {
    return contain_is_markdown(a) || slice_starts(a->name, TEXT("inset-"))
           || slice_in(a->name, "backgroundMaterial", "navigationKey", "navigationPresentation",
                       "contextTarget", "z-index", "top", "right", "bottom", "left");
}

// contain.rs:63-147
bool contain_positioned(const struct tag *tag, struct ast_attr_list attrs, bool in_svg,
                        struct syntax_span span, bool host_transform, bool (*holds_nothing)(void *context),
                        void *context, struct ast_attr_list_option *out, struct lower_error *error) {
    bool absolute = false, markdown = false;
    EACH (a, attrs) {
        absolute |= contain_contains_absolute(a->name, &a->value);
        markdown |= contain_is_markdown(a);
    }
    bool contains = !in_svg && !generated_node_type_is_svg_element(tag->node_type)
                    && (host_transform || absolute || generated_node_type_scrolls_by_default(tag->node_type)
                        || tag->node_type == GENERATED_NODE_TYPE_CANVAS || markdown);
    if (!contains) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    const struct ast_attr *position = nullptr;
    EACH (a, attrs) {
        if (slice_is(a->name, "position")) {
            position = a;
            break;
        }
    }
    if (position && contain_literal(position, "static"))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("`position: static` on a box that clips, scrolls, transforms or animates: such a box is "
                 "the containing block of its absolutely positioned descendants on every host, so it is "
                 "`relative`; remove `position`"),
            position->span, error);
    // The row diagnoses unknown literals. Clearing the row is valid there,
    // but would leave this containing block static.
    if (position && position->value.kind == EXPR_STR
        && !position_type_from_name(position->value.str.text).some
        && !style_value_text_unsets(position->value.str.text, GENERATED_STYLE_ID_POSITION_TYPE)) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    // A bound position is fine when every value it can take is positioned.
    if (position && !contain_always_positioned(&position->value))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("a bound `position` on a box that clips, scrolls, transforms or animates: such a box is "
                 "the containing block of its absolutely positioned descendants on every host, so every "
                 "value its position can take must be `relative`, `absolute`, `sticky` or `fixed`"),
            position->span, error);
    if (position) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    EACH (f, tag->fixed_styles)
        if (f->first == GENERATED_STYLE_ID_POSITION_TYPE) {
            *out = (struct ast_attr_list_option){};
            return true;
        }
    // Only its own rows (it clips, transforms or animates) and nothing
    // absolute can be under it (`Lowerer::may_hold_absolute`): it is the
    // containing block of nothing, and a positioned box costs a host a
    // layer to paint and hit-test (10,000 grid rows' clipping cells: a 25 ms hit test a pointer event).
    bool named = false;
    EACH (a, attrs)
        named |= contain_holds_row(a);
    if (!host_transform && !generated_node_type_scrolls_by_default(tag->node_type)
        && tag->node_type != GENERATED_NODE_TYPE_CANVAS && !named && holds_nothing(context)) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    struct ast_attr_list list = ast_attr_list_clone(attrs);
    struct ast_attr relative = {
        .name = TEXT("position"),
        .value = {.kind = EXPR_STR, .str = {TEXT("relative"), span}},
        .span = span,
        .written = IMPLIED,
    };
    PUSH(&list, relative);
    *out = (struct ast_attr_list_option){true, list};
    return true;
}

// contain.rs:151-158
// Whether every value a `position` expression can take is positioned: a `relative`, `absolute`,
// `sticky` or `fixed` literal, or a choice between such. A value from run time (a state, a field,
// a call) is not.
static bool contain_always_positioned(const struct expr *value) {
    if (value->kind == EXPR_STR)
        return slice_in(value->str.text, "relative", "absolute", "sticky", "fixed");
    if (value->kind == EXPR_TERNARY)
        return contain_always_positioned(value->ternary.yes) && contain_always_positioned(value->ternary.no);
    return false;
}
