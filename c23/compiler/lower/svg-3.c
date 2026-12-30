// contract/lower/src/svg.rs
#include "lower.h"

bool svg_plain_svg(struct ast_node_list nodes, struct u32_set arm_owners);

// svg.rs:773-784
struct expr svg_unset_as(const struct expr *value, struct slice initial) {
    switch (value->kind) {
    case EXPR_NONE:
        return (struct expr){EXPR_STR, .str = {initial, value->none}};
    case EXPR_TERNARY:
        return (struct expr){EXPR_TERNARY,
                             .ternary = {BOX(expr_clone(value->ternary.condition)),
                                         BOX(svg_unset_as(value->ternary.yes, initial)),
                                         BOX(svg_unset_as(value->ternary.no, initial)), value->ternary.span}};
    default:
        return expr_clone(value);
    }
}

// svg.rs:791-801
bool svg_check_svg_with(struct slice tag, bool in_svg, struct slice_option parent_tag,
                        struct ast_attr_list attrs, struct syntax_span span,
                        bool (*animation)(void *context, const struct ast_attr *, struct lower_error *error),
                        void *context, struct lower_error *error) {
    if (!svg_check_svg_content(tag, in_svg, parent_tag, span, error))
        return false;
    return svg_check_svg_attrs_with(tag, in_svg, attrs, animation, context, error);
}

// svg.rs:804-839
bool svg_check_svg_content(struct slice tag, bool in_svg, struct slice_option parent_tag,
                           struct syntax_span span, struct lower_error *error) {
    // A nested `svg` is an SVG element (a new viewport, LLP 1055.000 D4),
    // and so is `text` inside one (D11).
    bool element = svg_is_element(tag) || ((slice_is(tag, "svg") || slice_is(tag, "text")) && in_svg);
    if (parent_tag.some && in_svg && !svg_holds(parent_tag.value, tag))
        return error_err(TEXT("lower-svg-content"), format("`{}` does not hold `{}`", parent_tag.value, tag),
                         span, error);
    if (!slice_is(tag, "svg") && svg_is_element(tag) && !in_svg)
        return error_err(TEXT("lower-svg-content"),
                         format("`{}` is an SVG element: it goes inside an `svg` or a `g`", tag), span,
                         error);
    if (in_svg && !element)
        return error_err(
            TEXT("lower-svg-content"),
            format("an `svg` or `g` holds SVG elements (svg, g, path, polyline, polygon, circle, ellipse, "
                   "line, rect), not `{}`",
                   tag),
            span, error);
    return true;
}

// Whether `target` is a handler, for any event.
static bool svg_is_handler(struct attr_target_option target) {
    return target.some && target.value.kind == ATTR_TARGET_HANDLER;
}

// Whether `target` is the handler of `press`.
static bool svg_is_press(struct attr_target_option target) {
    return svg_is_handler(target) && slice_is(target.value.handler, "press");
}

// The length attribute `name` names, as the text it is checked under.
static struct slice_option svg_length_name(struct slice name) {
    if (slice_is(name, "textX"))
        return (struct slice_option){true, TEXT("x")};
    if (slice_is(name, "textY"))
        return (struct slice_option){true, TEXT("y")};
    if (slice_is(name, "textDx"))
        return (struct slice_option){true, TEXT("dx")};
    if (slice_is(name, "textDy"))
        return (struct slice_option){true, TEXT("dy")};
    if (slice_in(name, "x1", "y1", "x2", "y2", "fx", "fy", "fr", "markerWidth", "markerHeight", "refX",
                 "refY"))
        return (struct slice_option){true, name};
    return (struct slice_option){};
}

