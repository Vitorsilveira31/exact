// contract/lower/src/grouped/actions.rs
#include "../lower.h"

static bool is_text(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "text");
}

static bool has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static bool has_child_element(struct ast_node_list children, struct slice tag) {
    EACH (n, children)
        if (n->kind == AST_NODE_ELEMENT && slice_equal(n->element.tag, tag))
            return true;
    return false;
}

// The last child a row shows.
static const struct ast_node *last_shown(struct ast_node_list nodes) {
    EACH_BACK (c, nodes)
        if (!inputs_hidden(c))
            return c;
    return nullptr;
}

// actions.rs:18-29
struct ast_attr_option actions_mark(bool button, bool acting, struct syntax_span span) {
    if (!button)
        return (struct ast_attr_option){};
    struct ast_attr attr = {
        .name = ACTION_MARK, .value = {EXPR_BOOL, .bool_ = {acting, span}}, .span = span, .written = IMPLIED};
    return (struct ast_attr_option){true, attr};
}

// actions.rs:32-40
struct bool_option actions_said(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_equal(a->name, ACTION_MARK))
            return a->value.kind == EXPR_BOOL ? (struct bool_option){true, a->value.bool_.value}
                                              : (struct bool_option){};
    return (struct bool_option){};
}

// actions.rs:42-52
bool actions_action_cell(struct lower_cx *cx, struct ast_node_list children) {
    const struct ast_node *shown[2] = {};
    uint32_t count = 0;
    EACH (c, children) {
        if (inputs_hidden(c) || count_is(c))
            continue;
        if (count < 2)
            shown[count] = c;
        count++;
    }
    if (count == 1)
        return is_text(shown[0]);
    if (count == 2)
        return actions_leading(cx, shown[0]) && is_text(shown[1]);
    return false;
}

// The branch of an `if` that shows one symbol or nothing, for `actions_leading`.
static bool leading_branch(struct lower_cx *cx, struct ast_node_list branch) {
    const struct ast_node *one = nullptr;
    uint32_t count = 0;
    EACH (c, branch) {
        if (inputs_hidden(c))
            continue;
        one = c;
        count++;
    }
    if (count == 0)
        return true;
    return count == 1 && actions_leading(cx, one);
}

// actions.rs:56-70
bool actions_leading(struct lower_cx *cx, const struct ast_node *node) {
    if (node->kind == AST_NODE_WHEN)
        return leading_branch(cx, node->when.then) && leading_branch(cx, node->when.otherwise);
    struct slice_option apple = grouped_symbol(cx, node);
    return apple.some && !grouped_accessory(apple.value).some;
}

// The chevron test of the closure `disclosure` passes to `cell_over`, which takes its context.
static bool chevron_callback(void *context, const struct ast_node *node) {
    return actions_chevron(context, node);
}

// actions.rs:116-118
bool actions_chevron(struct lower_cx *cx, const struct ast_node *arg1) {
    struct slice_option apple = grouped_symbol(cx, arg1);
    if (!apple.some)
        return false;
    struct slice_option mark = grouped_accessory(apple.value);
    return mark.some && slice_is(mark.value, "disclosure");
}

// The chevron test of one branch of an `if` in `actions_ends_in`: `Some(true)` for a branch that
// shows one chevron-ending row, `Some(false)` for one that shows nothing, `None` otherwise.
static struct bool_option ends_in_branch(struct ast_node_list branch,
                                         bool (*chevron)(void *context, const struct ast_node *),
                                         void *context) {
    const struct ast_node *one = nullptr;
    uint32_t count = 0;
    EACH (c, branch) {
        if (inputs_hidden(c))
            continue;
        one = c;
        count++;
    }
    if (count == 0)
        return (struct bool_option){true, false};
    if (count == 1 && actions_ends_in(one, chevron, context))
        return (struct bool_option){true, true};
    return (struct bool_option){};
}

