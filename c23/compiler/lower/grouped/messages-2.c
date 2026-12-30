// contract/lower/src/grouped/messages.rs
#include "../lower.h"

// Whether a `header` or `footer` chain's node owns a declaration in one of its arms.
static bool owns_declaration(struct ast_node_list nodes, struct u32_u8_pair_set declaration_arms) {
    struct ast_node_ref_list refs = ast_node_walk(nodes);
    EACH (n, refs) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_WHEN && node->kind != AST_NODE_MATCH)
            continue;
        uint32_t tag = node->kind == AST_NODE_WHEN ? node->when.tag : node->match.tag;
        if (u32_u8_pair_set_has(declaration_arms, (struct u32_u8_pair){tag, 0})
            || u32_u8_pair_set_has(declaration_arms, (struct u32_u8_pair){tag, 1}))
            return true;
    }
    return false;
}

// Fold the words of one arm: a `label` with one text, or a nested `if` or `match`.
static bool fold_arm(struct slice label, struct ast_node_list nodes,
                     struct expr_ast_attr_list_syntax_span_triple *out, struct unfolded *error) {
    if (nodes.count == 1) {
        const struct ast_node *only = &nodes.at[0];
        if (only->kind == AST_NODE_ELEMENT && slice_equal(only->element.tag, label)
            && only->element.positional.count == 1 && !only->element.children.count) {
            *out = (struct expr_ast_attr_list_syntax_span_triple){
                expr_clone(&only->element.positional.at[0]),
                ast_attr_list_clone(only->element.attrs),
                only->element.span,
            };
            return true;
        }
        if (only->kind == AST_NODE_WHEN || only->kind == AST_NODE_MATCH)
            return messages_fold(only, label, out, error);
    }
    error->kind = UNFOLDED_SHAPE;
    return false;
}

// The empty text that stands for an arm without a text.
static struct expr empty_text(struct syntax_span span) {
    return (struct expr){.kind = EXPR_STR, .str = {.span = span}};
}

// Removes the first `testId` of `attrs`, and gives it with its place.
static struct size_ast_attr_pair_option take_test_id(struct ast_attr_list *attrs) {
    for (uint32_t i = 0; i < attrs->count; i++) {
        if (slice_is(attrs->at[i].name, "testId")) {
            struct ast_attr id = attrs->at[i];
            REMOVE(attrs, i, 1);
            return (struct size_ast_attr_pair_option){true, {i, id}};
        }
    }
    return (struct size_ast_attr_pair_option){};
}

// `attrs` has no attribute named `name`.
static bool attrs_lack(struct ast_attr_list attrs, struct slice name) {
    EACH (y, attrs)
        if (slice_equal(y->name, name))
            return false;
    return true;
}