// Whether an SVG element refuses the attribute `a` for a reason no owner list gives: a `press` on a
// definition that holds no events, a length or type prop of a filter primitive, and so on.
static bool svg_refuses_attr(struct slice tag, const struct ast_attr *a, bool element) {
    bool fe = slice_list_has(FE, tag);
    bool defines = slice_in(tag, "defs", "linearGradient", "radialGradient", "stop", "symbol", "clipPath",
                            "marker", "mask", "pattern", "filter", "tspan")
                   || fe;
    // @ref LLP 1055.000 D17 — an element that renders handles events: the host hits it by `pointer-events`.
    bool sized = slice_in(tag, "rect", "svg", "use", "mask", "pattern", "foreignObject", "filter")
                 || (fe && !slice_starts(tag, TEXT("feFunc")) && !slice_ends(tag, TEXT("Light"))
                     && !slice_is(tag, "feMergeNode"));
    return element && !svg_shared(a->name) && !(svg_is_press(tags_attr(a->name)) && !defines)
           && !(sized && slice_in(a->name, "width", "height"))
           && !(slice_in(tag, "use", "linearGradient", "radialGradient", "pattern")
                && slice_is(a->name, "href"))
           && !(slice_is(tag, "svg") && slice_in(a->name, "overflow", "overflow-x", "overflow-y"))
           && !(fe && (svg_is_length_prop(a->name) || slice_is(a->name, "type")));
}

// svg.rs:841-959
bool svg_check_svg_attrs_with(struct slice tag, bool in_svg, struct ast_attr_list attrs,
                              bool (*animation)(void *context, const struct ast_attr *,
                                                struct lower_error *error),
                              void *context, struct lower_error *error) {
    bool element = svg_is_element(tag) || ((slice_is(tag, "svg") || slice_is(tag, "text")) && in_svg);
    EACH (a, attrs) {
        // A module tag's own prop named like an SVG attribute (`fx`) is the module's (LLP 1024 D1).
        if (native_leftover(tag, a))
            continue;
        // A `clipPath` by reference clips SVG elements (LLP 1055.000 D10);
        // a box's `clip-path` is a path.
        if (slice_in(tag, "text", "tspan") && element && slice_is(a->name, "rotate"))
            return error_err(
                TEXT("lower-svg-attr"),
                TEXT("per-glyph `rotate` on SVG text is a later stage; rotate the `text` with `transform`"),
                a->span, error);
        // @ref LLP 1055.000 D19 — blending is SVG elements' so far: a
        // native box would draw it unblended.
        if (slice_in(a->name, "mix-blend-mode", "isolation") && !element)
            return error_err(TEXT("lower-attr-tag"),
                             format("`{}` applies to SVG elements; boxes do not blend yet", a->name), a->span,
                             error);
        if (slice_is(a->name, "clip-path") && !element && a->value.kind == EXPR_STR
            && slice_starts(slice_trim_start(a->value.str.text), TEXT("url(")))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("`clip-path: url(#…)` clips SVG elements; use a basic shape or `path()` on a box"),
                a->span, error);
        struct slice_list_option owners = svg_owners(a->name);
        if (owners.some) {
            if (!slice_list_has(owners.value, tag))
                return error_err(TEXT("lower-attr-tag"),
                                 format("`{}` belongs to {}, not `{}`", a->name,
                                        slice_join(owners.value, TEXT(" or ")), tag),
                                 a->span, error);
        } else if (svg_refuses_attr(tag, a, element)) {
            struct slice why;
            if (svg_is_press(tags_attr(a->name)))
                why = TEXT("a definition handles no events: it renders only where it is referenced");
            else if (svg_is_handler(valued_attr_valued(a->name, &a->value)))
                why = TEXT("an SVG element takes `press` so far; its other handlers are a later stage");
            else
                why = TEXT("it does not apply to an SVG element");
            return error_err(TEXT("lower-svg-attr"), format("`{}` on `{}`: {}", a->name, tag, why), a->span,
                             error);
        }
        struct slice_option length = svg_length_name(a->name);
        if (length.some && element && !lengths_check_length(length.value, &a->value, error))
            return false;
        if (!animation(context, a, error))
            return false;
    }
    return true;
}

// svg.rs:964-970
bool svg_timeline_bound(struct ast_attr_list attrs) {
    EACH (a, attrs) {
        if (!slice_is(a->name, "animation-timeline"))
            continue;
        if (a->value.kind != EXPR_STR)
            return true;
        struct slice text = slice_trim(a->value.str.text);
        if (!slice_equal_ignore_case(text, TEXT("auto")) && !slice_starts(text, TEXT("-exact-clock(")))
            return true;
    }
    return false;
}

