// contract/lower/src/grouped/title.rs
#include "../lower.h"

static bool title_every_shown(struct ast_node_list nodes, bool (*ok)(void *context, const struct ast_node *),
                              void *context);
static bool title_any_shown(struct ast_node_list nodes, bool (*ok)(void *context, const struct ast_node *),
                            void *context);
static bool title_drawn(const struct ast_node *node);
bool title_titles(const struct ast_node *node);

// Whether `node` is an element with the tag `tag`.
static bool title_is_tag(const struct ast_node *node, const char *tag) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, tag);
}

static bool title_is_text(const struct ast_node *node) {
    return title_is_tag(node, "text") && !inputs_hidden(node);
}

static bool title_is_button(const struct ast_node *node) {
    return title_is_tag(node, "button") || title_is_tag(node, "link");
}

static bool title_text_ok(void *context, const struct ast_node *node) {
    (void)context;
    return title_is_text(node);
}

static bool title_input_or_symbol(void *context, const struct ast_node *node) {
    return title_is_tag(node, "input") || grouped_symbol(context, node).some;
}

static bool title_text_or_symbol(void *context, const struct ast_node *node) {
    return title_is_text(node) || grouped_symbol(context, node).some;
}

// Whether the attributes have one called `name`.
static bool title_named(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// Whether the button has a style of its own (bordered, filled), which makes it a control.
static bool title_styled(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "buttonStyle") || slice_is(a->name, "appearance"))
            return true;
    return false;
}

// Whether a node of the element's subtree is a link or a control of a fieldset.
static bool title_has_control(const struct ast_node *node) {
    struct ast_node_list self = LIST_OF(struct ast_node_list, *node);
    struct ast_node_ref_list walked = ast_node_walk(self);
    EACH (p, walked) {
        const struct ast_node *n = *p;
        if (n->kind == AST_NODE_ELEMENT
            && (slice_is(n->element.tag, "link") || fieldset_control(n->element.tag)))
            return true;
    }
    return false;
}

static bool title_drawn_ok(void *context, const struct ast_node *node) {
    (void)context;
    return title_drawn(node);
}

// Whether `node` is a picture, or a box of nothing but pictures.
static bool title_drawn(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    struct slice tag = node->element.tag;
    if (slice_in(tag, "image", "svg"))
        return true;
    return slice_in(tag, "view", "row", "column")
           && title_every_shown(node->element.children, title_drawn_ok, nullptr);
}

// Whether a tile has a width and a height and no control in it.
static bool title_tile(const struct ast_node *node, const struct grouped_class_rows *class) {
    struct ast_attr_list written = grouped_class_rows_written(class, node->element.attrs);
    return title_named(written, TEXT("width")) && title_named(written, TEXT("height"))
           && !title_has_control(node);
}

static bool title_leads_ok(void *context, const struct ast_node *node) {
    return title_leads(node, *(const struct grouped_class_rows *)context);
}

static bool title_symbol_missing_ok(void *context, const struct ast_node *node) {
    return !grouped_symbol(((const struct grouped_class_rows *)context)->cx, node).some;
}

// Whether an arm of an `if` shows exactly one node, and that node is a title.
static bool title_arm_titles(struct ast_node_list arm) {
    uint32_t shown = 0;
    const struct ast_node *first = nullptr;
    for (uint32_t i = 0; i < arm.count; i++) {
        if (inputs_hidden(&arm.at[i]))
            continue;
        if (!shown++)
            first = &arm.at[i];
    }
    return shown == 1 && title_titles(first);
}

// title.rs:20-44
struct size_option title_button(struct lower_cx *cx, struct ast_node_list children) {
    uint32_t at = 0;
    while (at < children.count && (inputs_hidden(&children.at[at]) || !title_is_button(&children.at[at])))
        at++;
    if (at == children.count)
        return (struct size_option){};
    bool before = title_every_shown(SUBLIST(children, 0, at), title_input_or_symbol, cx);
    struct slice tag = children.at[at].element.tag;
    struct ast_attr_list attrs = children.at[at].element.attrs;
    struct ast_node_list face = children.at[at].element.children;
    bool face_ok = title_any_shown(face, title_text_ok, nullptr)
                   && title_every_shown(face, title_text_or_symbol, cx) && !inputs_column_row(tag, attrs)
                   && !title_styled(attrs);
    bool value = title_any_shown(SUBLIST(children, at + 1, children.count), title_text_ok, nullptr);
    if (before && face_ok && value)
        return (struct size_option){true, at};
    return (struct size_option){};
}

