// contract/lower/src/collection.rs
#include "lower.h"

// `string(a)` is `Some(text)` for a text literal: whether `a` is one, with this text.
static bool string_is(const struct ast_attr *a, const char *text) {
    struct slice_option value = collection_string(a);
    return value.some && slice_is(value.value, text);
}

// The last attribute named `name` (`rev().find`), or null.
static const struct ast_attr *last_named(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// Whether the last attribute named `name` is a literal number of more than zero.
static bool last_positive(struct ast_attr_list attrs, const char *name) {
    const struct ast_attr *a = last_named(attrs, name);
    struct f64_option n = a ? values_numeric_literal(&a->value) : (struct f64_option){};
    return n.some && n.value > 0.0;
}

// The attribute names that set the padding or scroll padding along the main axis.
static bool main_axis_name(struct slice name, bool row) {
    if (row && slice_in(name, "padding-inline", "padding-inline-start", "padding-inline-end"))
        return true;
    if (row)
        return slice_in(name, "padding", "padding-left", "padding-right", "scroll-padding",
                        "scroll-padding-left", "scroll-padding-right");
    return slice_in(name, "padding", "padding-top", "padding-bottom", "scroll-padding", "scroll-padding-top",
                    "scroll-padding-bottom");
}

// Whether a flow root may hold the attribute `a` (`collection_flow`).
static bool flow_allowed(const struct ast_attr *a, bool container, bool horizontal) {
    if (slice_is(a->name, "position"))
        return string_is(a, "relative") || string_is(a, "static");
    if (slice_is(a->name, "display") && container)
        return true; // `collection_axis`
    if (horizontal && slice_in(a->name, "flex-direction", "flex-wrap", "justify-content", "direction"))
        return true; // `collection_axis`
    if (slice_is(a->name, "display"))
        return !string_is(a, "contents");
    if (slice_is(a->name, "overflow") && container)
        return string_is(a, "scroll") || string_is(a, "auto");
    if (container && slice_in(a->name, "overflow-y", "overflow-x")) {
        // The main axis scrolls; the cross axis is `hidden`, as a
        // vertical list's `overflow-x` has always been.
        struct slice main = horizontal ? TEXT("overflow-x") : TEXT("overflow-y");
        if (slice_equal(a->name, main))
            return string_is(a, "scroll") || string_is(a, "auto");
        return string_is(a, "hidden");
    }
    if (container && slice_in(a->name, "gap", "row-gap", "column-gap"))
        return true; // `collection_axis`
    if (container
        && slice_in(a->name, "flex-direction", "flex-wrap", "grid-template-rows", "grid-template-columns"))
        return false;
    return true;
}

// contract/lower/src/collection.rs:1112-1124
bool lower_lowerer_points(struct lower_lowerer *self, const struct expr *value,
                          const struct types_scope *scope, bool positive) {
    struct f64_option n = values_numeric_literal(value);
    if (n.some)
        return isfinite(n.value) && (positive ? n.value > 0.0 : n.value >= 0.0);
    if (value->kind == EXPR_TERNARY)
        return lower_lowerer_points(self, value->ternary.yes, scope, positive)
               && lower_lowerer_points(self, value->ternary.no, scope, positive);
    if (value->kind == EXPR_STR || value->kind == EXPR_BOOL)
        return false;
    struct types_ty ty = {};
    struct type_error ignored = {};
    bool inferred = inference_infer(value, scope, &self->types->shapes, &ty, &ignored);
    return !inferred || ty.kind == TYPES_TY_NUMBER;
}

// collection.rs:1132-1206
bool lower_lowerer_collection_axis(struct lower_lowerer *self, struct ast_attr_list attrs, bool row,
                                   struct syntax_span span, const struct types_scope *scope,
                                   struct lower_error *error) {
    const struct ast_attr *display = collection_literal(attrs, TEXT("display"));
    if (display) {
        struct slice_option text = collection_string(display);
        if (!(text.some && slice_in(text.value, "block", "flex")))
            return error_err(
                TEXT("lower-collection-flow"),
                TEXT("a virtualized list's `display` is a literal `block` (it scrolls vertically) "
                     "or `flex` (a row that scrolls horizontally)"),
                display->span, error);
    }
    const struct ast_attr *direction = collection_literal(attrs, TEXT("flex-direction"));
    if (direction) {
        if (!row)
            return error_err(
                TEXT("lower-collection-flow"),
                TEXT("`flex-direction` needs `display=\"flex\"` on a virtualized list; CSS ignores it "
                     "on a block, and the list would silently scroll vertically"),
                direction->span, error);
        if (!string_is(direction, "row"))
            return error_err(
                TEXT("lower-collection-flow"),
                TEXT("a virtualized flex list is a `flex-direction: row`; a reversed row is an inverted "
                     "list, and a column is `display: block`"),
                direction->span, error);
    }
    struct slice own = row ? TEXT("estimated-item-width") : TEXT("estimated-item-height");
    struct slice other = row ? TEXT("estimated-item-height") : TEXT("estimated-item-width");
    const struct ast_attr *estimate = collection_literal(attrs, other);
    if (estimate)
        return error_err(
            TEXT("lower-collection-estimate"),
            format("`{}` estimates the other axis; this list scrolls {}, so its estimate is `{}`", other,
                   row ? "horizontally" : "vertically", own),
            estimate->span, error);
    const struct ast_attr *restoration = collection_literal(attrs, TEXT("scroll-restoration"));
    if (restoration) {
        struct slice_option text = collection_string(restoration);
        if (!(text.some && slice_in(text.value, "auto", "manual")))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("`scroll-restoration` is `auto` (a nested list keeps where its reader left it) "
                     "or `manual` (the app does)"),
                restoration->span, error);
    }
    const struct ast_attr *start = collection_literal(attrs, TEXT("scroll-start"));
    if (start) {
        struct slice_option text = collection_string(start);
        if (!(text.some && slice_in(text.value, "start", "end")))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("`scroll-start` is `start` (the default) or `end` (the list opens at its last row)"),
                start->span, error);
    }
    const struct ast_attr *reorder = collection_literal(attrs, TEXT("reorderdrop"));
    if (reorder && row)
        return error_err(TEXT("lower-collection-reorder"),
                         TEXT("a virtualized list takes `reorderdrop` only in vertical flow. Remove "
                              "`display=\"flex\"` or use a fully mounted tile grid on Android or web"),
                         reorder->span, error);
    EACH (gap, attrs) {
        if (!slice_in(gap->name, "gap", "row-gap", "column-gap"))
            continue;
        struct f64_option number = values_numeric_literal(&gap->value);
        bool zero = number.some && number.value == 0.0;
        if (!row && !zero)
            return error_err(
                TEXT("lower-collection-flow"),
                format("`{}` on a vertical virtualized list: it is a block, where CSS lays out no gap; "
                       "space rows with a `margin-bottom` on the row root",
                       gap->name),
                gap->span, error);
        if (row && !lower_lowerer_points(self, &gap->value, scope, false))
            return error_err(
                TEXT("lower-collection-flow"),
                format("`{}` on a virtualized row list is a nonnegative number of points, a literal or "
                       "a computed number, which the list counts between its items",
                       gap->name),
                gap->span, error);
    }
    if (!row)
        return true;
    const struct ast_attr *height = collection_literal(attrs, TEXT("height"));
    if (!(height && lower_lowerer_points(self, &height->value, scope, true)))
        return error_err(
            TEXT("lower-collection-cross"),
            TEXT("a virtualized row list needs a `height` in points, a literal or a computed number: an "
                 "auto height would be its tallest mounted item, which changes as items mount"),
            span, error);
    EACH (a, attrs) {
        const char *refusal = nullptr;
        if (slice_is(a->name, "flex-wrap") && !string_is(a, "nowrap"))
            refusal = "a wrapping virtualized list is a grid, which is not windowed";
        else if (slice_is(a->name, "justify-content")) {
            struct slice_option text = collection_string(a);
            if (!(text.some && slice_in(text.value, "flex-start", "normal")))
                refusal = "main-axis alignment would move the items' starts; space items with a margin on "
                          "the row root";
        } else if (slice_is(a->name, "direction") && string_is(a, "rtl"))
            refusal =
                "a right-to-left virtualized row list is not windowed yet; its `scrollLeft` counts from the "
                "right edge";
        if (refusal)
            return error_err(TEXT("lower-collection-flow"),
                             format("`{}` on a virtualized row list: {}", a->name, refusal), a->span, error);
    }
    return true;
}

