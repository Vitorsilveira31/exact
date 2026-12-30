// contract/syntax/src/scope.rs
#include "syntax.h"

static const struct slice PRIMITIVES_1[] = {TEXT("number"), TEXT("string"), TEXT("bool"), TEXT("unit")};
static const struct slice_list PRIMITIVES = {(void *)PRIMITIVES_1, 4, 0};

static size_t rewriter_bind_callable(struct rewriter *self, struct slice_list names);
static size_t rewriter_bind_as(struct rewriter *self, struct slice_list names, bool callable);

// The names of a parameter list.
static struct slice_list rewriter_param_names(struct syntax_ast_param_list params) {
    struct slice_list names = {};
    EACH (p, params)
        PUSH(&names, p->name);
    return names;
}

// Replaces `name` by the program-unique name the scope gives its namespace, when it has one.
static void rewriter_resolve(struct rewriter *self, enum scope_kind kind, struct slice *name) {
    struct slice_option to = syntax_scope_scope_get(self->scope, kind, *name);
    if (to.some)
        *name = to.value;
}

// A written name: a primitive, a builtin or a shape of this file, else the name is checked.
static bool rewriter_named_ty(struct rewriter *self, struct type_expr *ty, struct syntax_error *error) {
    struct slice name = ty->named.name;
    if (slice_list_has(PRIMITIVES, name))
        return true;
    // A type is a shape, never a `fn`: a shape this file sees, else
    // one the compiler declares (`PointerEvent`) or bare `action`,
    // else a name another file declares, refused.
    struct slice_option to = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, name);
    if (to.some && slice_set_has(*self->scope->shapes, to.value))
        return syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &ty->named.name, ty->named.span,
                                         error);
    if (slice_set_has(*self->scope->builtin_types, name) || slice_is(name, "action"))
        return true;
    // Nothing of the name here: another file's is refused with the
    // rest of the file's missing names (§21).
    if (!to.some)
        return syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &ty->named.name, ty->named.span,
                                         error);
    // A `fn` of the name here, which is no type: another file's
    // shape of the name is not reachable past it by a `use`.
    struct slice_option file = syntax_scope_scope_foreign_shape(self->scope, name);
    if (file.some) {
        struct syntax_error refusal = {
            TEXT("contract-use-missing"),
            format("`{}` is a shape declared in `{}`, and this file's `{}` is a `fn`; rename one, then name "
                   "the shape in a `use`",
                   name, file.value, name),
            ty->named.span,
        };
        PUSH(&self->scope->refused, refusal);
    }
    return true;
}

