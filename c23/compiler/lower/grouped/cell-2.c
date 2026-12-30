// contract/lower/src/grouped/cell.rs
#include "../lower.h"

static struct expr cell_without_box(struct ast_attr_list attrs, struct grouped_class_rows class,
                                    bool (*is_box)(void *context, struct style_mask), void *context,
                                    struct expr fallback);

static bool cell_over_all(struct ast_node_list nodes,
                          bool (*f)(void *context, const struct ast_node *, struct ast_node *out,
                                    struct lower_error *error),
                          void *context, struct ast_node_list *out, struct lower_error *error);

static bool cell_row_box(void *context, struct style_mask written) {
    (void)context;
    return bars_authored_row_box(written, false);
}

static bool cell_subtitle_box(void *context, struct style_mask written) {
    (void)context;
    return bars_authored_subtitle_box(written);
}

// The padding that a written `value` leaves once its box is known to be present: `none` gives
// `fallback`, a literal gives `none`, a `?:` keeps each branch's own, and anything else keeps
// `fallback`.
static struct expr cell_absent(const struct expr *value, const struct expr *fallback) {
    switch (value->kind) {
    case EXPR_NONE:
        return expr_clone(fallback);
    case EXPR_TERNARY: {
        const struct expr *cond = value->ternary.condition;
        if (cond->kind == EXPR_BOOL)
            return cell_absent(cond->bool_.value ? value->ternary.yes : value->ternary.no, fallback);
        struct expr yes = cell_absent(value->ternary.yes, fallback);
        struct expr no = cell_absent(value->ternary.no, fallback);
        if (expr_equal(&yes, &no))
            return yes;
        return (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {BOX(expr_clone(cond)), BOX(yes), BOX(no), value->ternary.span}};
    }
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_SOME:
        return (struct expr){.kind = EXPR_NONE, .none = expr_span(fallback)};
    default:
        return expr_clone(fallback);
    }
}

// cell.rs:244-299
// Omit the sheet only where the box value is known to be present. Opaque expressions keep it:
// they may evaluate to `none`, which clears the kernel's written bit and restores the standard
// subtitle cell.
static struct expr cell_without_box(struct ast_attr_list attrs, struct grouped_class_rows class,
                                    bool (*is_box)(void *context, struct style_mask), void *context,
                                    struct expr fallback) {
    struct ast_attr_list own = grouped_class_rows_own(&class, attrs);
    struct slice_ast_attr_list_pair_option expanded = {};
    struct lower_error error = {};
    struct ast_attr_list classed = {};
    if (grouped_class_rows_expand(&class, own, &expanded, &error) && expanded.some)
        classed = expanded.value.second;
    // Resolve longhands before testing presence: an inline shorthand can
    // clear a class's corner, and a longhand can replace part of a shorthand.
    struct ast_attr_list chain = {};
    EACH (a, classed)
        PUSH(&chain, *a);
    EACH (a, own)
        PUSH(&chain, *a);
    struct style_mask seen = {};
    for (uint32_t i = chain.count; i-- > 0;) {
        const struct ast_attr *a = &chain.at[i];
        struct style_mask written = {};
        struct generated_style_id_list ids = valued_rows(a);
        EACH (id, ids) {
            if (!style_mask_has(seen, *id) && a->written)
                style_mask_set(&written, *id);
            style_mask_set(&seen, *id);
        }
        if (is_box(context, written))
            fallback = cell_absent(&a->value, &fallback);
    }
    return fallback;
}

// cell.rs:303-341
// A grouped row takes the cell's vertical padding unless it, or its
// subtitle column, is known to write a box.
struct ast_attr_list cell_row_padding(struct lower_cx *cx, struct ast_attr_list row,
                                      struct ast_node_list children, struct grouped_class_rows class,
                                      struct syntax_span span) {
    struct expr padding =
        cell_without_box(row, class, cell_row_box, nullptr, grouped_mv(TEXT("row-padding-block"), span));
    if (padding.kind == EXPR_NONE)
        return (struct ast_attr_list){};
    struct ast_node_list parts = cell_texts(cx, children);
    if (parts.count == 1 && parts.at[0].kind == AST_NODE_ELEMENT
        && slice_is(parts.at[0].element.tag, "column") && cell_lines(parts.at[0].element.children))
        padding = cell_without_box(parts.at[0].element.attrs, class, cell_subtitle_box, nullptr, padding);
    if (padding.kind == EXPR_NONE)
        return (struct ast_attr_list){};
    struct ast_attr_list out = {};
    PUSH(&out, grouped_attr(TEXT("padding-top"), expr_clone(&padding), span));
    PUSH(&out, grouped_attr(TEXT("padding-bottom"), padding, span));
    return out;
}

// cell.rs:345-366
// A subtitle-shaped column keeps its text spacing, and takes the cell's
// block padding unless it or its row is known to write a box.
struct ast_node cell_column(const struct ast_node *node, struct ast_attr_list row,
                            struct grouped_class_rows class) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    struct expr padding = cell_without_box(row, class, cell_row_box, nullptr,
                                           grouped_mv(TEXT("lines-padding-block"), node->element.span));
    padding = cell_without_box(node->element.attrs, class, cell_subtitle_box, nullptr, padding);
    return lines_subtitle(node, padding);
}

static bool cell_over_all(struct ast_node_list nodes,
                          bool (*f)(void *context, const struct ast_node *, struct ast_node *out,
                                    struct lower_error *error),
                          void *context, struct ast_node_list *out, struct lower_error *error) {
    EACH (node, nodes) {
        struct ast_node mapped = {};
        if (!cell_over(node, f, context, &mapped, error))
            return false;
        PUSH(out, mapped);
    }
    return true;
}

