// contract/lower/src/grouped/pair.rs
#include "../lower.h"

static bool pair_is_pair(const struct ast_node *node, struct grouped_class_rows class);

// Puts `sheet` before the attributes already in `attrs`.
static void pair_prepend(struct ast_attr_list *attrs, struct ast_attr_list sheet) {
    EXTEND(&sheet, *attrs);
    *attrs = sheet;
}

// pair.rs:14-16
bool pair_marked(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    for (uint32_t i = 0; i < node->element.attrs.count; i++)
        if (slice_equal(node->element.attrs.at[i].name, PAIR_PAIR))
            return true;
    return false;
}

// Whether `node` is a visible element named `name` whose children show `least` texts or more, and
// never more than one.
static bool pair_shows(const struct ast_node *node, struct slice name, size_t least) {
    if (node->kind != AST_NODE_ELEMENT || !slice_equal(node->element.tag, name) || inputs_hidden(node))
        return false;
    struct size_size_pair_option lines = cell_text_lines(node->element.children);
    return lines.some && lines.value.first >= least && lines.value.second == 1;
}

// pair.rs:19-38
// Whether `node` is a `dl` of one text and its value, without a layout of its own.
static bool pair_is_pair(const struct ast_node *node, struct grouped_class_rows class) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    const struct ast_node_list *children = &node->element.children;
    return slice_is(node->element.tag, "dl") && !inputs_hidden(node) && children->count == 2
           && pair_shows(&children->at[0], TEXT("dt"), 1) && pair_shows(&children->at[1], TEXT("dd"), 0)
           && !cell_own_layout(grouped_class_rows_written(&class, node->element.attrs)).some;
}