// scope.rs:513-702
bool rewriter_component(struct rewriter *self, struct ast_component *c, bool declared,
                        struct v_next_syntax *vnext, struct slice orig_name, struct syntax_error *error) {
    if (declared)
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &c->name, c->span, error));
    size_t mark = self->locals.count;
    rewriter_bind_callable(self, c->members.props);
    struct slice_list callables = rewriter_param_names(c->props);
    EXTEND(&callables, rewriter_param_names(c->injects));
    rewriter_bind_callable(self, callables);
    TRY(rewriter_params(self, &c->props, error));
    if (vnext)
        v_next_syntax_unmark_noops(vnext, orig_name, c->props);
    TRY(rewriter_params(self, &c->injects, error));
    // A local state shadows file data even before its declaration or
    // across a members line. An initializer cannot call an action.
    struct slice_list state_names = {};
    EACH (b, c->states)
        PUSH(&state_names, b->name);
    EXTEND(&state_names, members_members_outer_names(&c->members, false));
    rewriter_bind(self, state_names);
    if (self->dials)
        dials_words_states(self->dials, true);
    EACH (b, c->states)
        TRY(rewriter_expr(self, &b->expr, error));
    if (self->dials)
        dials_words_states(self->dials, false);
    rewriter_bind_callable(self, members_members_outer_names(&c->members, true));
    struct slice_list derived = {};
    EACH (b, c->derives)
        PUSH(&derived, b->name);
    EACH (r, c->resources)
        PUSH(&derived, r->name);
    EACH (m, c->mutations)
        PUSH(&derived, m->name);
    rewriter_bind(self, derived);
    struct slice_list action_names = {};
    EACH (a, c->actions)
        PUSH(&action_names, a->name);
    rewriter_bind_callable(self, action_names);
    EACH (b, c->provides)
        TRY(rewriter_expr(self, &b->expr, error));
    EACH (b, c->exposes)
        TRY(rewriter_expr(self, &b->expr, error));
    EACH (b, c->derives)
        TRY(rewriter_expr(self, &b->expr, error));
    EACH (res, c->resources) {
        rewriter_source(self, res->source, res->span);
        syntax_scope_scope_rename_source(self->scope, &res->source, res->args, res->span);
        // Over a list, the arguments and the key read the element.
        struct size_option inner = {};
        if (res->each.some) {
            struct resource_each *each = &res->each.value;
            TRY(rewriter_expr(self, &each->list, error));
            inner = (struct size_option){true, rewriter_bind(self, LIST_OF(struct slice_list, each->item))};
            if (each->key.some)
                TRY(rewriter_expr(self, &each->key.value, error));
        } else if (res->pages.some) {
            struct resource_pages *pages = &res->pages.value;
            TRY(rewriter_ty(self, &pages->cursor_ty, error));
            struct slice_list page_names = LIST_OF(struct slice_list, pages->page);
            if (pages->prev.some)
                PUSH(&page_names, pages->prev.value);
            size_t params = rewriter_bind(self, page_names);
            TRY(rewriter_expr(self, &pages->next, error));
            rewriter_unbind(self, params);
            inner =
                (struct size_option){true, rewriter_bind(self, LIST_OF(struct slice_list, pages->cursor))};
        }
        TRY(rewriter_exprs(self, &res->args, error));
        if (inner.some)
            rewriter_unbind(self, inner.value);
        if (res->gate.some)
            TRY(rewriter_expr(self, &res->gate.value, error));
        TRY(rewriter_ty(self, &res->shape, error));
        if (res->placeholder.some) {
            rewriter_source(self, res->placeholder.value.source, res->placeholder.value.span);
            TRY(rewriter_exprs(self, &res->placeholder.value.args, error));
        }
    }
    EACH (m, c->mutations)
        TRY(rewriter_ty(self, &m->shape, error));
    EACH (a, c->actions) {
        TRY(rewriter_params(self, &a->params, error));
        size_t inner = rewriter_bind(self, rewriter_param_names(a->params));
        EACH (req, a->requires)
            TRY(rewriter_expr(self, &req->expr, error));
        TRY(rewriter_stmts(self, &a->body, error));
        rewriter_unbind(self, inner);
    }
    EACH (req, c->requires)
        TRY(rewriter_expr(self, &req->expr, error));
    EACH (prop, c->properties) {
        bool bound = false;
        size_t inner = 0;
        if (prop->kind.kind == PROPERTY_KIND_AFTER) {
            EACH (a, c->actions)
                if (slice_equal(a->name, prop->kind.after)) {
                    inner = rewriter_bind(self, rewriter_param_names(a->params));
                    bound = true;
                    break;
                }
        }
        TRY(rewriter_property(self, prop, error));
        if (bound)
            rewriter_unbind(self, inner);
    }
    EACH (t, c->tasks) {
        TRY(rewriter_expr(self, &t->timer.first, error));
        if (self->defaults)
            EACH (o, t->options)
                TRY(rewriter_expr(self, &o->second, error));
        if (t->gate.some)
            TRY(rewriter_expr(self, &t->gate.value, error));
        if (t->key.some)
            TRY(rewriter_expr(self, &t->key.value, error));
    }
    EACH (q, c->sequences) {
        if (q->gate.some)
            TRY(rewriter_expr(self, &q->gate.value, error));
        if (q->key.some)
            TRY(rewriter_expr(self, &q->key.value, error));
        TRY(rewriter_expr(self, &q->tracks, error));
        EACH (o, q->options)
            TRY(rewriter_expr(self, &o->second, error));
    }
    TRY(rewriter_nodes(self, &c->view, error));
    if (vnext) {
        EACH (e, vnext->fragments) {
            if (slice_equal(e->key.first, orig_name)) {
                struct fragment_decl *frag = &e->value;
                TRY(rewriter_params(self, &frag->params, error));
                size_t inner = rewriter_bind(self, rewriter_param_names(frag->params));
                TRY(rewriter_nodes(self, &frag->body, error));
                rewriter_unbind(self, inner);
            }
        }
        struct chrome_decl *ch = slice_chrome_decl_map_get(vnext->chrome, orig_name);
        if (ch) {
            if (ch->title.some)
                TRY(rewriter_expr(self, &ch->title.value, error));
            if (ch->tab_bar.some)
                TRY(rewriter_expr(self, &ch->tab_bar.value, error));
            if (ch->bar.some)
                TRY(rewriter_expr(self, &ch->bar.value, error));
        }
    }
    rewriter_unbind(self, mark);
    return true;
}

