// contract/lower/src/grouped/lines.rs
#include "../lower.h"

// The `keep` of `stack_lines`: a size or colour the stack's author wrote is kept for the lines.
struct lines_keep {
    bool size, colour;
};

// lines.rs:90-95
static bool lines_keep_attr(const struct lines_keep *keep, const struct ast_attr *a) {
    struct slice rest;
    if (!slice_strip_prefix(a->name, GROUPED_MARK, &rest))
        return true;
    if (slice_is(rest, "font-size"))
        return keep->size;
    if (slice_is(rest, "color"))
        return keep->colour;
    return true;
}

// lines.rs:81-86
static bool lines_says(struct ast_attr_list own, struct slice_list names) {
    EACH (a, own)
        if (slice_list_has(names, a->name) || slice_in(a->name, "class", "className", "style"))
            return true;
    return false;
}

static struct count lines_known(size_t n) {
    return (struct count){COUNT_KNOWN, .known = n};
}

static struct expr lines_size(bool title, struct syntax_span at) {
    return (struct expr){EXPR_STR, .str = {title ? GROUPED_BODY : SUBHEADLINE, at}};
}

// A title inherits the row's tint and authored colour, as the unconditional first line does by
// writing no colour.
static struct expr lines_colour(bool title, struct syntax_span at) {
    return (struct expr){EXPR_STR, .str = {title ? TEXT("inherit") : SECONDARY, at}};
}

// `choose` of the Rust: the value `yes` where the condition holds, `no` where it does not.
static struct expr lines_choose(const struct expr *condition, struct expr yes, struct expr no,
                                struct syntax_span at) {
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(condition)), BOX(yes), BOX(no), at}};
}

// lines.rs:96-177, the nested `line`: a text takes the subheadline style unless it is the first
// shown text.
static struct ast_node lines_line(const struct ast_node *c, struct count *texts,
                                  const struct lines_keep *keep) {
    if (c->kind == AST_NODE_WHEN) {
        struct count start = lines_known(count_low(texts));
        *texts = count_clone(&start);
        struct ast_node_list then = {};
        EACH (n, c->when.then)
            PUSH(&then, lines_line(n, texts, keep));
        struct count after = *texts;
        *texts = count_clone(&start);
        struct ast_node_list otherwise = {};
        EACH (n, c->when.otherwise)
            PUSH(&otherwise, lines_line(n, texts, keep));
        struct count now = count_clone(texts);
        if (after.kind != COUNT_KNOWN || now.kind != COUNT_KNOWN) {
            size_t low = count_low(&after), other = count_low(&now);
            *texts = lines_known(low < other ? low : other);
        } else if (after.known == now.known) {
            *texts = lines_known(now.known);
        } else {
            *texts = (struct count){COUNT_COND, .cond = {expr_clone(&c->when.cond), after.known, now.known}};
        }
        return (struct ast_node){AST_NODE_WHEN, .when = {
                                                    .tag = c->when.tag,
                                                    .cond = expr_clone(&c->when.cond),
                                                    .then = then,
                                                    .otherwise = otherwise,
                                                    .span = c->when.span,
                                                }};
    }
    // A `match` has no condition to choose by: its arms count the fewer, as `part` counts them.
    if (c->kind == AST_NODE_MATCH) {
        struct count start = lines_known(count_low(texts));
        *texts = count_clone(&start);
        struct ast_node_list arm = {};
        EACH (n, c->match.some.second)
            PUSH(&arm, lines_line(n, texts, keep));
        struct count after = *texts;
        *texts = count_clone(&start);
        struct ast_node_list none = {};
        EACH (n, c->match.none)
            PUSH(&none, lines_line(n, texts, keep));
        size_t low = count_low(&after), other = count_low(texts);
        *texts = lines_known(low < other ? low : other);
        return (struct ast_node){AST_NODE_MATCH, .match = {
                                                     .tag = c->match.tag,
                                                     .subject = expr_clone(&c->match.subject),
                                                     .some = {c->match.some.first, arm},
                                                     .none = none,
                                                     .span = c->match.span,
                                                 }};
    }
    if (c->kind == AST_NODE_ELEMENT && slice_is(c->element.tag, "text") && !inputs_hidden(c)) {
        struct syntax_span at = c->element.span;
        struct count now = count_clone(texts);
        struct ast_attr_list sheet = {};
        struct count next = {};
        if (now.kind == COUNT_KNOWN && now.known == 0) {
            next = lines_known(1);
        } else if (now.kind == COUNT_KNOWN) {
            PUSH(&sheet, grouped_s(TEXT("font-size"), SUBHEADLINE, at));
            PUSH(&sheet, grouped_s(TEXT("color"), SECONDARY, at));
            next = lines_known(now.known + 1);
        } else {
            size_t a = now.cond.second, b = now.cond.third;
            const struct expr *condition = &now.cond.first;
            PUSH(&sheet,
                 grouped_attr(TEXT("font-size"),
                              lines_choose(condition, lines_size(a == 0, at), lines_size(b == 0, at), at),
                              at));
            PUSH(&sheet,
                 grouped_attr(TEXT("color"),
                              lines_choose(condition, lines_colour(a == 0, at), lines_colour(b == 0, at), at),
                              at));
            next = (struct count){COUNT_COND, .cond = {expr_clone(condition), a + 1, b + 1}};
        }
        *texts = next;
        RETAIN(item, &sheet, lines_keep_attr(keep, item));
        return grouped_with(c, sheet);
    }
    return ast_node_clone(c);
}

// lines.rs:15-41
struct ast_node lines_stack_of_lines(const struct ast_node *node, struct ast_attr_list sheet) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    struct ast_node_list lines = lines_stack_lines(node->element.children, node->element.attrs);
    struct ast_node out = grouped_with(node, sheet);
    if (out.kind == AST_NODE_ELEMENT)
        out.element.children = lines;
    return out;
}

// lines.rs:46-77
struct ast_node lines_subtitle(const struct ast_node *node, struct expr padding) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    struct syntax_span at = node->element.span;
    struct ast_node_list parts = lines_stack_lines(node->element.children, node->element.attrs);
    struct ast_attr_list rows = {};
    PUSH(&rows, grouped_n(TEXT("flex-grow"), 1.0, at));
    PUSH(&rows, grouped_n(TEXT("min-width"), 0.0, at));
    PUSH(&rows, grouped_attr(TEXT("padding-top"), expr_clone(&padding), at));
    PUSH(&rows, grouped_attr(TEXT("padding-bottom"), padding, at));
    PUSH(&rows, grouped_m(TEXT("row-gap"), TEXT("subtitle-gap"), at));
    RETAIN(item, &rows, item->value.kind != EXPR_NONE);
    EXTEND(&rows, ast_attr_list_clone(node->element.attrs));
    return (struct ast_node){AST_NODE_ELEMENT, .element = {
                                                   .tag = node->element.tag,
                                                   .positional = expr_list_clone(node->element.positional),
                                                   .attrs = rows,
                                                   .children = parts,
                                                   .span = at,
                                                   .instance = node->element.instance,
                                               }};
}

// lines.rs:83-186
struct ast_node_list lines_stack_lines(struct ast_node_list children, struct ast_attr_list own) {
    struct lines_keep keep = {
        .size = !lines_says(own, LIST_OF(struct slice_list, TEXT("font"), TEXT("font-size"))),
        .colour = !lines_says(own, LIST_OF(struct slice_list, TEXT("color"))),
    };
    struct count texts = lines_known(0);
    struct ast_node_list out = {};
    EACH (c, children)
        PUSH(&out, lines_line(c, &texts, &keep));
    return out;
}
