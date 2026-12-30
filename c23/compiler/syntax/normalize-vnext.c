// contract/syntax/src/normalize_vnext.rs
#include "syntax.h"

static bool normalize_vnext_style_needs_normalization(const struct style_decl *s);
static bool normalize_vnext_component_needs_normalization(const struct ast_component *c);
static bool normalize_vnext_stmts_have_match_arms(struct stmt_list stmts);
static void normalize_vnext_resolve_enum_vocabs(struct ast_file *file, struct slice_enum_vocab_map vocabs);

// normalize_vnext.rs:53-55
bool normalize_vnext_normalize_merged(struct ast_file *file, struct syntax_error *error) {
    return normalize_vnext_normalize(file, true, error);
}

// normalize_vnext.rs:59-61
bool normalize_vnext_normalize_selected(struct ast_file *file, struct syntax_error *error) {
    return normalize_vnext_normalize(file, false, error);
}

// normalize_vnext.rs:63-180
bool normalize_vnext_normalize(struct ast_file *file, bool whole, struct syntax_error *error) {
    EACH (c, file->components)
        dependencies_order_states(c);
    bool has_vnext = ast_file_vnext(file) != nullptr;
    EACH (s, file->styles)
        has_vnext |= normalize_vnext_style_needs_normalization(s);
    EACH (c, file->components)
        has_vnext |= normalize_vnext_component_needs_normalization(c);
    if (!has_vnext) {
        routes_normalize_stack_splits(file);
        return local_ids_expand(file, whole, error);
    }

    // 1. Explicit `app RootComponent uses [...]` reorders the root to index 0.
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (vnext && vnext->app.some) {
        struct app_decl app = vnext->app.value;
        uint32_t idx = 0;
        while (idx < file->components.count && !slice_equal(file->components.at[idx].name, app.root))
            idx++;
        if (idx == file->components.count) {
            *error = (struct syntax_error){
                TEXT("syntax-app-unknown-root"),
                format("`app {}` names no component declared in this file", app.root),
                app.span,
            };
            return false;
        }
        if (idx != 0) {
            struct ast_component root = file->components.at[idx];
            REMOVE(&file->components, idx, 1);
            INSERT(&file->components, 0, root);
        }
    }

    // 2. Record declared `source` shapes so `resource`/`mutation` can resolve `TypeExpr::Infer`.
    if (file->sources.count) {
        struct v_next_syntax *vn = name_spans_vnext_mut(&file->names);
        EACH (s, file->sources) {
            bool fresh;
            struct type_expr *ty = slice_type_expr_map_entry(&vn->source_shapes, s->name, &fresh);
            if (fresh)
                *ty = type_expr_clone(&s->shape);
        }
    }

    // 3. Resolve shorthand `enum Sort = *"a" | "b"` aliases across all TypeExprs.
    vnext = ast_file_vnext(file);
    struct slice_enum_vocab_map vocabs = {};
    if (vnext)
        vocabs = slice_enum_vocab_map_clone(vnext->enum_vocabs);
    if (vocabs.count)
        normalize_vnext_resolve_enum_vocabs(file, vocabs);

    // 4. Resolve `style Child = Base with ...` inheritance across unified `file.styles`
    //    (including inherited media rows).
    TRY(normalize_vnext_resolve_style_inheritance(file, error));

    // Only invoked fragments can contribute styles or an outlet.
    TRY(normalize_vnext_expand_local_fragments(file, error));
    TRY(normalize_vnext_fold_media(file, error));

    struct slice_set route_comps = {};
    if (file->routes.some)
        EACH (row, file->routes.value.rows)
            if (row->component.some)
                slice_set_add(&route_comps, row->component.value);
    struct slice_style_decl_map styles_map = {};
    EACH (s, file->styles)
        slice_style_decl_map_put(&styles_map, s->name, style_decl_clone(s));
    TRY(sizing_apply(file, styles_map, error));
    vnext = ast_file_vnext(file);
    struct v_next_syntax empty = {};
    if (!vnext)
        vnext = &empty;

    // Resolve the payload after module scoping and enum resolution, before any use is shared.
    struct slice_slice_slice_type_expr_triple_map pairs = {};
    EACH (c, file->components) {
        if (!c->binding)
            continue;
        const struct syntax_ast_param *read = &c->props.at[c->binding->value];
        const struct syntax_ast_param *write = &c->props.at[c->binding->edit];
        if (!read->ty.some)
            UNREACHABLE("binding has a typed value prop");
        slice_slice_slice_type_expr_triple_map_put(
            &pairs, c->name,
            (struct slice_slice_type_expr_triple){read->name, write->name, type_expr_clone(&read->ty.value)});
    }

    // 6. Normalize each component: `TypeExpr::Infer`,
    //    view normalization (`style=[...]`, `list` `@section`s, `with style` validation, `Empty`),
    //    pre-inlining `chrome` title/bar binding on single-root route components,
    //    gated resource `when` hoisting, and lexically hygienic `Outcome` lowering.
    EACH (comp, file->components)
        TRY(normalize_vnext_normalize_component(comp, vnext, styles_map, pairs, file->shapes,
                                                slice_set_has(route_comps, comp->name), error));

    calls_fill_shape_field_defaults(file);
    normalize_vnext_declare_noops(file);
    routes_normalize_stack_splits(file);
    return local_ids_expand(file, whole, error);
}