// cell.rs:370-470
// `node` with `f` applied to each element it is or holds through `if`,
// `for`, `match`, `let`, and `with style`.
bool cell_over(const struct ast_node *node,
               bool (*f)(void *context, const struct ast_node *, struct ast_node *out,
                         struct lower_error *error),
               void *context, struct ast_node *out, struct lower_error *error) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return f(context, node, out, error);
    case AST_NODE_WHEN: {
        struct ast_node_list then = {};
        struct ast_node_list otherwise = {};
        if (!cell_over_all(node->when.then, f, context, &then, error)
            || !cell_over_all(node->when.otherwise, f, context, &otherwise, error))
            return false;
        *out = (struct ast_node){
            .kind = AST_NODE_WHEN,
            .when = {node->when.tag, expr_clone(&node->when.cond), then, otherwise, node->when.span}};
        return true;
    }
    case AST_NODE_EACH: {
        struct ast_node_list body = {};
        if (!cell_over_all(node->each.body, f, context, &body, error))
            return false;
        *out = (struct ast_node){.kind = AST_NODE_EACH,
                                 .each = {node->each.tag, node->each.var, node->each.index,
                                          expr_clone(&node->each.list), expr_clone(&node->each.key), body,
                                          node->each.span}};
        return true;
    }
    case AST_NODE_MATCH: {
        struct ast_node_list some = {};
        struct ast_node_list none = {};
        if (!cell_over_all(node->match.some.second, f, context, &some, error)
            || !cell_over_all(node->match.none, f, context, &none, error))
            return false;
        *out = (struct ast_node){.kind = AST_NODE_MATCH,
                                 .match = {node->match.tag, expr_clone(&node->match.subject),
                                           (struct slice_ast_node_list_pair){node->match.some.first, some},
                                           none, node->match.span}};
        return true;
    }
    case AST_NODE_MATCH_ARMS: {
        struct view_match_arm_list arms = {};
        EACH (arm, node->match_arms.arms) {
            struct ast_node_list body = {};
            if (!cell_over_all(arm->body, f, context, &body, error))
                return false;
            PUSH(&arms, ((struct view_match_arm){match_pattern_clone(&arm->pattern), body, arm->span}));
        }
        struct outcome_subject *outcome = node->match_arms.outcome;
        *out = (struct ast_node){.kind = AST_NODE_MATCH_ARMS,
                                 .match_arms = {node->match_arms.tag, expr_clone(&node->match_arms.subject),
                                                outcome ? BOX(outcome_subject_clone(outcome)) : nullptr, arms,
                                                node->match_arms.span}};
        return true;
    }
    case AST_NODE_LET: {
        struct ast_node_list body = {};
        if (!cell_over_all(node->let.body, f, context, &body, error))
            return false;
        *out = (struct ast_node){.kind = AST_NODE_LET,
                                 .let = {node->let.name, expr_clone(&node->let.value), body, node->let.span}};
        return true;
    }
    case AST_NODE_WITH_STYLE: {
        struct ast_node_list body = {};
        if (!cell_over_all(node->with_style.body, f, context, &body, error))
            return false;
        *out = (struct ast_node){
            .kind = AST_NODE_WITH_STYLE,
            .with_style = {ast_attr_list_clone(node->with_style.attrs), body, node->with_style.span}};
        return true;
    }
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_SECTION:
    case AST_NODE_SLOT:
    case AST_NODE_HOLE:
        *out = ast_node_clone(node);
        return true;
    }
    UNREACHABLE("cell_over: a node kind without a case");
}

// The first stray among `nodes`, in order.
static struct stray_option cell_stray_first(struct ast_node_list nodes) {
    EACH (node, nodes) {
        struct stray_option found = cell_stray_label(node);
        if (found.some)
            return found;
    }
    return (struct stray_option){};
}

// The control flow `flow` wraps a stray, where the stray names no flow of its own yet.
static struct stray_option cell_stray_in(struct slice flow, struct stray_option found) {
    if (found.some && !found.value.flow.some)
        found.value.flow = (struct slice_option){true, flow};
    return found;
}

// cell.rs:481-515
// Whether `node` is or holds a `header` or `footer` among the rows.
struct stray_option cell_stray_label(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        if (slice_is(node->element.tag, "header") || slice_is(node->element.tag, "footer"))
            return (struct stray_option){true, {node->element.tag, node->element.span, {}}};
        return (struct stray_option){};
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_SECTION:
    case AST_NODE_SLOT:
    case AST_NODE_HOLE:
        return (struct stray_option){};
    case AST_NODE_WHEN: {
        struct stray_option found = cell_stray_first(node->when.then);
        if (!found.some)
            found = cell_stray_first(node->when.otherwise);
        return cell_stray_in(TEXT("if"), found);
    }
    case AST_NODE_EACH:
        return cell_stray_in(TEXT("for"), cell_stray_first(node->each.body));
    case AST_NODE_MATCH: {
        struct stray_option found = cell_stray_first(node->match.some.second);
        if (!found.some)
            found = cell_stray_first(node->match.none);
        return cell_stray_in(TEXT("match"), found);
    }
    case AST_NODE_MATCH_ARMS: {
        struct stray_option found = {};
        EACH (arm, node->match_arms.arms) {
            found = cell_stray_first(arm->body);
            if (found.some)
                break;
        }
        return cell_stray_in(TEXT("match"), found);
    }
    case AST_NODE_LET:
        return cell_stray_in(TEXT("let"), cell_stray_first(node->let.body));
    case AST_NODE_WITH_STYLE:
        return cell_stray_in(TEXT("with style"), cell_stray_first(node->with_style.body));
    }
    UNREACHABLE("cell_stray_label: a node kind without a case");
}
