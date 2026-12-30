// contract/syntax/src/normalize_vnext.rs
#include "syntax.h"

enum : size_t { MAX_STYLE_INHERITANCE_DEPTH = 64 };

static bool normalize_vnext_resolve_one_style(struct slice name, struct slice_style_decl_map map,
                                              struct slice_style_decl_map *resolved,
                                              struct slice_size_map *depths, struct slice_list *stack,
                                              size_t *out, struct syntax_error *error);

static void rewrite_exprs_vocabs(struct expr_list exprs, struct slice_enum_vocab_map vocabs) {
    EACH (e, exprs)
        normalize_vnext_rewrite_expr_vocabs(e, vocabs);
}

static void rewrite_attrs_vocabs(struct ast_attr_list attrs, struct slice_enum_vocab_map vocabs) {
    EACH (a, attrs)
        normalize_vnext_rewrite_expr_vocabs(&a->value, vocabs);
}

// normalize_vnext.rs:362-412
void normalize_vnext_rewrite_stmts_vocabs(struct stmt_list *stmts, struct slice_enum_vocab_map vocabs) {
    EACH (st, *stmts) {
        if (st->kind == STMT_SEND && st->send.key.some)
            normalize_vnext_rewrite_expr_vocabs(&st->send.key.value, vocabs);
        switch (st->kind) {
        case STMT_LET:
            normalize_vnext_rewrite_expr_vocabs(&st->let.expr, vocabs);
            break;
        case STMT_ASSIGN:
            normalize_vnext_rewrite_expr_vocabs(&st->assign.expr, vocabs);
            break;
        case STMT_COMMAND:
            rewrite_exprs_vocabs(st->command.args, vocabs);
            break;
        case STMT_SEND:
            rewrite_exprs_vocabs(st->send.args, vocabs);
            break;
        case STMT_CALL:
            rewrite_exprs_vocabs(st->call.args, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&st->call.body, vocabs);
            break;
        case STMT_IF:
            normalize_vnext_rewrite_expr_vocabs(&st->if_.cond, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&st->if_.then, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&st->if_.otherwise, vocabs);
            break;
        case STMT_MATCH:
            normalize_vnext_rewrite_expr_vocabs(&st->match.subject, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&st->match.some.second, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&st->match.none, vocabs);
            break;
        case STMT_MATCH_ARMS:
            normalize_vnext_rewrite_expr_vocabs(&st->match_arms.subject, vocabs);
            EACH (arm, st->match_arms.arms)
                normalize_vnext_rewrite_stmts_vocabs(&arm->body, vocabs);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// normalize_vnext.rs:414-497
void normalize_vnext_rewrite_nodes_vocabs(struct ast_node_list *nodes, struct slice_enum_vocab_map vocabs) {
    EACH (n, *nodes) {
        switch (n->kind) {
        case AST_NODE_ELEMENT:
            rewrite_exprs_vocabs(n->element.positional, vocabs);
            rewrite_attrs_vocabs(n->element.attrs, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->element.children, vocabs);
            break;
        case AST_NODE_USE:
            rewrite_attrs_vocabs(n->use.args, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->use.children, vocabs);
            break;
        case AST_NODE_WHEN:
            normalize_vnext_rewrite_expr_vocabs(&n->when.cond, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->when.then, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->when.otherwise, vocabs);
            break;
        case AST_NODE_EACH:
            normalize_vnext_rewrite_expr_vocabs(&n->each.list, vocabs);
            normalize_vnext_rewrite_expr_vocabs(&n->each.key, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->each.body, vocabs);
            break;
        case AST_NODE_MATCH:
            normalize_vnext_rewrite_expr_vocabs(&n->match.subject, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->match.some.second, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->match.none, vocabs);
            break;
        case AST_NODE_MATCH_ARMS:
            normalize_vnext_rewrite_expr_vocabs(&n->match_arms.subject, vocabs);
            EACH (arm, n->match_arms.arms)
                normalize_vnext_rewrite_nodes_vocabs(&arm->body, vocabs);
            break;
        case AST_NODE_LET:
            normalize_vnext_rewrite_expr_vocabs(&n->let.value, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->let.body, vocabs);
            break;
        case AST_NODE_WITH_STYLE:
            rewrite_attrs_vocabs(n->with_style.attrs, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->with_style.body, vocabs);
            break;
        case AST_NODE_SECTION:
            rewrite_attrs_vocabs(n->section.attrs, vocabs);
            if (n->section.when.some)
                normalize_vnext_rewrite_expr_vocabs(&n->section.when.value, vocabs);
            normalize_vnext_rewrite_nodes_vocabs(&n->section.body, vocabs);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// normalize_vnext.rs:499-516
void normalize_vnext_rewrite_type_vocabs(struct type_expr *ty, struct slice_enum_vocab_map vocabs) {
    switch (ty->kind) {
    case TYPE_EXPR_NAMED: {
        const struct enum_vocab *vocab = slice_enum_vocab_map_get(vocabs, ty->named.name);
        if (vocab)
            *ty = (struct type_expr){TYPE_EXPR_ENUM,
                                     .enum_ = {slice_list_clone(vocab->values), ty->named.span}};
        break;
    }
    case TYPE_EXPR_OPTION:
        normalize_vnext_rewrite_type_vocabs(ty->option.item, vocabs);
        break;
    case TYPE_EXPR_LIST:
        normalize_vnext_rewrite_type_vocabs(ty->list.item, vocabs);
        break;
    case TYPE_EXPR_BOUNDED_LIST:
        normalize_vnext_rewrite_type_vocabs(ty->bounded_list.item, vocabs);
        break;
    case TYPE_EXPR_ACTION:
        if (ty->action.params.some)
            EACH (p, ty->action.params.value)
                normalize_vnext_rewrite_type_vocabs(p, vocabs);
        break;
    case TYPE_EXPR_ENUM:
    case TYPE_EXPR_ID:
    case TYPE_EXPR_INFER:
        break;
    }
}

// normalize_vnext.rs:519-544
// Resolve inherited base rows before applying the parent's and child's media queries.
bool normalize_vnext_resolve_style_inheritance(struct ast_file *file, struct syntax_error *error) {
    bool based = false;
    EACH (s, file->styles)
        based |= s->base.some;
    if (!based)
        return true;
    struct slice_style_decl_map map = {};
    EACH (s, file->styles)
        slice_style_decl_map_put(&map, s->name, style_decl_clone(s));
    struct slice_style_decl_map resolved = {};
    struct slice_size_map depths = {};
    EACH (s, file->styles) {
        if (!slice_style_decl_map_has(resolved, s->name)) {
            struct slice_list stack = {};
            size_t depth;
            TRY(normalize_vnext_resolve_one_style(s->name, map, &resolved, &depths, &stack, &depth, error));
        }
    }
    EACH (s, file->styles) {
        struct style_decl *r = slice_style_decl_map_get(resolved, s->name);
        if (r) {
            s->base = (struct slice_option){};
            s->attrs = ast_attr_list_clone(r->attrs);
            s->media = ast_attr_list_clone(r->media);
        }
    }
    return true;
}

// normalize_vnext.rs:548-625
static bool normalize_vnext_resolve_one_style(struct slice name, struct slice_style_decl_map map,
                                              struct slice_style_decl_map *resolved,
                                              struct slice_size_map *depths, struct slice_list *stack,
                                              size_t *out, struct syntax_error *error) {
    size_t *known = slice_size_map_get(*depths, name);
    if (known) {
        *out = *known;
        return true;
    }
    struct style_decl decl = style_decl_clone(slice_style_decl_map_get(map, name));
    if (!decl.base.some) {
        slice_style_decl_map_put(resolved, name, decl);
        slice_size_map_put(depths, name, 0);
        *out = 0;
        return true;
    }
    struct slice base_name = decl.base.value;
    if (slice_list_has(*stack, name)) {
        *error = (struct syntax_error){TEXT("syntax-style-cycle"),
                                       format("style `{}` inherits from itself in a cycle", name), decl.span};
        return false;
    }
    if (stack->count >= MAX_STYLE_INHERITANCE_DEPTH) {
        *error = (struct syntax_error){
            TEXT("syntax-style-depth"),
            format("style `{}` exceeds maximum inheritance depth ({})", name, MAX_STYLE_INHERITANCE_DEPTH),
            decl.span};
        return false;
    }
    if (!slice_style_decl_map_has(map, base_name)) {
        *error = (struct syntax_error){TEXT("syntax-unknown-style"),
                                       format("style `{}` extends unknown style `{}`", name, base_name),
                                       decl.span};
        return false;
    }
    PUSH(stack, name);
    size_t base_depth;
    if (!normalize_vnext_resolve_one_style(base_name, map, resolved, depths, stack, &base_depth, error))
        return false;
    POP(stack);
    size_t depth = base_depth + 1;
    if (depth > MAX_STYLE_INHERITANCE_DEPTH) {
        *error = (struct syntax_error){
            TEXT("syntax-style-depth"),
            format("style `{}` exceeds maximum inheritance depth ({})", name, MAX_STYLE_INHERITANCE_DEPTH),
            decl.span};
        return false;
    }
    struct style_decl *base_decl = slice_style_decl_map_get(*resolved, base_name);
    if (base_decl->params.count) {
        *error = (struct syntax_error){
            TEXT("syntax-style-args"),
            format("style `{}` cannot extend parameterized style `{}` with `with`", name, base_name),
            decl.span};
        return false;
    }
    struct ast_attr_list merged_attrs = normalize_vnext_merge_attrs(base_decl->attrs, decl.attrs);
    struct ast_attr_list merged_media = ast_attr_list_clone(base_decl->media);
    EXTEND(&merged_media, ast_attr_list_clone(decl.media));
    decl.base = (struct slice_option){};
    decl.attrs = merged_attrs;
    decl.media = merged_media;
    slice_style_decl_map_put(resolved, name, decl);
    slice_size_map_put(depths, name, depth);
    *out = depth;
    return true;
}

static void media_uses_from_expr(const struct expr *e, struct slice_set *out) {
    switch (e->kind) {
    case EXPR_IDENT:
        slice_set_add(out, e->ident.name);
        break;
    case EXPR_CALL:
        slice_set_add(out, e->call.name);
        break;
    case EXPR_LIST:
        EACH (x, e->list.items)
            media_uses_from_expr(x, out);
        break;
    case EXPR_TERNARY:
        media_uses_from_expr(e->ternary.yes, out);
        media_uses_from_expr(e->ternary.no, out);
        break;
    default:
        break;
    }
}

struct media_uses_state {
    struct slice_set sized;
    struct slice_set styles;
    struct slice_set elements;
};

static void media_uses_visit(void *context, struct slice component, const struct ast_node *node) {
    struct media_uses_state *state = context;
    if (node->kind == AST_NODE_USE && slice_set_has(state->sized, node->use.name)) {
        EACH (a, node->use.args)
            if (normalize_vnext_is_style_list(a))
                media_uses_from_expr(&a->value, &state->styles);
    } else if (node->kind == AST_NODE_ELEMENT) {
        EACH (a, node->element.attrs) {
            if (slice_is(a->name, "class") || slice_equal(a->name, STYLE_LIST_ATTR))
                media_uses_from_expr(&a->value, &state->styles);
            else if (slice_starts(a->name, WIDTH_PREFIX))
                slice_set_add(&state->elements, component);
        }
    }
}

// Styles and components with element queries that the app draws.
// normalize_vnext.rs:628-670
struct slice_set_slice_set_pair normalize_vnext_media_uses(const struct ast_file *file) {
    struct media_uses_state state = {};
    EACH (c, sizing_sized_components(file))
        slice_set_add(&state.sized, (*c)->name);
    normalize_vnext_reached(file, media_uses_visit, &state);
    return (struct slice_set_slice_set_pair){state.styles, state.elements};
}

// Visit the nodes that the app draws, with the component of each, and name the components.
// normalize_vnext.rs:673-698
struct slice_set normalize_vnext_reached(const struct ast_file *file,
                                         void (*visit)(void *context, struct slice, const struct ast_node *),
                                         void *context) {
    struct slice_set seen = {};
    if (!file->components.count)
        return seen;
    const struct ast_component *root = &file->components.at[0];
    struct ast_node_list_option expanded = routes_expand_outlets(file, root->view);
    LIST(worklist, struct slice_ast_node_list_pair);
    struct worklist worklist = {};
    PUSH(&worklist, {root->name, expanded.some ? expanded.value : root->view});
    slice_set_add(&seen, root->name);
    while (worklist.count) {
        struct slice_ast_node_list_pair item = *POP(&worklist);
        EACH (node, ast_node_walk(item.second)) {
            const struct ast_node *n = *node;
            visit(context, item.first, n);
            if (n->kind != AST_NODE_USE || slice_set_has(seen, n->use.name))
                continue;
            slice_set_add(&seen, n->use.name);
            EACH (c, file->components)
                if (slice_equal(c->name, n->use.name)) {
                    PUSH(&worklist, {c->name, c->view});
                    break;
                }
        }
    }
    return seen;
}