// normalize_vnext.rs:183-198
bool normalize_vnext_expand_local_fragments(struct ast_file *file, struct syntax_error *error) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (!vnext || !vnext->fragments.count)
        return true;
    EACH (c, file->components) {
        struct slice_fragment_decl_ref_map local_frags = {};
        EACH (e, vnext->fragments)
            if (slice_equal(e->key.first, c->name))
                slice_fragment_decl_ref_map_put(&local_frags, e->key.second, &e->value);
        if (local_frags.count) {
            struct slice_list stack = {};
            struct ast_node_list view = {};
            TRY(normalize_vnext_expand_fragments(c->view, local_frags, &stack, &view, error));
            c->view = view;
        }
    }
    return true;
}

// normalize_vnext.rs:201-203
bool normalize_vnext_is_style_list(const struct ast_attr *attr) {
    return slice_equal(attr->name, STYLE_LIST_ATTR) || slice_is(attr->name, "style");
}

// normalize_vnext.rs:205-207
static bool normalize_vnext_style_needs_normalization(const struct style_decl *s) {
    return s->base.some || s->params.count > 0 || s->media.count > 0;
}

// normalize_vnext.rs:209-234
static bool normalize_vnext_component_needs_normalization(const struct ast_component *c) {
    bool has_vnext_node = false;
    EACH (node, ast_node_walk(c->view)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT) {
            EACH (attr, n->element.attrs)
                has_vnext_node |= slice_equal(attr->name, STYLE_LIST_ATTR) || slice_is(attr->name, "bind");
        } else {
            has_vnext_node |= n->kind == AST_NODE_EMPTY || n->kind == AST_NODE_WITH_STYLE
                              || n->kind == AST_NODE_SECTION || n->kind == AST_NODE_MATCH_ARMS;
        }
    }
    bool has_vnext_stmt = false;
    EACH (a, c->actions)
        has_vnext_stmt |= normalize_vnext_stmts_have_match_arms(a->body);
    bool has_infer = false;
    EACH (r, c->resources)
        has_infer |= r->shape.kind == TYPE_EXPR_INFER;
    EACH (m, c->mutations)
        has_infer |= m->shape.kind == TYPE_EXPR_INFER;
    if (c->binding || has_vnext_node || has_vnext_stmt || has_infer || c->resources.count
        || c->mutations.count)
        return true;
    EACH (p, c->props)
        if (sizing_is_sizing(p))
            return true;
    return false;
}

// normalize_vnext.rs:236-248
static bool normalize_vnext_stmts_have_match_arms(struct stmt_list stmts) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_MATCH_ARMS:
            return true;
        case STMT_IF:
            if (normalize_vnext_stmts_have_match_arms(s->if_.then)
                || normalize_vnext_stmts_have_match_arms(s->if_.otherwise))
                return true;
            break;
        case STMT_MATCH:
            if (normalize_vnext_stmts_have_match_arms(s->match.some.second)
                || normalize_vnext_stmts_have_match_arms(s->match.none))
                return true;
            break;
        case STMT_CALL:
            if (normalize_vnext_stmts_have_match_arms(s->call.body))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// normalize_vnext.rs:250-351
