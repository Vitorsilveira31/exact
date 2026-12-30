// contract/lower/src/collection.rs
#include "lower.h"

static struct dimension collection_point_margin(struct dimension d);

static bool calc_point_term(const struct calc_node *node) {
    return node->kind == CALC_NODE_VALUE && node->value.unit.kind == CALC_UNIT_PX;
}

static bool calc_zero_percent(const struct calc_node *node) {
    return node->kind == CALC_NODE_VALUE && node->value.value == 0
           && node->value.unit.kind == CALC_UNIT_PERCENT;
}

// collection.rs:24-42
// Normalize a `calc()` margin whose percentage coefficient is `0%` (e.g. `calc(1px + 0%)`,
// `calc(0.1px + 0%)`) to plain `Dimension::Points`.
static struct dimension collection_point_margin(struct dimension d) {
    struct f32_option points = {};
    if (d.kind == DIMENSION_CALC && d.calc.percent == 0) {
        points = (struct f32_option){true, d.calc.pixels};
    } else if (d.kind == DIMENSION_COMPARE) {
        const struct calc_node *node = calc_comparison_node(&d.compare);
        if (node && node->kind == CALC_NODE_SUM && node->sum.count == 2) {
            const struct calc_node *first = node->sum.at, *second = first + 1;
            if (calc_point_term(first) && calc_zero_percent(second))
                points = (struct f32_option){true, calc_narrow(first->value.value)};
            else if (calc_zero_percent(first) && calc_point_term(second))
                points = (struct f32_option){true, calc_narrow(second->value.value)};
        }
    }
    if (!points.some)
        return d;
    return (struct dimension){.kind = DIMENSION_POINTS, .points = points.value};
}

struct collection_measure_context {
    struct style_style_theme_entry_list table;
    enum metrics_column column;
    uint8_t depth;
};

static struct slice_option collection_measure_token(void *context, struct slice word);

// collection.rs:46-91
// Resolve a length token or math-over-tokens expression in an explicit host
// `column`, matching `exact_kernel_style::style::theme::measure`.
struct slice_option collection_measure_length_in(struct slice text, struct style_style_theme_entry_list table,
                                                 enum metrics_column column, uint8_t depth) {
    text = slice_trim(text);
    if (depth < 8) {
        struct collection_measure_context math = {table, column, (uint8_t)(depth + 1)};
        struct slice_option expr = theme_math_with(text, collection_measure_token, &math);
        if (expr.some)
            return expr;
    }
    if (text.length == 0 || slice_contains(text, TEXT(" ")) || slice_contains(text, TEXT("("))
        || slice_contains(text, TEXT("#")))
        return (struct slice_option){};
    struct style_style_theme_entry *found = nullptr;
    EACH (entry, table)
        if (entry->kind == THEME_KIND_LENGTH && slice_equal(entry->name, text)) {
            found = entry;
            break;
        }
    bool defined = false;
    EACH (entry, table)
        if (slice_equal(entry->name, text)) {
            defined = true;
            break;
        }
    if (found) {
        struct slice alias = slice_trim(found->value);
        if (scale_is_base(alias) && depth < 8) {
            if (slice_equal(alias, found->name)) {
                struct scale_value_option value = scale_of(alias, column);
                if (!value.some)
                    return (struct slice_option){};
                return (struct slice_option){true, scale_css(value.value)};
            }
            return collection_measure_length_in(alias, table, column, (uint8_t)(depth + 1));
        }
        if (slice_contains(alias, TEXT("(")) && depth < 8) {
            struct slice_list bases = scale_named_in(alias);
            if (bases.count) {
                struct collection_measure_context substitute = {table, column, (uint8_t)(depth + 1)};
                struct slice_option substituted =
                    scale_substitute_with(alias, collection_measure_token, &substitute);
                if (!substituted.some)
                    return (struct slice_option){};
                struct f32_option px = scale_fold(substituted.value);
                if (!px.some)
                    return (struct slice_option){};
                return (struct slice_option){true,
                                             format("{}px", shortest32_text((struct shortest32){px.value}))};
            }
        }
        return (struct slice_option){true, found->value};
    }
    if (defined || !scale_is_base(text))
        return (struct slice_option){};
    struct scale_value_option value = scale_of(text, column);
    if (!value.some)
        return (struct slice_option){};
    return (struct slice_option){true, scale_css(value.value)};
}