// pair.rs:42-58
// Where a `link` or `row` holds its pair, with nothing but a leading symbol and a trailing
// accessory beside it.
struct size_option pair_place(const struct ast_node *row, struct grouped_class_rows class) {
    if (row->kind != AST_NODE_ELEMENT)
        return (struct size_option){};
    if (!slice_is(row->element.tag, "link") && !slice_is(row->element.tag, "row"))
        return (struct size_option){};
    struct ast_node_list cells = cell_texts(class.cx, row->element.children);
    if (cells.count != 1 || !pair_is_pair(&cells.at[0], class))
        return (struct size_option){};
    if (cell_own_layout(grouped_class_rows_written(&class, row->element.attrs)).some)
        return (struct size_option){};
    const struct ast_node_list *children = &row->element.children;
    for (uint32_t i = 0; i < children->count; i++)
        if (pair_is_pair(&children->at[i], class))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// pair.rs:61-66
// Whether a row ends in its pair, so that it has no accessory of its author's.
bool pair_ends(const struct ast_node *row, struct grouped_class_rows class) {
    if (row->kind != AST_NODE_ELEMENT)
        return false;
    struct size_option at = pair_place(row, class);
    if (!at.some)
        return false;
    const struct ast_node_list *children = &row->element.children;
    for (uint32_t i = at.value + 1; i < children->count; i++)
        if (!inputs_hidden(&children->at[i]) && !count_is(&children->at[i]))
            return false;
    return true;
}

// pair.rs:69-141
// `row` with its pair laid out as a value cell, if it has one.
struct ast_node_option pair_laid_out(const struct ast_node *row, struct grouped_class_rows class) {
    bool whole = pair_is_pair(row, class);
    uint32_t at = 0;
    if (!whole) {
        struct size_option place = pair_place(row, class);
        if (!place.some)
            return (struct ast_node_option){};
        at = place.value;
    }
    bool native = class.cx && class.cx->native_scene;
    struct ast_node copy = ast_node_clone(row);
    if (copy.kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    struct slice *tag = &copy.element.tag;
    struct ast_attr_list *attrs = &copy.element.attrs;
    struct ast_node_list *children = &copy.element.children;
    struct syntax_span *span = &copy.element.span;
    bool linked = slice_is(*tag, "link");
    struct ast_attr_option align = {};
    struct ast_attr_list own_row = grouped_class_rows_written(&class, *attrs);
    for (uint32_t i = 0; i < own_row.count; i++)
        if (slice_is(own_row.at[i].name, "align-items"))
            align = (struct ast_attr_option){true, own_row.at[i]};
    if (whole) {
        // HTML lets a `div` stand around a group in a `dl`.
        struct ast_attr_list boxed_attrs = {};
        if (align.some)
            PUSH(&boxed_attrs, align.value);
        struct ast_node_list moved = TAKE(children);
        struct ast_node boxed = {.kind = AST_NODE_ELEMENT,
                                 .element = {.tag = TEXT("row"),
                                             .attrs = boxed_attrs,
                                             .children = moved,
                                             .span = *span,
                                             .instance = copy.element.instance}};
        PUSH(children, boxed);
        pair_described(tag, attrs, native, *span);
    }
    struct ast_node *child = &children->at[at];
    if (child->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    struct slice *box_tag = &child->element.tag;
    struct ast_attr_list *box_attrs = &child->element.attrs;
    struct ast_node_list *parts = &child->element.children;
    struct syntax_span box_span = child->element.span;
    if (!whole) {
        pair_described(box_tag, box_attrs, native, box_span);
        struct ast_attr_list own = grouped_class_rows_written(&class, *box_attrs);
        bool has_align = false;
        for (uint32_t i = 0; i < own.count; i++)
            if (slice_is(own.at[i].name, "align-items"))
                has_align = true;
        if (!has_align && align.some)
            PUSH(box_attrs, align.value);
    }
    struct ast_attr_list sheet =
        value_box_rows((struct expr){EXPR_NUMBER, .number = {1.0, box_span}}, box_span, true, class);
    struct ast_attr pair_attr = {.name = PAIR_PAIR,
                                 .value = {EXPR_BOOL, .bool_ = {true, box_span}},
                                 .span = box_span,
                                 .written = IMPLIED};
    PUSH(&sheet, pair_attr);
    pair_prepend(box_attrs, sheet);
    struct ast_node_list_list lists = ast_node_child_lists(&parts->at[1]);
    struct ast_attr_list value_attrs = {};
    EACH (lst, lists)
        EACH (c, *lst)
            EXTEND(&value_attrs, value_written(c, class));
    bool keeps = value_cut(value_attrs);
    for (uint32_t i = 0; i < parts->count && i < 2; i++)
        pair_column(&parts->at[i], i == 0, keeps, native);
    if (native && !linked) {
        if (whole)
            a11y_merge_one_stop(attrs, children, *span);
        else
            a11y_merge_one_stop(box_attrs, parts, box_span);
    }
    return (struct ast_node_option){true, copy};
}

// pair.rs:144-153
// The `dl`'s own tag and margins. A browser gives it a margin above and below.
void pair_described(struct slice *tag, struct ast_attr_list *attrs, bool native, struct syntax_span span) {
    if (native) {
        *tag = TEXT("row");
        return;
    }
    struct ast_attr_list margins = {};
    PUSH(&margins, grouped_n(TEXT("margin-top"), 0.0, span));
    PUSH(&margins, grouped_n(TEXT("margin-bottom"), 0.0, span));
    pair_prepend(attrs, margins);
}

// pair.rs:157-182
// The `dt` or the `dd`. The title grows to push the value to the far edge. Beside a value that
// its author cuts to a line it does not shrink, since a fraction of a point breaks a word.
void pair_column(struct ast_node *part, bool title, bool keeps, bool native) {
    if (part->kind != AST_NODE_ELEMENT)
        return;
    struct syntax_span span = part->element.span;
    struct ast_attr_list sheet = {};
    PUSH(&sheet, grouped_n(TEXT("min-width"), 0.0, span));
    if (title) {
        struct expr one = {.kind = EXPR_NUMBER, .number = {1.0, span}};
        PUSH(&sheet, grouped_attr(TEXT("flex-grow"), one, span));
        if (keeps) {
            PUSH(&sheet, grouped_n(TEXT("flex-shrink"), 0.0, span));
            PUSH(&sheet, grouped_s(TEXT("max-width"), TEXT("100%"), span));
        }
    } else {
        PUSH(&sheet, grouped_s(TEXT("color"), SECONDARY, span));
        if (!native)
            PUSH(&sheet, grouped_n(TEXT("margin-inline-start"), 0.0, span));
    }
    if (native)
        part->element.tag = TEXT("view");
    pair_prepend(&part->element.attrs, sheet);
}
