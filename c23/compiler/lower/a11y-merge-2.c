// contract/lower/src/a11y_merge.rs
#include "lower.h"

static struct a11y_visibility a11y_merge_combine_visibility(struct a11y_visibility acc,
                                                            struct a11y_visibility next,
                                                            struct syntax_span span);

static struct expr a11y_text(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

static struct expr a11y_ident(struct slice name, struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

static struct expr a11y_empty(struct expr value, struct syntax_span span) {
    return (struct expr){EXPR_BINARY,
                         .binary = {BIN_OP_EQ, BOX(value), BOX(a11y_text(TEXT(""), span)), span}};
}

static struct expr a11y_let(struct slice name, struct expr value, struct expr body, struct syntax_span span) {
    return (struct expr){EXPR_LET, .let = {name, BOX(value), BOX(body), span}};
}

static struct expr a11y_ternary(struct expr condition, struct expr yes, struct expr no,
                                struct syntax_span span) {
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), span}};
}

static struct expr a11y_template(struct template_part_list parts, struct syntax_span span) {
    return (struct expr){EXPR_TEMPLATE, .template = {parts, span}};
}

static struct template_part a11y_text_part(struct slice text) {
    return (struct template_part){TEMPLATE_PART_TEXT, .text = text};
}

static struct template_part a11y_expr_part(struct expr value) {
    return (struct template_part){TEMPLATE_PART_EXPR, .expr = value};
}

// The value of an option, or the empty text when it is `None`.
static struct expr a11y_or_empty(struct expr_option option, struct syntax_span span) {
    return option.some ? option.value : a11y_text(TEXT(""), span);
}

// a11y_merge.rs:366-392
bool a11y_merge_extract_match(struct ast_node *node, struct slice_expr_option_map_option templates,
                              struct expr_option *out, struct lower_error *error) {
    if (node->kind != AST_NODE_MATCH)
        UNREACHABLE("called for an optional match");
    struct syntax_span span = node->match.span;
    struct expr_option s = {}, n = {};
    TRY(a11y_merge_extract_nodes(&node->match.some.second, span, templates, &s, error));
    TRY(a11y_merge_extract_nodes(&node->match.none, span, templates, &n, error));
    if (!s.some && !n.some) {
        *out = (struct expr_option){};
        return true;
    }
    *out = (struct expr_option){true,
                                {EXPR_MATCH, .match = {
                                                 .subject = BOX(expr_clone(&node->match.subject)),
                                                 .var = node->match.some.first,
                                                 .some = BOX(a11y_or_empty(s, span)),
                                                 .none = BOX(a11y_or_empty(n, span)),
                                                 .span = span,
                                             }}};
    return true;
}

// a11y_merge.rs:394-430
bool a11y_merge_extract_match_arms(struct ast_node *node, struct slice_expr_option_map_option templates,
                                   struct expr_option *out, struct lower_error *error) {
    if (node->kind != AST_NODE_MATCH_ARMS)
        UNREACHABLE("called for `match`");
    struct syntax_span span = node->match_arms.span;
    bool any = false;
    struct enum_match_arm_list expr_arms = {};
    EACH (arm, node->match_arms.arms) {
        struct expr_option extracted = {};
        TRY(a11y_merge_extract_nodes(&arm->body, arm->span, templates, &extracted, error));
        if (extracted.some)
            any = true;
        PUSH(&expr_arms,
             {match_pattern_clone(&arm->pattern), a11y_or_empty(extracted, arm->span), arm->span});
    }
    if (!any) {
        *out = (struct expr_option){};
        return true;
    }
    *out = (struct expr_option){
        true,
        {EXPR_ENUM_MATCH,
         .enum_match = {
             .subject = BOX(expr_clone(&node->match_arms.subject)),
             .outcome =
                 node->match_arms.outcome ? BOX(outcome_subject_clone(node->match_arms.outcome)) : nullptr,
             .arms = expr_arms,
             .span = span,
         }}};
    return true;
}

// a11y_merge.rs:432-454
bool a11y_merge_extract_let(struct ast_node *node, struct slice_expr_option_map_option templates,
                            struct expr_option *out, struct lower_error *error) {
    if (node->kind != AST_NODE_LET)
        UNREACHABLE("called for `let`");
    struct syntax_span span = node->let.span;
    struct expr_option inner = {};
    TRY(a11y_merge_extract_nodes(&node->let.body, span, templates, &inner, error));
    if (!inner.some) {
        *out = (struct expr_option){};
        return true;
    }
    *out = (struct expr_option){true,
                                {EXPR_LET, .let = {
                                               .name = node->let.name,
                                               .value = BOX(expr_clone(&node->let.value)),
                                               .body = BOX(inner.value),
                                               .span = span,
                                           }}};
    return true;
}