// The token closure of `collection_measure_length_in`: the context holds the depth of the call.
static struct slice_option collection_measure_token(void *context, struct slice word) {
    const struct collection_measure_context *c = context;
    return collection_measure_length_in(word, c->table, c->column, c->depth);
}

// Rust's `as f32` from a double: round to nearest, infinity past the largest finite float.
// C leaves an out-of-range conversion undefined, so the range is checked before it.
static float collection_to_f32(double v) {
    if (v <= FLT_MAX)
        return (float)v;
    return v < (double)FLT_MAX + 0x1p103 ? FLT_MAX : INFINITY;
}

// `nonnegative` of collection.rs: a margin in points.
static bool collection_nonnegative(double points, struct window_margin *out, struct slice *error) {
    if (points < 0) {
        *error = TEXT("is negative");
        return false;
    }
    float value = collection_to_f32(points);
    if (!isfinite(value)) {
        *error = TEXT("is outside the range of layout lengths");
        return false;
    }
    *out = (struct window_margin){.kind = WINDOW_MARGIN_POINTS, .points = value};
    return true;
}

struct collection_set_margin {
    struct style_props *style;
    enum generated_style_id row;
    const struct style_value *value;
};

static bool collection_set_margin(void *context, struct style_value_error *error) {
    const struct collection_set_margin *set = context;
    return style_props_set_dynamic(set->style, set->row, set->value, error);
}

// collection.rs:96-127
// A fixed nonnegative margin that can be measured in every windowed row's
// wrapper. A device pixel has one size across the display.
// The margin of a windowed row. On a `terminal` an `lh` is one row of cells.
bool collection_window_margin(const struct style_value *value, bool terminal, struct window_margin *out,
                              struct slice *error) {
    if (value->kind == STYLE_VALUE_NUMBER)
        return collection_nonnegative(value->number, out, error);
    struct style_props style = {};
    struct collection_set_margin set = {&style, GENERATED_STYLE_ID_MARGIN_TOP, value};
    struct unit_style_value_error_result_slice_list_pair recorded =
        theme_recorded_unit_style_value_error_result(collection_set_margin, &set);
    if (!recorded.first.ok) {
        *error = TEXT("does not resolve to a length");
        return false;
    }
    struct dimension margin = dimension_clone(&style_props_deref(&style)->margin_top);
    margin = collection_point_margin(terminal ? dimension_in_rows(margin) : margin);
    struct relative_unit_f32_pair_option hairline =
        relative_get(&style.relative, GENERATED_STYLE_ID_MARGIN_TOP);
    if (hairline.some && hairline.value.first.kind == RELATIVE_UNIT_HAIRLINE) {
        if (hairline.value.second < 0) {
            *error = TEXT("is negative");
            return false;
        }
        *out = (struct window_margin){.kind = WINDOW_MARGIN_HAIRLINE};
        return true;
    }
    if (!hairline.some && margin.kind == DIMENSION_POINTS)
        return collection_nonnegative(margin.points, out, error);
    *error = TEXT("depends on layout");
    return false;
}

// collection.rs:130-147
// Refuse publication at the first declaration until a target carries the port.
bool collection_check_collection_port(const struct ast_file *file, struct lower_error *error) {
    struct collection_decl_list declarations = ast_file_collections(file);
    if (!declarations.count)
        return true;
    struct collection_decl_ref_list refs = {};
    EACH (declaration, declarations)
        PUSH(&refs, declaration);
    struct type_error_syntax_span_pair_option clash = collections_collection_count_error(refs);
    if (clash.some) {
        *error =
            (struct lower_error){clash.value.first.id, clash.value.first.message, clash.value.first.span};
        return false;
    }
    const struct collection_decl *decl = declarations.at;
    *error = (struct lower_error){
        TEXT("lower-collection-port"),
        format("this target cannot open the origin collection `{}`", decl->name),
        decl->span,
    };
    return false;
}

// collection.rs:149-155
bool collection_is_virtual_list(struct slice tag, struct ast_attr_list attrs) {
    if (!slice_is(tag, "list"))
        return false;
    const struct ast_attr *virtualized = collection_literal(attrs, TEXT("virtualized"));
    return virtualized && virtualized->value.kind == EXPR_BOOL && virtualized->value.bool_.value;
}