// scope.rs:704-817
bool rewriter_rescope_vnext(struct rewriter *self, struct v_next_syntax *vn, struct syntax_error *error) {
    if (vn->app.some)
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &vn->app.value.root,
                                      vn->app.value.span, error));
    struct slice_enum_vocab_map enum_vocabs = TAKE(&vn->enum_vocabs);
    EACH (e, enum_vocabs) {
        struct slice name = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &name, e->value.span, error));
        slice_enum_vocab_map_put(&vn->enum_vocabs, name, e->value);
    }
    struct slice_slice_pair_expr_map prop_defaults = TAKE(&vn->prop_defaults);
    EACH (e, prop_defaults) {
        struct slice_slice_pair key = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &key.first, expr_span(&e->value),
                                      error));
        TRY(rewriter_expr(self, &e->value, error));
        slice_slice_pair_expr_map_put(&vn->prop_defaults, key, e->value);
    }
    struct slice_slice_pair_field_default_map field_defaults = TAKE(&vn->field_defaults);
    EACH (e, field_defaults) {
        struct slice_slice_pair key = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &key.first, e->value.span, error));
        slice_slice_pair_field_default_map_put(&vn->field_defaults, key, e->value);
    }
    struct slice_slice_pair_u32_map byte_bounds = TAKE(&vn->byte_bounds);
    EACH (e, byte_bounds) {
        struct slice_slice_pair key = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &key.first, (struct syntax_span){},
                                      error));
        slice_slice_pair_u32_map_put(&vn->byte_bounds, key, e->value);
    }
    struct slice_slice_pair_fragment_decl_map fragments = TAKE(&vn->fragments);
    EACH (e, fragments) {
        struct slice_slice_pair key = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &key.first, e->value.span, error));
        slice_slice_pair_fragment_decl_map_put(&vn->fragments, key, e->value);
    }
    struct slice_named_slot_list_map named_slots = TAKE(&vn->named_slots);
    EACH (e, named_slots) {
        struct slice comp = e->key;
        rewriter_resolve(self, SCOPE_KIND_COMPONENT, &comp);
        slice_named_slot_list_map_put(&vn->named_slots, comp, e->value);
    }
    struct slice_chrome_decl_map chrome = TAKE(&vn->chrome);
    EACH (e, chrome) {
        struct slice comp = e->key;
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &comp, e->value.span, error));
        slice_chrome_decl_map_put(&vn->chrome, comp, e->value);
    }
    EACH (r, vn->refinements) {
        struct refinement_target *t = &r->target;
        switch (t->kind) {
        case REFINEMENT_TARGET_SHAPE_FIELD:
            rewriter_resolve(self, SCOPE_KIND_CALL, &t->shape_field.shape);
            break;
        case REFINEMENT_TARGET_FN_PARAM:
            rewriter_resolve(self, SCOPE_KIND_CALL, &t->fn_param.func);
            break;
        case REFINEMENT_TARGET_FN_RET:
            rewriter_resolve(self, SCOPE_KIND_CALL, &t->fn_ret.func);
            break;
        case REFINEMENT_TARGET_PROP:
            rewriter_resolve(self, SCOPE_KIND_COMPONENT, &t->prop.component);
            break;
        case REFINEMENT_TARGET_STATE:
            rewriter_resolve(self, SCOPE_KIND_COMPONENT, &t->state.component);
            break;
        case REFINEMENT_TARGET_ACTION_PARAM:
            rewriter_resolve(self, SCOPE_KIND_COMPONENT, &t->action_param.component);
            break;
        case REFINEMENT_TARGET_DATA:
            rewriter_resolve(self, SCOPE_KIND_CALL, &t->data.name);
            break;
        }
    }
    EACH (d, vn->data_decls) {
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &d->name, d->span, error));
        TRY(rewriter_ty(self, &d->ty, error));
        if (d->inline_expr.some)
            TRY(rewriter_expr(self, &d->inline_expr.value, error));
    }
    EACH (a, vn->asserts) {
        TRY(rewriter_expr(self, &a->lhs, error));
        if (a->rhs.some)
            TRY(rewriter_expr(self, &a->rhs.value, error));
    }
    EACH (sc, vn->assert_scenarios) {
        TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_COMPONENT, &sc->component, sc->span, error));
        EACH (arg, sc->args)
            TRY(rewriter_expr(self, &arg->value, error));
        EACH (step, sc->steps) {
            if (step->kind == ASSERT_STEP_DO) {
                EACH (arg, step->do_.args)
                    TRY(rewriter_expr(self, arg, error));
            } else {
                TRY(rewriter_expr(self, &step->expect.lhs, error));
                if (step->expect.rhs.some)
                    TRY(rewriter_expr(self, &step->expect.rhs.value, error));
            }
        }
    }
    rewriter_place(self, DIALS_PLACE_ROOT);
    EACH (p, vn->previews) {
        EACH (opt, p->options)
            TRY(rewriter_expr(self, &opt->value, error));
        EACH (b, p->provides)
            TRY(rewriter_expr(self, &b->expr, error));
        TRY(rewriter_nodes(self, &p->body, error));
    }
    EACH (e, vn->source_shapes)
        TRY(rewriter_ty(self, &e->value, error));
    return true;
}