// a11y_merge.rs:456-481
bool a11y_merge_extract_use(struct ast_node *node, struct slice_expr_option_map_option templates,
                            struct expr_option *out, struct lower_error *error) {
    if (node->kind != AST_NODE_USE)
        UNREACHABLE("called for a component");
    struct syntax_span span = node->use.span;
    if (templates.some) {
        const struct expr_option *tmpl = slice_expr_option_map_get(templates.value, node->use.name);
        if (tmpl && tmpl->some) {
            struct slice_expr_map arg_map = {};
            EACH (a, node->use.args)
                slice_expr_map_put(&arg_map, a->name, expr_clone(&a->value));
            struct expr substituted = subst_values(&tmpl->value, arg_map);
            struct expr_option child = {};
            TRY(a11y_merge_extract_nodes(&node->use.children, span, templates, &child, error));
            if (child.some) {
                *out = a11y_merge_join_parts(LIST_OF(struct expr_list, substituted, child.value), span);
                return true;
            }
            *out = (struct expr_option){true, substituted};
            return true;
        }
    }
    return a11y_merge_extract_nodes(&node->use.children, span, templates, out, error);
}

// a11y_merge.rs:483-490
bool a11y_merge_refuse_each(const struct ast_node *node, struct expr_option *out, struct lower_error *error) {
    (void)out;
    struct slice message = ast_node_is_keyed_use(node)
                               ? TEXT("To label a parent of a call with `key=`, replace `a11y-merge=true` "
                                      "with an explicit `aria-label=`.")
                               : TEXT("`a11y-merge=true` cannot merge across a `for` loop: provide an "
                                      "explicit `aria-label=` instead");
    return error_err(TEXT("lower-a11y-merge-dynamic-list"), message, ast_node_span(node), error);
}

// a11y_merge.rs:493-500
bool a11y_merge_extract_nodes_readonly(struct ast_node_list *nodes, struct syntax_span span,
                                       struct slice_expr_option_map_option templates, struct expr_option *out,
                                       struct lower_error *error) {
    struct ast_node_list cloned = ast_node_list_clone(*nodes);
    return a11y_merge_extract_nodes(&cloned, span, templates, out, error);
}

// a11y_merge.rs:511-542
struct a11y_visibility a11y_merge_a11y_visibility(struct ast_attr_list attrs) {
    struct a11y_visibility state = {A11Y_VISIBILITY_VISIBLE};
    EACH (a, attrs) {
        const struct expr *value = a11y_merge_untyped(&a->value);
        struct a11y_visibility next;
        if (slice_is(a->name, "aria-hidden")) {
            if (value->kind == EXPR_BOOL)
                next = (struct a11y_visibility){value->bool_.value ? A11Y_VISIBILITY_HIDDEN
                                                                   : A11Y_VISIBILITY_VISIBLE};
            else if (value->kind == EXPR_STR)
                next = (struct a11y_visibility){slice_is(value->str.text, "true") ? A11Y_VISIBILITY_HIDDEN
                                                                                  : A11Y_VISIBILITY_VISIBLE};
            else
                next = (struct a11y_visibility){
                    A11Y_VISIBILITY_CONDITIONAL,
                    .conditional = {EXPR_UNARY, .unary = {UN_OP_NOT, BOX(expr_clone(value)), a->span}}};
        } else if (slice_is(a->name, "display")) {
            if (value->kind == EXPR_STR)
                next = (struct a11y_visibility){slice_is(value->str.text, "none") ? A11Y_VISIBILITY_HIDDEN
                                                                                  : A11Y_VISIBILITY_VISIBLE};
            else
                next = (struct a11y_visibility){
                    A11Y_VISIBILITY_CONDITIONAL,
                    .conditional = {EXPR_BINARY, .binary = {BIN_OP_NE, BOX(expr_clone(value)),
                                                            BOX(a11y_text(TEXT("none"), a->span)), a->span}}};
        } else {
            continue;
        }
        state = a11y_merge_combine_visibility(state, next, a->span);
    }
    return state;
}

// a11y_merge.rs:545-550
const struct expr *a11y_merge_untyped(const struct expr *value) {
    while (value->kind == EXPR_TYPED)
        value = value->typed.value;
    return value;
}

// a11y_merge.rs:552-560
static struct a11y_visibility a11y_merge_combine_visibility(struct a11y_visibility acc,
                                                            struct a11y_visibility next,
                                                            struct syntax_span span) {
    if (acc.kind == A11Y_VISIBILITY_HIDDEN || next.kind == A11Y_VISIBILITY_HIDDEN)
        return (struct a11y_visibility){A11Y_VISIBILITY_HIDDEN};
    if (acc.kind == A11Y_VISIBILITY_VISIBLE)
        return next;
    if (next.kind == A11Y_VISIBILITY_VISIBLE)
        return acc;
    return (struct a11y_visibility){A11Y_VISIBILITY_CONDITIONAL,
                                    .conditional = {EXPR_BINARY, .binary = {BIN_OP_AND, BOX(acc.conditional),
                                                                            BOX(next.conditional), span}}};
}