// The literal number of a row's attribute, or of its class's, when nonnegative.
static struct f64_option collection_points(struct ast_attr_list row, struct ast_attr_list class,
                                           struct slice name) {
    const struct ast_attr *a = collection_literal(row, name);
    if (!a)
        a = collection_literal(class, name);
    if (!a)
        return (struct f64_option){};
    struct f64_option n = values_numeric_literal(&a->value);
    return n.some && n.value >= 0 ? n : (struct f64_option){};
}

// collection.rs:160-203
// A vertical virtualized list's attributes with the row size its template
// states, when the author gives no estimate (@ref LLP 1277 D2).
struct ast_attr_list_option lower_lowerer_derived_estimate(struct lower_lowerer *self, struct slice tag,
                                                           struct ast_attr_list attrs,
                                                           struct ast_node_list children) {
    if (!collection_is_virtual_list(tag, attrs) || collection_row_list(attrs)
        || collection_literal(attrs, TEXT("estimated-item-height")))
        return (struct ast_attr_list_option){};
    if (children.count != 1 || children.at->kind != AST_NODE_EACH)
        return (struct ast_attr_list_option){};
    struct ast_node_list body = children.at->each.body;
    if (body.count != 1 || body.at->kind != AST_NODE_ELEMENT)
        return (struct ast_attr_list_option){};
    struct ast_attr_list row = body.at->element.attrs;
    struct syntax_span span = body.at->element.span;
    // An unknown class is the row's own refusal.
    struct slice_ast_attr_list_pair_option found = {};
    struct lower_error refusal = {};
    if (!lower_lowerer_class_rows(self, row, &found, &refusal))
        found = (struct slice_ast_attr_list_pair_option){};
    struct ast_attr_list class = found.some ? found.value.second : (struct ast_attr_list){};
    struct f64_option most = collection_points(row, class, TEXT("max-height"));
    double most_value = most.some ? most.value : INFINITY;
    struct f64_option given = collection_points(row, class, TEXT("height"));
    double height = given.some ? fmin(given.value, most_value) : 0;
    struct f64_option min_height = collection_points(row, class, TEXT("min-height"));
    // The size index counts in 1/64 points.
    double n = round(fmax(height, min_height.some ? min_height.value : 0) * 64) / 64;
    if (n == 0 || n * 64 > INT32_MAX)
        return (struct ast_attr_list_option){};
    struct ast_attr_list estimated = ast_attr_list_clone(attrs);
    struct ast_attr item = {
        .name = TEXT("estimated-item-height"),
        .value = {.kind = EXPR_NUMBER, .number = {n, span}},
        .span = span,
        .written = false,
    };
    PUSH(&estimated, item);
    return (struct ast_attr_list_option){true, estimated};
}

// collection.rs:207-224
// Only the keyed overload seeks a virtualized list. The host resolves dynamic ids.
bool collection_check_reveal(struct ast_node_list view, struct expr_ref_list args,
                             struct lower_error *error) {
    if (args.count != 7 || !args.at[0] || args.at[0]->kind != EXPR_STR)
        return true;
    const struct expr *target_expr = args.at[0];
    struct slice target = target_expr->str.text;
    const struct expr *row = args.at[5];
    bool needs_row = row
                     && (row->kind == EXPR_NUMBER || row->kind == EXPR_STR || row->kind == EXPR_BOOL
                         || row->kind == EXPR_TEMPLATE);
    if (collection_has_virtual_list(view, target, needs_row))
        return true;
    struct slice location = needs_row ? TEXT(" inside a row (or remove `row=`)") : TEXT("");
    return error_err(TEXT("type-scroll-into-view"),
                     format("a keyed reveal needs a `list virtualized=true` with `id={:?}`{}. To reveal an "
                            "element, use `scrollIntoView({:?})` without a key",
                            target, location, target),
                     target_expr->str.span, error);
}

struct collection_view_frame {
    struct ast_node_list nodes;
    bool in_row;
};

LIST(collection_view_frame_list, struct collection_view_frame);