// collection.rs:1214-1274
bool lower_lowerer_check_nested(struct lower_lowerer *self, struct ast_node_list nodes, bool inner,
                                struct lower_error *error) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (child, lists)
                TRY(lower_lowerer_check_nested(self, *child, inner, error));
            continue;
        }
        // `virtualized` is a prop, which no `style` may hold.
        const struct ast_attr_list attrs = node->element.attrs;
        const struct ast_attr *opt = collection_literal(attrs, TEXT("virtualized"));
        if (opt && opt->value.kind == EXPR_BOOL && opt->value.bool_.value) {
            if (inner)
                return error_err(
                    TEXT("lower-collection-depth"),
                    TEXT("virtualized lists nest one level deep: this list is inside a virtualized list "
                         "that is itself in a virtualized list's row"),
                    opt->span, error);
            const struct ast_attr *reorder = collection_literal(attrs, TEXT("reorderdrop"));
            if (reorder)
                return error_err(TEXT("lower-collection-reorder"),
                                 TEXT("reordering is not built for a virtualized list in another's row"),
                                 reorder->span, error);
            // Resolve `class=` before checking axis and literal bounds so inline overrides win.
            struct ast_attr_list expanded = attrs;
            struct slice_ast_attr_list_pair_option classes = {};
            struct lower_error ignored = {};
            if (lower_lowerer_class_rows(self, attrs, &classes, &ignored) && classes.some) {
                struct ast_attr_list rows = classes.value.second;
                EACH (a, attrs) {
                    if (!slice_is(a->name, "class"))
                        PUSH(&rows, ast_attr_clone(a));
                }
                expanded = rows;
            }
            bool bounded = last_positive(expanded, "height") || last_positive(expanded, "max-height");
            const struct ast_attr *display = last_named(expanded, "display");
            bool row = display && string_is(display, "flex");
            if (!row && !bounded)
                return error_err(
                    TEXT("lower-collection-unbounded"),
                    TEXT("a virtualized list in a virtualized list's row needs a literal `height` or "
                         "`max-height`: the row's height is its content's, so `flex` bounds nothing there"),
                    node->element.span, error);
            TRY(lower_lowerer_check_nested(self, node->element.children, true, error));
            continue;
        }
        TRY(lower_lowerer_check_nested(self, node->element.children, inner, error));
    }
    return true;
}