static bool a11y_press(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "press"))
            return true;
    return false;
}

// Whether a descendant of the children is pressable or a control, or a use that may be one.
static bool a11y_keeps(struct ast_node_list children) {
    struct ast_node_ref_list nodes = ast_node_walk(children);
    EACH (n, nodes) {
        if ((*n)->kind == AST_NODE_USE)
            return true;
        if ((*n)->kind == AST_NODE_ELEMENT
            && (a11y_press((*n)->element.attrs) || names_kind((*n)->element.tag, (*n)->element.attrs).some))
            return true;
    }
    return false;
}

// a11y_merge.rs:565-587
void a11y_merge_mark_aria_hidden(struct ast_attr_list *attrs, struct ast_node_list children,
                                 struct syntax_span span) {
    bool keeps = a11y_press(*attrs) || a11y_keeps(children);
    struct ast_attr *found = nullptr;
    EACH (a, *attrs)
        if (slice_is(a->name, "aria-hidden")) {
            found = a;
            break;
        }
    if (!found) {
        PUSH(attrs, {.name = TEXT("aria-hidden"),
                     .value = a11y_text(TEXT("true"), span),
                     .span = span,
                     .written = false});
        return;
    }
    const struct expr *value = a11y_merge_untyped(&found->value);
    if (value->kind == EXPR_BOOL || value->kind == EXPR_STR || keeps)
        return;
    found->value = a11y_text(TEXT("true"), span);
}

// a11y_merge.rs:589-594
struct expr a11y_merge_as_string_expr(const struct expr *e, struct syntax_span span) {
    if (e->kind == EXPR_STR || e->kind == EXPR_TEMPLATE)
        return expr_clone(e);
    struct template_part_list parts = {};
    PUSH(&parts, {TEMPLATE_PART_EXPR, .expr = expr_clone(e)});
    return a11y_template(parts, span);
}

// a11y_merge.rs:597-606
struct expr_option a11y_merge_join_parts(struct expr_list parts, struct syntax_span span) {
    struct expr_option out = {};
    EACH (e, parts) {
        if (e->kind == EXPR_STR && e->str.text.length == 0)
            continue;
        if (out.some)
            out.value = a11y_merge_join_two(out.value, *e, TEXT(", "), span);
        else
            out = (struct expr_option){true, *e};
    }
    return out;
}

// a11y_merge.rs:608-721
struct expr a11y_merge_join_two(struct expr left, struct expr right, struct slice separator,
                                struct syntax_span span) {
    if (left.kind == EXPR_STR && left.str.text.length == 0)
        return right;
    if (right.kind == EXPR_STR && right.str.text.length == 0)
        return left;
    if (left.kind == EXPR_STR && right.kind == EXPR_STR)
        return a11y_text(format("{}{}{}", left.str.text, separator, right.str.text), span);
    if (left.kind == EXPR_STR) {
        // Left is statically non-empty; guard only right against `""`.
        struct slice r_name = TEXT("__a11y_r");
        struct expr r_ref = a11y_ident(r_name, span);
        struct expr joined = a11y_template(LIST_OF(struct template_part_list,
                                                   a11y_text_part(format("{}{}", left.str.text, separator)),
                                                   a11y_expr_part(r_ref)),
                                           span);
        return a11y_let(r_name, right, a11y_ternary(a11y_empty(r_ref, span), left, joined, span), span);
    }
    if (right.kind == EXPR_STR) {
        // Right is statically non-empty; guard only left against `""`.
        struct slice l_name = TEXT("__a11y_l");
        struct expr l_ref = a11y_ident(l_name, span);
        struct expr joined = a11y_template(LIST_OF(struct template_part_list, a11y_expr_part(l_ref),
                                                   a11y_text_part(format("{}{}", separator, right.str.text))),
                                           span);
        return a11y_let(l_name, left, a11y_ternary(a11y_empty(l_ref, span), right, joined, span), span);
    }
    // Both may be dynamically empty: bind each once.
    struct slice l_name = TEXT("__a11y_l");
    struct slice r_name = TEXT("__a11y_r");
    struct expr l_ref = a11y_ident(l_name, span);
    struct expr r_ref = a11y_ident(r_name, span);
    struct expr joined = a11y_template(LIST_OF(struct template_part_list, a11y_expr_part(l_ref),
                                               a11y_text_part(separator), a11y_expr_part(r_ref)),
                                       span);
    struct expr inner = a11y_ternary(a11y_empty(l_ref, span), r_ref,
                                     a11y_ternary(a11y_empty(r_ref, span), l_ref, joined, span), span);
    return a11y_let(l_name, left, a11y_let(r_name, right, inner, span), span);
}