// actions.rs:122-142
bool actions_ends_in(const struct ast_node *node, bool (*chevron)(void *context, const struct ast_node *),
                     void *context) {
    if (node->kind != AST_NODE_WHEN)
        return chevron(context, node);
    struct bool_option then = ends_in_branch(node->when.then, chevron, context);
    struct bool_option otherwise = ends_in_branch(node->when.otherwise, chevron, context);
    return then.some && otherwise.some && (then.value || otherwise.value);
}

// The visit of `actions_disclosure`: the chevron, or a link that ends in one, takes the ink.
static bool disclosure_visit(void *context, const struct ast_node *el, struct ast_node *out,
                             struct lower_error *error) {
    (void)error;
    struct lower_cx *cx = context;
    bool inked = false;
    EACH (a, el->element.attrs)
        inked |= slice_equal(a->name, format("{}color", GROUPED_MARK));
    const struct syntax_span span = el->element.span;
    struct ast_attr_list sheet = {};
    if (actions_chevron(cx, el) && !inked) {
        PUSH(&sheet, grouped_s(TEXT("color"), TERTIARY, span));
    } else if (slice_is(el->element.tag, "link")) {
        const struct ast_node *last = last_shown(el->element.children);
        if (last && actions_ends_in(last, chevron_callback, cx))
            PUSH(&sheet, grouped_s(TEXT("color"), GROUPED_LABEL, span));
    }
    struct ast_node result = grouped_with(el, sheet);
    if (result.kind == AST_NODE_ELEMENT) {
        struct ast_node_list children = {};
        EACH (c, result.element.children)
            PUSH(&children, actions_disclosure(cx, c));
        result.element.children = children;
    }
    *out = result;
    return true;
}

// actions.rs:80-113
struct ast_node actions_disclosure(struct lower_cx *cx, const struct ast_node *node) {
    struct ast_node result = {};
    struct lower_error error = {};
    if (!cell_over(node, disclosure_visit, cx, &result, &error))
        return ast_node_clone(node);
    return result;
}

// actions.rs:146-161
struct slice actions_disclosure_source(struct lower_cx *cx, struct ast_node_list children,
                                       struct syntax_span row) {
    const struct ast_node *last = last_shown(children);
    if (!last)
        return TEXT("none");
    if (!actions_ends_in(last, chevron_callback, cx))
        return TEXT("none");
    if (syntax_span_equal(ast_node_span(last), row))
        return TEXT("automatic");
    return TEXT("authored");
}

// actions.rs:165-213
struct ast_node_option actions_setting_row(struct grouped_class_rows class, const struct ast_node *node) {
    struct lower_cx *cx = class.cx;
    if (node->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    const struct slice tag = node->element.tag;
    const struct syntax_span span = node->element.span;
    bool disclosure = slice_is(tag, "link") && has_attr(node->element.attrs, TEXT("href"))
                      && (actions_action_cell(cx, node->element.children) || pair_ends(node, class));
    bool setting = slice_is(tag, "label")
                   || (slice_is(tag, "row") && has_child_element(node->element.children, TEXT("label")));
    if (!disclosure && !(setting && cx && cx->ios_target))
        return (struct ast_node_option){};
    struct ast_node row = ast_node_clone(node);
    if (disclosure) {
        struct ast_node chevron = {
            .kind = AST_NODE_ELEMENT,
            .element = {.tag = TEXT("image"),
                        .positional =
                            LIST_OF(struct expr_list,
                                    (struct expr){EXPR_STR, .str = {TEXT("symbol:forward-chevron"), span}}),
                        .attrs = LIST_OF(struct ast_attr_list,
                                         (struct ast_attr){.name = TEXT("alt"),
                                                           .value = {EXPR_STR, .str = {TEXT(""), span}},
                                                           .span = span,
                                                           .written = false}),
                        .span = span,
                        .instance = node->element.instance},
        };
        PUSH(&row.element.children, chevron);
    } else {
        inputs_automatic_switch(&row.element.children, slice_is(tag, "label"));
    }
    return (struct ast_node_option){true, row};
}