// collection.rs:227-255
// Whether the view can hold a virtualized list with this id, inside a row if `in_a_row`.
bool collection_has_virtual_list(struct ast_node_list view, struct slice target, bool in_a_row) {
    struct collection_view_frame_list stack = {};
    struct collection_view_frame root = {view, false};
    PUSH(&stack, root);
    struct collection_view_frame *popped;
    while ((popped = POP(&stack))) {
        struct collection_view_frame frame = *popped;
        EACH (node, frame.nodes) {
            if (node->kind == AST_NODE_CHILDREN || node->kind == AST_NODE_SLOT)
                return true;
            if (node->kind == AST_NODE_ELEMENT
                && collection_is_virtual_list(node->element.tag, node->element.attrs)
                && (!in_a_row || frame.in_row)) {
                const struct ast_attr *id = collection_literal(node->element.attrs, TEXT("id"));
                if (id) {
                    struct bool_option matches = place_matches_id(&id->value, target);
                    if (!matches.some || matches.value)
                        return true;
                }
            }
            // The closed components left by type checking cannot declare lists.
            // A slot fill can still supply one, possibly inside the component's loop.
            bool nested = frame.in_row || node->kind == AST_NODE_EACH || node->kind == AST_NODE_USE;
            EACH (children, ast_node_child_lists(node))
                if (children->count) {
                    struct collection_view_frame next = {*children, nested};
                    PUSH(&stack, next);
                }
        }
    }
    return false;
}