// Whether a literal of an `-exact-exit-animation` is refused: it parses, and does not end.
static bool svg_exit_literal_ends(void *context, struct slice text, struct syntax_span span,
                                  struct lower_error *error) {
    (void)context;
    struct animations list = {};
    struct parse_error parse_failure = {};
    struct animation_error ending = {};
    if (animations_parse(text, &list, &parse_failure) && !animations_validate_ending(&list, &ending))
        return error_err(
            TEXT("lower-exit-endless"),
            TEXT("an `-exact-exit-animation` must end: its node is removed when it does, so it cannot be "
                 "`infinite` or `paused`"),
            span, error);
    return true;
}

// svg.rs:974-985
bool svg_exit_ends(const struct expr *value, struct lower_error *error) {
    return lengths_each_literal(value, svg_exit_literal_ends, NULL, error);
}

// svg.rs:988-1011
struct slice svg_default_part(const struct animation *a, size_t index) {
    switch (index) {
    case 0:
        if (!a->name.length)
            return TEXT("none");
        return a->name;
    case 1:
        return format("{}s", a->duration);
    case 2:
        return parse_easing_css(&a->easing);
    case 3:
        return format("{}s", a->delay);
    case 4:
        if (isinf(a->iterations))
            return TEXT("infinite");
        return format("{}", a->iterations);
    case 5:
        return animation_direction_name(a->direction);
    case 6:
        return fill_mode_name(a->fill);
    default:
        return a->paused ? TEXT("paused") : TEXT("running");
    }
}

// svg.rs:1014-1024
struct slice_option svg_animation_reason(const struct style_value_error *e, const struct expr *value) {
    if (e->kind != STYLE_VALUE_ERROR_BAD_ANIMATION || value->kind != EXPR_STR)
        return (struct slice_option){};
    struct animations list = {};
    struct parse_error parse_failure = {};
    if (animations_parse(value->str.text, &list, &parse_failure))
        return (struct slice_option){};
    return (struct slice_option){true, parse_error_text(&parse_failure)};
}

// svg.rs:1027-1059
static void svg_constant_children_into(struct ast_node_list nodes,
                                       bool (*decide)(void *context, const struct expr *,
                                                      struct bool_option *out, enum keyframes_limit *error),
                                       void *context, struct u32_set arm_owners,
                                       struct ast_node_ref_keyframes_limit_option_pair_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_WHEN && !u32_set_has(arm_owners, node->when.tag)
            && svg_plain_svg(node->when.then, arm_owners)
            && svg_plain_svg(node->when.otherwise, arm_owners)) {
            struct bool_option selected = {};
            enum keyframes_limit limit = KEYFRAMES_LIMIT_VISITS;
            if (!decide(context, &node->when.cond, &selected, &limit)) {
                PUSH(out, {node, {true, limit}});
                continue;
            }
            if (selected.some) {
                svg_constant_children_into(selected.value ? node->when.then : node->when.otherwise, decide,
                                           context, arm_owners, out);
                continue;
            }
        }
        PUSH(out, {node, {}});
    }
}

// svg.rs:1027-1059
struct ast_node_ref_keyframes_limit_option_pair_list svg_constant_children(
    struct ast_node_list nodes,
    bool (*decide)(void *context, const struct expr *, struct bool_option *out, enum keyframes_limit *error),
    void *context, struct u32_set arm_owners) {
    struct ast_node_ref_keyframes_limit_option_pair_list out = {};
    svg_constant_children_into(nodes, decide, context, arm_owners, &out);
    return out;
}

// svg.rs:1071-1105
bool svg_plain_svg(struct ast_node_list nodes, struct u32_set arm_owners) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            if (!slice_in(node->element.tag, "g", "path", "polyline", "polygon", "circle", "ellipse", "line",
                          "rect")
                || !svg_plain_svg(node->element.children, arm_owners))
                return false;
            break;
        case AST_NODE_WHEN:
            if (u32_set_has(arm_owners, node->when.tag) || !svg_plain_svg(node->when.then, arm_owners)
                || !svg_plain_svg(node->when.otherwise, arm_owners))
                return false;
            break;
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EACH:
        case AST_NODE_MATCH:
        case AST_NODE_MATCH_ARMS:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_LET:
        case AST_NODE_WITH_STYLE:
        case AST_NODE_SECTION:
        case AST_NODE_SLOT:
            return false;
        }
    }
    return true;
}