// collection.rs:1286-1313
bool lower_lowerer_collection_inset(struct lower_lowerer *self, struct ast_attr_list attrs, bool row,
                                    const struct types_scope *scope, struct lower_error *error) {
    EACH (a, attrs) {
        if (!main_axis_name(a->name, row))
            continue;
        struct expr_list_option split = {};
        TRY(shorthands_sides(a->name, &a->value, &split, error));
        struct expr_list main_values = {};
        if (split.some && slice_is(a->name, "padding-inline"))
            main_values = split.value;
        else if (split.some && (slice_is(a->name, "padding") || slice_is(a->name, "scroll-padding")))
            main_values = LIST_OF(struct expr_list, split.value.at[row ? 3 : 0], split.value.at[row ? 1 : 2]);
        else
            main_values = LIST_OF(struct expr_list, a->value);
        EACH (value, main_values)
            TRY(lower_lowerer_inset_value(self, a, value, scope, error));
    }
    return true;
}

// collection.rs:1314-1329
bool lower_lowerer_inset_value(struct lower_lowerer *self, const struct ast_attr *a, const struct expr *value,
                               const struct types_scope *scope, struct lower_error *error) {
    switch (value->kind) {
    case EXPR_STR:
        if (slice_contains(value->str.text, TEXT("%")))
            return error_err(
                TEXT("lower-collection-flow"),
                format("`{}` on a virtualized list is a length: a percentage resolves against the "
                       "containing block's width, which the list's windowing does not follow; write "
                       "points or `env(safe-area-inset-*)`",
                       a->name),
                a->span, error);
        return true;
    case EXPR_NUMBER:
        return true;
    case EXPR_TERNARY:
        TRY(lower_lowerer_inset_value(self, a, value->ternary.yes, scope, error));
        return lower_lowerer_inset_value(self, a, value->ternary.no, scope, error);
    default: {
        struct types_ty ty = {};
        struct type_error ignored = {};
        // The value's own binding names a type error.
        if (!inference_infer(value, scope, &self->types->shapes, &ty, &ignored) || ty.kind == TYPES_TY_NUMBER)
            return true;
        return error_err(
            TEXT("lower-collection-flow"),
            format("a computed `{}` on a virtualized list is a number (points): a computed string could "
                   "be a percentage, which the list's windowing does not follow; choose between literal "
                   "lengths instead",
                   a->name),
            a->span, error);
    }
    }
}