// scope.rs:819-826
bool rewriter_property(struct rewriter *self, struct property_decl *prop, struct syntax_error *error) {
    EACH (line, prop->lines)
        if (line->form.kind == PROPERTY_FORM_EXPR)
            TRY(rewriter_expr(self, &line->form.expr, error));
    return true;
}

// scope.rs:829-831
size_t rewriter_bind(struct rewriter *self, struct slice_list names) {
    return rewriter_bind_as(self, names, false);
}

// scope.rs:834-836
// Bring actions, props or injects into scope.
static size_t rewriter_bind_callable(struct rewriter *self, struct slice_list names) {
    return rewriter_bind_as(self, names, true);
}

// scope.rs:838-848
void rewriter_unbind(struct rewriter *self, size_t mark) {
    for (uint32_t i = mark; i < self->locals.count; i++) {
        struct slice name = self->locals.at[i];
        size_t *count = slice_size_map_get(self->bound, name);
        if (count) {
            *count -= 1;
            if (*count == 0)
                slice_size_map_remove(&self->bound, name, nullptr);
        }
    }
    if (self->locals.count > mark)
        REMOVE(&self->locals, mark, self->locals.count - mark);
    if (self->callable.count > mark)
        REMOVE(&self->callable, mark, self->callable.count - mark);
}

// scope.rs:851-856
bool rewriter_callable(const struct rewriter *self, struct slice name) {
    // The innermost binding of `name` decides.
    for (uint32_t i = self->locals.count; i-- > 0;)
        if (slice_equal(self->locals.at[i], name))
            return self->callable.at[i];
    return false;
}

// scope.rs:858-869
static size_t rewriter_bind_as(struct rewriter *self, struct slice_list names, bool callable) {
    size_t mark = self->locals.count;
    EXTEND(&self->locals, names);
    for (uint32_t i = mark; i < self->locals.count; i++)
        *slice_size_map_entry(&self->bound, self->locals.at[i], nullptr) += 1;
    if (self->callable.count > self->locals.count)
        REMOVE(&self->callable, self->locals.count, self->callable.count - self->locals.count);
    while (self->callable.count < self->locals.count)
        PUSH(&self->callable, callable);
    if (self->seen)
        for (uint32_t i = mark; i < self->locals.count; i++)
            slice_set_add(&self->seen->bound, self->locals.at[i]);
    return mark;
}

// scope.rs:871-873
bool rewriter_local(const struct rewriter *self, struct slice name) {
    return slice_size_map_has(self->bound, name);
}

// scope.rs:875-882
bool rewriter_params(struct rewriter *self, struct syntax_ast_param_list *params,
                     struct syntax_error *error) {
    EACH (p, *params)
        if (p->ty.some)
            TRY(rewriter_ty(self, &p->ty.value, error));
    return true;
}

// scope.rs:884-949
bool rewriter_ty(struct rewriter *self, struct type_expr *ty, struct syntax_error *error) {
    if (ty->kind == TYPE_EXPR_NAMED && self->seen)
        slice_set_add(&self->seen->typed, ty->named.name);
    switch (ty->kind) {
    case TYPE_EXPR_NAMED:
        return rewriter_named_ty(self, ty, error);
    case TYPE_EXPR_ENUM:
    case TYPE_EXPR_INFER:
        return true;
    case TYPE_EXPR_ID: {
        struct slice_option to = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, ty->id.entity);
        if (to.some && slice_set_has(*self->scope->shapes, to.value))
            return syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &ty->id.entity, ty->id.span,
                                             error);
        return true;
    }
    case TYPE_EXPR_OPTION:
        return rewriter_ty(self, ty->option.item, error);
    case TYPE_EXPR_LIST:
        return rewriter_ty(self, ty->list.item, error);
    case TYPE_EXPR_BOUNDED_LIST:
        return rewriter_ty(self, ty->bounded_list.item, error);
    case TYPE_EXPR_ACTION: {
        if (ty->action.params.some) {
            EACH (p, ty->action.params.value)
                TRY(rewriter_ty(self, p, error));
            return true;
        }
        struct slice_option to = syntax_scope_scope_get(self->scope, SCOPE_KIND_CALL, TEXT("action"));
        if (to.some && slice_set_has(*self->scope->shapes, to.value)) {
            struct slice name = TEXT("action");
            struct syntax_span span = ty->action.span;
            TRY(syntax_scope_scope_rename(self->scope, SCOPE_KIND_CALL, &name, span, error));
            *ty = (struct type_expr){.kind = TYPE_EXPR_NAMED, .named = {name, span}};
        }
        return true;
    }
    }
    UNREACHABLE("type expression kind");
}

// scope.rs:951-955
void rewriter_source(struct rewriter *self, struct slice name, struct syntax_span span) {
    if (self->seen) {
        bool fresh = false;
        struct syntax_span *at = slice_syntax_span_map_entry(&self->seen->sources, name, &fresh);
        if (fresh)
            *at = span;
    }
}
