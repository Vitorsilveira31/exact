// contract/lower/src/grouped/cell.rs
#include "../lower.h"

static const struct slice DISPLAY_PLAIN[] = {TEXT("flex"), TEXT("none")};
static const struct slice FLEX_DIRECTION_PLAIN[] = {TEXT("row")};

static bool is_text(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "text");
}

// Whether a leading part is a symbol that is no accessory.
static bool cell_leading(void *context, const struct ast_node *n) {
    struct slice_option apple = grouped_symbol(context, n);
    return apple.some && !grouped_accessory(apple.value).some;
}

// Whether a trailing part is an accessory image, a checkbox or switch, or an info button.
static bool cell_trailing(void *context, const struct ast_node *n) {
    if (n->kind != AST_NODE_ELEMENT)
        return false;
    struct lower_cx *cx = context;
    if (slice_is(n->element.tag, "image")) {
        struct slice_option apple = grouped_symbol(cx, n);
        return apple.some && grouped_accessory(apple.value).some;
    }
    if (slice_is(n->element.tag, "input")) {
        EACH (a, n->element.attrs)
            if (slice_equal(a->name, TEXT("type")) && a->value.kind == EXPR_STR
                && slice_equal_ignore_case(a->value.str.text, TEXT("checkbox")))
                return true;
        return false;
    }
    if (slice_is(n->element.tag, "button")) {
        if (n->element.children.count != 1)
            return false;
        struct slice_option apple = grouped_symbol(cx, n->element.children.at);
        return apple.some
               && (slice_is(apple.value, "info.circle") || slice_is(apple.value, "info.circle.fill"));
    }
    return false;
}

// Whether every part of one `if` arm (at most one of them) passes `part`.
static bool either_arm(struct ast_node_list arm, bool (*part)(void *context, const struct ast_node *),
                       void *context) {
    if (arm.count > 1)
        return false;
    EACH (n, arm)
        if (!part(context, n))
            return false;
    return true;
}

// What the kernel reads at a row's ends, or a condition between it and nothing.
static bool either(const struct ast_node *node, bool (*part)(void *context, const struct ast_node *),
                   void *context) {
    if (node->kind != AST_NODE_WHEN)
        return part(context, node);
    return either_arm(node->when.then, part, context) && either_arm(node->when.otherwise, part, context);
}

// cell.rs:9-47
struct ast_node_list cell_texts(struct lower_cx *cx, struct ast_node_list children) {
    struct ast_node_list rest = {};
    EACH (c, children)
        if (!inputs_hidden(c))
            PUSH(&rest, ast_node_clone(c));
    const struct ast_node *first = FIRST(rest);
    if (first && either(first, cell_leading, cx))
        REMOVE(&rest, 0, 1);
    const struct ast_node *last = LAST(rest);
    if (last && either(last, cell_trailing, cx))
        POP(&rest);
    last = LAST(rest);
    if (last && count_is(last))
        POP(&rest);
    return rest;
}

// cell.rs:51-53
bool cell_lines(struct ast_node_list nodes) {
    struct size_size_pair_option lines = cell_text_lines(nodes);
    return lines.some && lines.value.first >= 1 && lines.value.second <= 2;
}

// cell.rs:57-60
bool cell_text_stack(struct lower_cx *cx, struct ast_node_list children) {
    struct ast_node_list parts = cell_texts(cx, children);
    return parts.count == 1 && parts.at[0].kind == AST_NODE_ELEMENT
           && slice_is(parts.at[0].element.tag, "column") && cell_lines(parts.at[0].element.children);
}

// cell.rs:63-68
bool cell_standard(struct lower_cx *cx, struct ast_node_list children) {
    struct ast_node_list parts = cell_texts(cx, children);
    return cell_lines(parts) || (parts.count == 1 && pair_marked(&parts.at[0]))
           || cell_text_stack(cx, children);
}

// Whether an author's own `display` or `flex-direction` is something other than the sheet's.
static struct syntax_span_slice_pair_option cell_other(struct ast_attr_list written, struct slice name,
                                                       struct slice_list plain, struct slice why);

static bool cell_only_plain(const struct expr *value, struct slice_list plain) {
    switch (value->kind) {
    case EXPR_STR:
        return slice_list_has(plain, value->str.text);
    case EXPR_TERNARY:
        return cell_only_plain(value->ternary.yes, plain) && cell_only_plain(value->ternary.no, plain);
    case EXPR_NONE:
        return true;
    default:
        return false;
    }
}

// cell.rs:71-98
struct syntax_span_slice_pair_option cell_own_layout(struct ast_attr_list written) {
    struct syntax_span_slice_pair_option found =
        cell_other(written, TEXT("display"), LIST_AT(struct slice_list, DISPLAY_PLAIN),
                   TEXT("the row has a `display` of its own"));
    if (found.some)
        return found;
    return cell_other(written, TEXT("flex-direction"), LIST_AT(struct slice_list, FLEX_DIRECTION_PLAIN),
                      TEXT("the row has a `flex-direction` of its own"));
}

// The last attribute named `name`, when its value is something other than `plain`.
static struct syntax_span_slice_pair_option cell_other(struct ast_attr_list written, struct slice name,
                                                       struct slice_list plain, struct slice why) {
    EACH_BACK (a, written) {
        if (!slice_equal(a->name, name))
            continue;
        if (cell_only_plain(&a->value, plain))
            return (struct syntax_span_slice_pair_option){};
        return (struct syntax_span_slice_pair_option){true, {expr_span(&a->value), why}};
    }
    return (struct syntax_span_slice_pair_option){};
}

// cell.rs:101-105
bool cell_worded(const struct ast_node *node) {
    if (inputs_hidden(node))
        return false;
    if (is_text(node))
        return true;
    struct ast_node_list_list lists = ast_node_child_lists(node);
    EACH (list, lists)
        EACH (c, *list)
            if (cell_worded(c))
                return true;
    return false;
}