// collection.rs:1331-1430
bool lower_lowerer_collection_flow(struct lower_lowerer *self, struct ast_attr_list attrs,
                                   size_t inline_count, struct bool_option row,
                                   struct slice_option_x2 row_names, struct lower_error *error) {
    bool container = row.some;
    bool horizontal = row.some && row.value;
    uint32_t split = (uint32_t)inline_count;
    struct style_mask sides = STYLE_MASK_EMPTY;
    // Walk from highest precedence, as node lowering writes class rows
    // before inline rows. Each shorthand claims only its winning sides.
    // Index k visits the inline rows backwards, then the class rows backwards.
    for (uint32_t k = 0; k < attrs.count; k++) {
        uint32_t i = k < split ? split - 1 - k : attrs.count - 1 - (k - split);
        const struct ast_attr *a = &attrs.at[i];
        if (!slice_in(a->name, "margin", "margin-top", "margin-right", "margin-bottom", "margin-left"))
            continue;
        struct generated_style_id_expr_pair_list pairs = {};
        TRY(shorthands_style_values(a->name, &a->value, &pairs, error));
        EACH (pair, pairs) {
            if (style_mask_has(sides, pair->first))
                continue;
            style_mask_set(&sides, pair->first);
            if (slice_in(a->name, "margin-right", "margin-left"))
                continue;
            const struct expr *value = &pair->second;
            struct syntax_span val_span = expr_span(value);
            const struct syntax_span_slice_pair *found =
                syntax_span_syntax_span_slice_pair_map_get(self->margin_values, a->span);
            const struct syntax_span_slice_pair *authored = nullptr;
            if (found && found->first.source_id == val_span.source_id && found->first.line <= val_span.line
                && (found->first.line < val_span.line
                    || (found->first.col <= val_span.col && val_span.end_col <= found->first.end_col)))
                authored = found;
            struct slice_option written = {};
            if (authored)
                written = (struct slice_option){true, authored->second};
            struct slice why = {};
            if (!lower_lowerer_window_margin_value(self, value, written, row_names, &why)) {
                struct slice root = container ? TEXT("virtualized list") : TEXT("windowed row root");
                struct slice uniform = container ? TEXT("") : TEXT(", the same for every row");
                return error_err(TEXT("lower-collection-flow"),
                                 format("a {}'s `{}` must be one fixed nonnegative length{}. {}.", root,
                                        a->name, uniform, why),
                                 authored ? authored->first : val_span, error);
            }
        }
    }
    EACH (a, attrs) {
        bool allowed = flow_allowed(a, container, horizontal);
        if (!allowed && slice_is(a->name, "position") && string_is(a, "fixed"))
            return error_err(
                TEXT("lower-collection-flow"),
                TEXT("A virtualized row moves with its window. Put the fixed box outside the `list`."),
                a->span, error);
        if (!allowed && slice_is(a->name, "position") && string_is(a, "sticky"))
            // @ref LLP 1083 D5 — each row is laid out in a wrapper of its own.
            return error_err(
                TEXT("lower-collection-flow"),
                TEXT("a windowed row's root would stick only inside its own row: make a section one row, "
                     "and its header `position: sticky` inside it"),
                a->span, error);
        if (!allowed)
            return error_err(
                TEXT("lower-collection-flow"),
                format("`{}` is not supported on this virtual collection flow root; absolute/overlapping "
                       "rows and alternate container layouts are not windowed",
                       a->name),
                a->span, error);
    }
    return true;
}