// title.rs:47-54
// Whether every shown node of `nodes`, through each arm of an `if`, is `ok`.
static bool title_every_shown(struct ast_node_list nodes, bool (*ok)(void *context, const struct ast_node *),
                              void *context) {
    EACH (c, nodes) {
        if (inputs_hidden(c))
            continue;
        if (c->kind == AST_NODE_WHEN) {
            if (!title_every_shown(c->when.then, ok, context)
                || !title_every_shown(c->when.otherwise, ok, context))
                return false;
        } else if (!ok(context, c)) {
            return false;
        }
    }
    return true;
}

// title.rs:57-64
// Whether some shown node of `nodes`, in some arm of an `if`, is `ok`.
static bool title_any_shown(struct ast_node_list nodes, bool (*ok)(void *context, const struct ast_node *),
                            void *context) {
    EACH (c, nodes) {
        if (inputs_hidden(c))
            continue;
        if (c->kind == AST_NODE_WHEN) {
            if (title_any_shown(c->when.then, ok, context) || title_any_shown(c->when.otherwise, ok, context))
                return true;
        } else if (ok(context, c)) {
            return true;
        }
    }
    return false;
}

// title.rs:71-86
struct ast_node title_face(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    struct syntax_span at = node->element.span;
    return grouped_with(
        node,
        LIST_OF(struct ast_attr_list, grouped_s(TEXT("button-context"), TEXT("grouped-list row title"), at),
                grouped_attr(TEXT("flex-grow"), grouped_mv(TEXT("button-title-grow"), at), at),
                grouped_n(TEXT("min-width"), 0.0, at), grouped_s(TEXT("align-items"), TEXT("center"), at),
                grouped_m(TEXT("text-align"), TEXT("title-button-align"), at)));
}

// title.rs:103-109
enum title_follow title_follow_on(struct slice_option platform, struct slice style) {
    if (!platform.some || slice_in(platform.value, "ios", "web"))
        return TITLE_FOLLOW_ARTWORK;
    if (slice_is(platform.value, "macos") && slice_is(style, "plain"))
        return TITLE_FOLLOW_LEADING;
    return TITLE_FOLLOW_NEVER;
}

// title.rs:115-129
struct size_option title_line_start(struct ast_node_list children, struct grouped_class_rows class) {
    if (class.follow == TITLE_FOLLOW_NEVER)
        return (struct size_option){};
    bool follows = false;
    for (uint32_t k = 0; k < children.count; k++) {
        struct ast_node *child = &children.at[k];
        if (inputs_hidden(child))
            continue;
        struct ast_node_list one = {child, 1, 1};
        if (!title_every_shown(one, title_leads_ok, &class))
            return follows && title_titles(child) ? (struct size_option){true, k} : (struct size_option){};
        follows |=
            class.follow == TITLE_FOLLOW_LEADING || title_any_shown(one, title_symbol_missing_ok, &class);
    }
    return (struct size_option){};
}

// title.rs:133-157
bool title_leads(const struct ast_node *node, struct grouped_class_rows class) {
    if (title_drawn(node))
        return true;
    return node->kind == AST_NODE_ELEMENT && slice_in(node->element.tag, "view", "row", "column")
           && title_tile(node, &class);
}

// title.rs:160-184
bool title_titles(const struct ast_node *node) {
    if (node->kind == AST_NODE_WHEN)
        return title_arm_titles(node->when.then) && title_arm_titles(node->when.otherwise);
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    struct slice tag = node->element.tag;
    if (slice_is(tag, "text"))
        return true;
    if (!inputs_column_row(tag, node->element.attrs) || !slice_in(tag, "view", "row", "column"))
        return false;
    EACH (c, node->element.children) {
        struct size_size_pair_option lines = cell_text_lines((struct ast_node_list){c, 1, 1});
        if (lines.some && lines.value.first > 0)
            return true;
    }
    return false;
}

// title.rs:187-199
struct ast_node title_starts_line(const struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT) {
        struct syntax_span at = node->element.span;
        struct expr separator = {.kind = EXPR_BOOL, .bool_ = {false, at}};
        return grouped_with(
            node, LIST_OF(struct ast_attr_list, grouped_attr(TEXT("grouped-row-separator"), separator, at)));
    }
    struct ast_node out = ast_node_clone(node);
    struct ast_node_list_mut_list arms = ast_node_child_lists_mut(&out);
    EACH (arm, arms) {
        struct ast_node_list *list = *arm;
        for (uint32_t i = 0; i < list->count; i++) {
            if (!inputs_hidden(&list->at[i]))
                list->at[i] = title_starts_line(&list->at[i]);
        }
    }
    return out;
}