// The parts of a row's `row` child (at the row's span) that a value-row lays out as its pair: the
// children of that row, each one's second child when it is a row of two.
static bool cell_pair(const struct ast_node *part, struct syntax_span span, struct ast_node_list *out) {
    if (part->kind != AST_NODE_ELEMENT || !slice_is(part->element.tag, "row")
        || !syntax_span_equal(part->element.span, span))
        return false;
    EACH (c, part->element.children) {
        if (inputs_hidden(c))
            continue;
        bool inner = c->kind == AST_NODE_ELEMENT && slice_is(c->element.tag, "row")
                     && syntax_span_equal(c->element.span, span) && c->element.children.count == 2;
        PUSH(out, ast_node_clone(inner ? &c->element.children.at[1] : c));
    }
    return true;
}

// cell.rs:109-201
bool cell_value_row(struct lower_cx *cx, const struct ast_node *row, struct ast_attr_list expanded,
                    struct slice *out, struct syntax_span_slice_pair *error) {
    if (row->kind != AST_NODE_ELEMENT)
        UNREACHABLE("a value-row is an element");
    const struct slice tag = row->element.tag;
    const struct syntax_span span = row->element.span;
    if (inputs_column_row(tag, expanded)) {
        *error = (struct syntax_span_slice_pair){span, TEXT("the row stacks its contents vertically")};
        return false;
    }
    struct syntax_span_slice_pair_option own = cell_own_layout(expanded);
    if (own.some) {
        *error = own.value;
        return false;
    }
    struct ast_node_list parts = cell_texts(cx, row->element.children);
    if (parts.count == 1 && pair_marked(&parts.at[0])) {
        *out = TEXT("the `dl` declares the title and value");
        return true;
    }
    // A view without a text can stand before the title, as a symbol does.
    bool artwork = true;
    for (uint32_t i = 0; i + 1 < parts.count; i++)
        if (cell_worded(&parts.at[i]))
            artwork = false;
    struct ast_node_list pair = {};
    if (parts.count && artwork && cell_pair(&parts.at[parts.count - 1], span, &pair)) {
        struct size_size_pair_option lines = cell_text_lines(pair);
        if (lines.some && lines.value.first == 2 && lines.value.second == 2) {
            *out = TEXT("the title and value are direct text children");
            return true;
        }
        if (lines.some && lines.value.first == 1 && lines.value.second == 2) {
            *out = TEXT("the row lays out one or two direct texts as a title and optional value");
            return true;
        }
    }
    struct ast_node_list flat = {};
    EACH (part, parts) {
        struct ast_node_list inner = {};
        if (cell_pair(part, span, &inner))
            EXTEND(&flat, inner);
        else
            PUSH(&flat, ast_node_clone(part));
    }
    uint32_t start = 0;
    while (start < flat.count && !cell_worded(&flat.at[start]))
        start++;
    uint32_t count = 0;
    for (uint32_t i = start; i < flat.count; i++) {
        const struct ast_node *child = &flat.at[i];
        struct size_size_pair_option lines = cell_text_lines(LIST_OF(struct ast_node_list, *child));
        bool text = lines.some && lines.value.first == 1 && lines.value.second == 1;
        if (count == 2) {
            *error = (struct syntax_span_slice_pair){
                ast_node_span(child), text ? TEXT("a value-row has only one value")
                                           : TEXT("only an accessory can follow the value of a value-row")};
            return false;
        }
        if (!text) {
            *error = (struct syntax_span_slice_pair){
                ast_node_span(child), TEXT("a value-row needs its title and value as direct text children or "
                                           "as the `dt` and `dd` of one `dl`")};
            return false;
        }
        count++;
    }
    *error = (struct syntax_span_slice_pair){
        span, count == 2 ? TEXT("its texts have a `flex` or `width` of their own")
                         : TEXT("a value-row needs both a title and a value")};
    return false;
}

// cell.rs:205-225
struct size_size_pair_option cell_text_lines(struct ast_node_list nodes) {
    size_t low = 0, high = 0;
    EACH (c, nodes) {
        if (is_text(c)) {
            if (!inputs_hidden(c)) {
                low++;
                high++;
            }
        } else if (c->kind == AST_NODE_WHEN || c->kind == AST_NODE_MATCH || c->kind == AST_NODE_MATCH_ARMS) {
            size_t min_arm = SIZE_MAX, max_arm = 0;
            struct ast_node_list_list lists = ast_node_child_lists(c);
            EACH (list, lists) {
                struct size_size_pair_option arm = cell_text_lines(*list);
                if (!arm.some)
                    return (struct size_size_pair_option){};
                if (arm.value.first < min_arm)
                    min_arm = arm.value.first;
                if (arm.value.second > max_arm)
                    max_arm = arm.value.second;
            }
            if (min_arm != SIZE_MAX) {
                low += min_arm;
                high += max_arm;
            }
        } else {
            return (struct size_size_pair_option){};
        }
    }
    return (struct size_size_pair_option){true, {low, high}};
}

// cell.rs:228-231
bool cell_one_line(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || inputs_hidden(node)
        || !inputs_column_row(node->element.tag, node->element.attrs))
        return false;
    struct size_size_pair_option lines = cell_text_lines(node->element.children);
    return lines.some && lines.value.first == 1 && lines.value.second == 1;
}

// cell.rs:236-239
bool cell_stacks(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || inputs_hidden(node)
        || !inputs_column_row(node->element.tag, node->element.attrs))
        return false;
    uint32_t shown = 0;
    EACH (c, node->element.children)
        if (!inputs_hidden(c))
            shown++;
    return shown >= 2;
}