// collection.rs:257-259
const struct ast_attr *collection_literal(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// collection.rs:260-265
struct slice_option collection_string(const struct ast_attr *a) {
    if (a->value.kind != EXPR_STR)
        return (struct slice_option){};
    return (struct slice_option){true, a->value.str.text};
}

// `string(a)` of an attribute that may be absent.
static struct slice_option collection_text(const struct ast_attr *a) {
    return a ? collection_string(a) : (struct slice_option){};
}

// Whether the attribute is text equal to `text` (`string(a) == Some(text)`).
static bool collection_text_is(const struct ast_attr *a, struct slice text) {
    struct slice_option value = collection_text(a);
    return value.some && slice_equal(value.value, text);
}

// Whether the attribute is text among `texts`.
static bool collection_text_in(const struct ast_attr *a, struct slice_list texts) {
    struct slice_option value = collection_text(a);
    return value.some && slice_list_has(texts, value.value);
}

// The last attribute named `name`: `attrs.iter().rev().find(..)`.
static const struct ast_attr *collection_last(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The row `tile_grid` reads for a tile: the tile's own last, then its class's.
static const struct ast_attr *collection_tile_row(struct ast_attr_list tile, struct ast_attr_list class,
                                                  struct slice name) {
    const struct ast_attr *a = collection_last(tile, name);
    return a ? a : collection_last(class, name);
}

// Whether a tile's row is allowed: a box row that sizes the box takes a literal number or text.
static bool collection_tile_row_ok(const struct ast_attr *a) {
    struct slice name = a->name;
    struct attr_target_option target = tags_attr(name);
    bool border = slice_starts(name, TEXT("border"))
                  && (slice_ends(name, TEXT("-width")) || slice_ends(name, TEXT("-style"))
                      || (target.some && target.value.kind == ATTR_TARGET_SHORTHAND));
    bool sizes_box = slice_starts(name, TEXT("padding")) || border
                     || slice_in(name, "box-sizing", "flex", "flex-grow", "flex-shrink", "flex-basis",
                                 "min-width", "max-width", "min-height", "max-height");
    return !sizes_box || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_STR;
}

// Whether a tile's row `name` is a number above zero.
static bool collection_positive_size(struct ast_attr_list tile, struct ast_attr_list class,
                                     struct slice name) {
    const struct ast_attr *a = collection_tile_row(tile, class, name);
    struct f64_option n = a ? values_numeric_literal(&a->value) : (struct f64_option){};
    return n.some && isfinite(n.value) && n.value > 0;
}

// collection.rs:267-326
bool collection_tile_grid(struct lower_lowerer *lower, struct ast_attr_list attrs,
                          struct ast_node_list children) {
    // The list already has its class rows before the inline attributes.
    const struct ast_attr *display = collection_last(attrs, TEXT("display"));
    bool layout = false;
    if (collection_text_is(display, TEXT("grid"))) {
        layout = collection_last(attrs, TEXT("grid-template-columns")) != nullptr;
    } else if (collection_text_is(display, TEXT("flex"))) {
        const struct ast_attr *direction = collection_last(attrs, TEXT("flex-direction"));
        layout = collection_text_is(collection_last(attrs, TEXT("flex-wrap")), TEXT("wrap"))
                 && (!direction || collection_text_is(direction, TEXT("row")));
    }
    if (children.count != 1 || children.at->kind != AST_NODE_EACH)
        return false;
    struct ast_node_list body = children.at->each.body;
    if (body.count != 1 || body.at->kind != AST_NODE_ELEMENT)
        return false;
    struct slice tag = body.at->element.tag;
    struct ast_attr_list tile = body.at->element.attrs;
    struct slice_ast_attr_list_pair_option found = {};
    struct lower_error refusal = {};
    if (!lower_lowerer_class_rows(lower, tile, &found, &refusal))
        found = (struct slice_ast_attr_list_pair_option){};
    struct ast_attr_list class = found.some ? found.value.second : (struct ast_attr_list){};
    const struct ast_attr *id = collection_last(attrs, TEXT("id"));
    struct slice_option id_text = collection_text(id);
    bool has_id = id && !(id_text.some && id_text.value.length == 0);
    if (!layout || !has_id || slice_is(tag, "dialog"))
        return false;
    const struct ast_attr *position = collection_tile_row(tile, class, TEXT("position"));
    if (position && !collection_text_in(position, TEXTS(TEXT("static"), TEXT("relative"))))
        return false;
    const struct ast_attr *tile_display = collection_tile_row(tile, class, TEXT("display"));
    if (tile_display && !collection_text_in(tile_display, TEXTS(TEXT("flex"), TEXT("grid"), TEXT("block"))))
        return false;
    if (!collection_positive_size(tile, class, TEXT("width"))
        || !collection_positive_size(tile, class, TEXT("height")))
        return false;
    EACH_BACK (a, tile)
        if (!collection_tile_row_ok(a))
            return false;
    EACH_BACK (a, class)
        if (!collection_tile_row_ok(a))
            return false;
    return true;
}

// collection.rs:331-333
// Whether a virtualized list's attributes make it a row list: `display:
// flex`, whose `flex-direction` is CSS's default `row`. Only literals
// count; the collection's axis is fixed when it is created.
bool collection_row_list(struct ast_attr_list attrs) {
    return collection_text_is(collection_literal(attrs, TEXT("display")), TEXT("flex"));
}

// One length of `reach-margin`: a nonnegative px or % number.
static bool collection_reach_length(struct slice part) {
    part = slice_ascii_lower(part);
    struct slice number = {};
    if (!slice_strip_suffix(part, TEXT("px"), &number) && !slice_strip_suffix(part, TEXT("%"), &number))
        return false;
    double value = 0;
    return intersect_css_number(number) && slice_f64(number, &value) && isfinite(value) && value >= 0;
}

// collection.rs:337-359
// `reach-margin` (@ref LLP 1145 D4): one or two literal nonnegative px or
// % lengths, before and after, as the runner and list.js read them.
bool collection_reach_margin(const struct ast_attr *a, bool virtualized, struct lower_error *error) {
    if (!virtualized)
        return error_err(TEXT("lower-list-virtualized"),
                         TEXT("`reach-margin` sets how far ahead of an edge a virtualized list's "
                              "`reachstart` and `reachend` fire; it goes on `list virtualized=true`"),
                         a->span, error);
    struct slice_option text = collection_string(a);
    if (text.some) {
        struct slice_list parts = slice_split_ascii_whitespace(text.value);
        bool ok = parts.count >= 1 && parts.count <= 2;
        EACH (part, parts)
            if (!collection_reach_length(*part)) {
                ok = false;
                break;
            }
        if (ok)
            return true;
    }
    return error_err(TEXT("lower-reach-margin"),
                     TEXT("`reach-margin` takes a literal: one or two nonnegative px or % lengths, before "
                          "and after, a % being of the list's port (for example \"200%\" or \"0px 800px\"); "
                          "the default is one port, \"100%\""),
                     a->span, error);
}

// collection.rs:365-377
// Whether the node makes only rows without a grip. A drag leaves them in their place.
bool collection_stays(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        if (!slice_in(node->element.tag, "row", "button", "link"))
            return false;
        EACH (part, ast_node_walk((struct ast_node_list){(struct ast_node *)node, 1, 1}))
            if ((*part)->kind == AST_NODE_ELEMENT
                && collection_literal((*part)->element.attrs, TEXT("reorderFor")))
                return false;
        return true;
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default: {
        struct ast_node_ref_list children = ast_node_children(node);
        EACH (child, children)
            if (!collection_stays(*child))
                return false;
        return true;
    }
    }
}