// LLP 1116.017 D3: a `footer` whose chain leaves some case without a text is
// in the section only while there is one. The rows stay outside the
// condition, so a field among them keeps its node. `spaces` are the boxes
// below the footer, and in its place while there is none.
// messages.rs:226-293
struct ast_node_option messages_conditional_footer(const struct ast_node *label,
                                                   const struct ast_node_x2 *spaces,
                                                   struct u32_u8_pair_set declaration_arms) {
    if (label->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    struct slice tag = label->element.tag;
    struct ast_node_list children = label->element.children;
    struct syntax_span span = label->element.span;
    if (children.count != 1)
        return (struct ast_node_option){};
    const struct ast_node *chain = &children.at[0];
    if (!slice_is(tag, "footer") || !messages_partial(children))
        return (struct ast_node_option){};

    struct ast_node_option below = {}, bare = {};
    if (spaces) {
        below = (struct ast_node_option){true, ast_node_clone(&spaces->at[0])};
        bare = (struct ast_node_option){true, ast_node_clone(&spaces->at[1])};
    }
    struct ast_node out = ast_node_clone(chain);
    struct ast_node_list *first, *second;
    switch (out.kind) {
    case AST_NODE_WHEN:
        first = &out.when.then;
        second = &out.when.otherwise;
        break;
    case AST_NODE_MATCH:
        first = &out.match.some.second;
        second = &out.match.none;
        break;
    default:
        return (struct ast_node_option){};
    }

    // One arm has the text: the footer goes into it, where the arm's names
    // and declarations stay in reach.
    if ((first->count == 0) != (second->count == 0)) {
        bool first_empty = first->count == 0;
        struct ast_node_list *arm = first_empty ? second : first;
        struct ast_node_list *empty = first_empty ? first : second;
        if (bare.some)
            PUSH(empty, bare.value);
        struct ast_node inner = ast_node_clone(label);
        inner.element.children = TAKE(arm);
        struct ast_node_option nested = messages_conditional_footer(&inner, spaces, declaration_arms);
        if (nested.some) {
            PUSH(arm, nested.value);
        } else {
            struct ast_node_option footer = messages_fold_label(&inner, declaration_arms);
            if (!footer.some) {
                if (!messages_text_label(tag, inner.element.children))
                    return (struct ast_node_option){};
                footer = (struct ast_node_option){true, ast_node_clone(&inner)};
            }
            struct ast_node_list arm_nodes = {};
            PUSH(&arm_nodes, footer.value);
            if (below.some)
                PUSH(&arm_nodes, below.value);
            *arm = arm_nodes;
        }
        return (struct ast_node_option){true, out};
    }

    if (chain->kind != AST_NODE_WHEN && chain->kind != AST_NODE_MATCH)
        return (struct ast_node_option){};
    uint32_t region = chain->kind == AST_NODE_WHEN ? chain->when.tag : chain->match.tag;
    struct ast_node_option footer = messages_folded(label, declaration_arms);
    if (!footer.some)
        return (struct ast_node_option){};
    struct ast_node_list then = {}, otherwise = {};
    PUSH(&then, footer.value);
    if (below.some)
        PUSH(&then, below.value);
    if (bare.some)
        PUSH(&otherwise, bare.value);
    struct ast_node node = {.kind = AST_NODE_WHEN,
                            .when = {.tag = region,
                                     .cond = messages_shown(children, span),
                                     .then = then,
                                     .otherwise = otherwise,
                                     .span = ast_node_span(chain)}};
    return (struct ast_node_option){true, node};
}

// Whether `c` is a `header` or `footer` that lowering writes anew
// ([`fold_label`], [`conditional_footer`]) when it labels a grouped list's
// section: the design server's write check leaves its rows to the build
// (`theme::scan`).
// messages.rs:299-302
bool messages_folds(const struct ast_node *c, struct u32_u8_pair_set declaration_arms) {
    return messages_fold_label(c, declaration_arms).some
           || messages_conditional_footer(c, nullptr, declaration_arms).some;
}

// LLP 1116.017 D3: a `header` or `footer` whose one child is an `if` /
// `else if` / `else` chain, every arm one `text` (in a `header`, or every arm one `strong`)
// with the same literal attributes, is that one label with its words chosen by the same
// conditions in order, and its `testId` too when the arms' differ. A
// `match` among them is read as an `if` is, its words chosen by a `match`
// expression. `None` leaves the label as written. A chain is not folded
// away when one of its arms owns a declaration (`declaration_arms`): what
// the arm owns would go with it.
// messages.rs:312-317
struct ast_node_option messages_fold_label(const struct ast_node *label,
                                           struct u32_u8_pair_set declaration_arms) {
    if (label->kind == AST_NODE_ELEMENT && !messages_partial(label->element.children))
        return messages_folded(label, declaration_arms);
    return (struct ast_node_option){};
}

// [`fold_label`] of any chain: a case without a text has the empty string.
// messages.rs:320-365
struct ast_node_option messages_folded(const struct ast_node *label,
                                       struct u32_u8_pair_set declaration_arms) {
    if (label->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    struct slice tag = label->element.tag;
    struct ast_node_list children = label->element.children;
    if (!slice_in(tag, "header", "footer"))
        return (struct ast_node_option){};
    if (children.count != 1
        || (children.at[0].kind != AST_NODE_WHEN && children.at[0].kind != AST_NODE_MATCH))
        return (struct ast_node_option){};
    const struct ast_node *chain = &children.at[0];
    if (declaration_arms.count && owns_declaration(children, declaration_arms))
        return (struct ast_node_option){};

    struct slice arm = messages_arm_tag(tag, chain);
    struct expr_ast_attr_list_syntax_span_triple words;
    struct unfolded error = {};
    if (!messages_fold(chain, arm, &words, &error))
        return (struct ast_node_option){};

    struct expr_list positional = {};
    PUSH(&positional, words.first);
    struct ast_node_list text_children = {};
    struct ast_node text = {.kind = AST_NODE_ELEMENT,
                            .element = {.tag = arm,
                                        .positional = positional,
                                        .attrs = words.second,
                                        .span = words.third,
                                        .instance = label->element.instance}};
    PUSH(&text_children, text);
    struct ast_node folded = {.kind = AST_NODE_ELEMENT,
                              .element = {.tag = tag,
                                          .positional = expr_list_clone(label->element.positional),
                                          .attrs = ast_attr_list_clone(label->element.attrs),
                                          .children = text_children,
                                          .span = label->element.span,
                                          .instance = label->element.instance}};
    return (struct ast_node_option){true, folded};
}

// The chain's words as one expression, with the attributes of its one `label`.
// messages.rs:385-442
bool messages_fold(const struct ast_node *node, struct slice label,
                   struct expr_ast_attr_list_syntax_span_triple *out, struct unfolded *error) {
    // A constant `if` with one live arm around an owning arm is that arm.
    if (node->kind == AST_NODE_WHEN && node->when.cond.kind == EXPR_BOOL) {
        bool on = node->when.cond.bool_.value;
        struct ast_node_list live = on ? node->when.then : node->when.otherwise;
        struct ast_node_list dead = on ? node->when.otherwise : node->when.then;
        if (!dead.count)
            return fold_arm(label, live, out, error);
    }
    struct ast_node_list_ast_node_list_pair_option arms = messages_arms(node);
    if (!arms.some) {
        error->kind = UNFOLDED_SHAPE;
        return false;
    }
    struct ast_node_list first = arms.value.first, second = arms.value.second;

    struct expr yes, no;
    struct ast_attr_list attrs, others;
    struct syntax_span span;
    if (!second.count) {
        struct expr_ast_attr_list_syntax_span_triple shown;
        if (!fold_arm(label, first, &shown, error))
            return false;
        yes = shown.first;
        attrs = shown.second;
        span = shown.third;
        no = empty_text(span);
        others = ast_attr_list_clone(attrs);
    } else if (!first.count) {
        struct expr_ast_attr_list_syntax_span_triple shown;
        if (!fold_arm(label, second, &shown, error))
            return false;
        yes = empty_text(shown.third);
        attrs = ast_attr_list_clone(shown.second);
        span = shown.third;
        no = shown.first;
        others = shown.second;
    } else {
        struct expr_ast_attr_list_syntax_span_triple a, b;
        if (!fold_arm(label, first, &a, error))
            return false;
        if (!fold_arm(label, second, &b, error))
            return false;
        yes = a.first;
        attrs = a.second;
        span = a.third;
        no = b.first;
        others = b.second;
    }

    struct size_ast_attr_pair_option_x2 ids;
    ids.at[0] = take_test_id(&attrs);
    ids.at[1] = take_test_id(&others);
    struct ast_attr_ref_how_pair_option alone = messages_difference(attrs, others);
    if (alone.some) {
        error->kind = UNFOLDED_DIFFERS;
        error->differs.first = ast_attr_clone(alone.value.first);
        error->differs.second = alone.value.second;
        return false;
    }
    struct size_ast_attr_pair_option test_id = messages_test_id(node, ids);
    if (test_id.some)
        INSERT(&attrs, test_id.value.first, test_id.value.second);
    out->first = messages_choose(node, yes, no);
    out->second = attrs;
    out->third = span;
    return true;
}

// What `node` chooses between, as one expression. A `match`'s is a `match` expression, its
// arm's name bound in the `some` value as in the `some` arm.
// messages.rs:446-464
struct expr messages_choose(const struct ast_node *node, struct expr yes, struct expr no) {
    if (node->kind == AST_NODE_MATCH)
        return (struct expr){.kind = EXPR_MATCH,
                             .match = {.subject = BOX(expr_clone(&node->match.subject)),
                                       .var = node->match.some.first,
                                       .some = BOX(yes),
                                       .none = BOX(no),
                                       .span = node->match.span}};
    if (node->kind == AST_NODE_WHEN)
        return (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {.condition = BOX(expr_clone(&node->when.cond)),
                                         .yes = BOX(yes),
                                         .no = BOX(no),
                                         .span = node->when.span}};
    UNREACHABLE("only an `if` or a `match` is folded");
}

// The one text's `testId`, and its place among the attributes. It draws nothing, so each arm
// keeps its own. An empty one names no node, as on an arm without one.
// messages.rs:468-480
struct size_ast_attr_pair_option messages_test_id(const struct ast_node *node,
                                                  struct size_ast_attr_pair_option_x2 ids) {
    const struct size_ast_attr_pair_option *found = nullptr;
    for (uint32_t i = 0; i < 2 && !found; i++)
        if (ids.at[i].some)
            found = &ids.at[i];
    if (!found)
        return (struct size_ast_attr_pair_option){};

    size_t at = found->value.first;
    struct ast_attr attr = ast_attr_clone(&found->value.second);
    struct expr yes = ids.at[0].some ? ids.at[0].value.second.value : empty_text(attr.span);
    struct expr no = ids.at[1].some ? ids.at[1].value.second.value : empty_text(attr.span);
    attr.value = messages_same_literal(&yes, &no) ? yes : messages_choose(node, yes, no);
    return (struct size_ast_attr_pair_option){true, {at, attr}};
}

// The first attribute that keeps `a` and `b` from being the same names with the same literal
// values, so that one text cannot carry both. A later style can override an earlier one, so
// their order counts.
// messages.rs:485-504
struct ast_attr_ref_how_pair_option messages_difference(struct ast_attr_list a, struct ast_attr_list b) {
    for (uint32_t i = 0; i < a.count; i++)
        if (attrs_lack(b, a.at[i].name))
            return (struct ast_attr_ref_how_pair_option){true, {&a.at[i], HOW_ALONE}};
    for (uint32_t i = 0; i < b.count; i++)
        if (attrs_lack(a, b.at[i].name))
            return (struct ast_attr_ref_how_pair_option){true, {&b.at[i], HOW_ALONE}};
    if (a.count != b.count) {
        struct ast_attr_list longer = a.count > b.count ? a : b;
        if (!longer.count)
            return (struct ast_attr_ref_how_pair_option){};
        return (struct ast_attr_ref_how_pair_option){true, {&longer.at[longer.count - 1], HOW_ORDER}};
    }
    for (uint32_t i = 0; i < a.count; i++) {
        const struct ast_attr *x = &a.at[i], *y = &b.at[i];
        if (!slice_equal(x->name, y->name))
            return (struct ast_attr_ref_how_pair_option){true, {y, HOW_ORDER}};
        if (!messages_literal(&x->value).some)
            return (struct ast_attr_ref_how_pair_option){true, {x, HOW_COMPUTED}};
        if (!messages_literal(&y->value).some)
            return (struct ast_attr_ref_how_pair_option){true, {y, HOW_COMPUTED}};
        if (!messages_same_literal(&x->value, &y->value))
            return (struct ast_attr_ref_how_pair_option){true, {y, HOW_VALUE}};
    }
    return (struct ast_attr_ref_how_pair_option){};
}

// messages.rs:506-513
struct slice_option messages_literal(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return (struct slice_option){true, format("s{}", e->str.text)};
    case EXPR_NUMBER:
        return (struct slice_option){true, format("n{}", e->number.value)};
    case EXPR_BOOL:
        return (struct slice_option){true, format("b{}", e->bool_.value)};
    default:
        return (struct slice_option){};
    }
}

// messages.rs:515-517
bool messages_same_literal(const struct expr *a, const struct expr *b) {
    struct slice_option text = messages_literal(a);
    if (!text.some)
        return false;
    struct slice_option other = messages_literal(b);
    return other.some && slice_equal(text.value, other.value);
}