static void normalize_vnext_resolve_enum_vocabs(struct ast_file *file, struct slice_enum_vocab_map vocabs) {
    EACH (s, file->shapes)
        EACH (f, s->fields)
            normalize_vnext_rewrite_type_vocabs(&f->ty, vocabs);
    EACH (e, file->enums)
        EACH (v, e->variants)
            EACH (f, v->fields)
                normalize_vnext_rewrite_type_vocabs(&f->ty, vocabs);
    EACH (st, file->styles)
        EACH (p, st->params)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
    EACH (f, file->fns) {
        EACH (p, f->params)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
        normalize_vnext_rewrite_type_vocabs(&f->ret, vocabs);
        normalize_vnext_rewrite_expr_vocabs(&f->body, vocabs);
    }
    EACH (s, file->sources) {
        EACH (p, s->params)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
        normalize_vnext_rewrite_type_vocabs(&s->shape, vocabs);
    }
    EACH (c, file->components) {
        EACH (p, c->props)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
        EACH (p, c->injects)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
        EACH (r, c->resources) {
            normalize_vnext_rewrite_type_vocabs(&r->shape, vocabs);
            if (r->pages.some) {
                normalize_vnext_rewrite_type_vocabs(&r->pages.value.cursor_ty, vocabs);
                normalize_vnext_rewrite_expr_vocabs(&r->pages.value.next, vocabs);
            }
        }
        EACH (m, c->mutations)
            normalize_vnext_rewrite_type_vocabs(&m->shape, vocabs);
        EACH (a, c->actions) {
            EACH (p, a->params)
                if (p->ty.some)
                    normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
            normalize_vnext_rewrite_stmts_vocabs(&a->body, vocabs);
        }
        EACH (st, c->states)
            normalize_vnext_rewrite_expr_vocabs(&st->expr, vocabs);
        EACH (d, c->derives)
            normalize_vnext_rewrite_expr_vocabs(&d->expr, vocabs);
        normalize_vnext_rewrite_nodes_vocabs(&c->view, vocabs);
    }
    struct v_next_syntax *vn = file->names.vnext;
    if (!vn)
        return;
    EACH (e, vn->source_shapes)
        normalize_vnext_rewrite_type_vocabs(&e->value, vocabs);
    EACH (d, vn->data_decls) {
        normalize_vnext_rewrite_type_vocabs(&d->ty, vocabs);
        if (d->inline_expr.some)
            normalize_vnext_rewrite_expr_vocabs(&d->inline_expr.value, vocabs);
    }
    EACH (e, vn->fragments) {
        EACH (p, e->value.params)
            if (p->ty.some)
                normalize_vnext_rewrite_type_vocabs(&p->ty.value, vocabs);
        normalize_vnext_rewrite_nodes_vocabs(&e->value.body, vocabs);
    }
    EACH (a, vn->asserts) {
        normalize_vnext_rewrite_expr_vocabs(&a->lhs, vocabs);
        if (a->rhs.some)
            normalize_vnext_rewrite_expr_vocabs(&a->rhs.value, vocabs);
    }
    EACH (p, vn->previews) {
        EACH (b, p->provides)
            normalize_vnext_rewrite_expr_vocabs(&b->expr, vocabs);
        normalize_vnext_rewrite_nodes_vocabs(&p->body, vocabs);
    }
}

// normalize_vnext.rs:353-360
void normalize_vnext_rewrite_expr_vocabs(struct expr *e, struct slice_enum_vocab_map vocabs) {
    if (e->kind == EXPR_TYPED)
        normalize_vnext_rewrite_type_vocabs(&e->typed.type, vocabs);
    EACH (child, expr_operands_mut(e))
        normalize_vnext_rewrite_expr_vocabs(*child, vocabs);
}
