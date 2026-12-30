// contract/syntax/src/scope.rs
#include "syntax.h"

static const struct slice STATUS_CALLS_1[] = {
    TEXT("pending"), TEXT("failed"),      TEXT("failure"),    TEXT("current"),     TEXT("hasMore"),
    TEXT("capped"),  TEXT("pendingMore"), TEXT("failedMore"), TEXT("failureMore"),
};
const struct slice_list STATUS_CALLS = {(void *)STATUS_CALLS_1, 9, 0};

static struct slice_list scope_param_names(struct syntax_ast_param_list params) {
    struct slice_list names = {};
    EACH (param, params)
        PUSH(&names, param->name);
    return names;
}

// Whether `file` declares a `fn`, shape or enum of `name`.
static bool scope_declares_call(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    EACH (shape, file->shapes)
        if (slice_equal(shape->name, name))
            return true;
    EACH (decl, file->enums)
        if (slice_equal(decl->name, name))
            return true;
    return false;
}

// A call of `source` in a `pages=` route field names an external data source only when the
// file neither declares it nor sees it as a roster function (`LLP 1235` D1). A `fn` in another
// file that this file did not `use` never captures an external data source name (`scope_review.rs`).
static bool scope_is_data_source(const struct rewriter *r, const struct ast_file *file, struct slice source) {
    if (scope_kind_slice_pair_slice_map_has(r->scope->names,
                                            (struct scope_kind_slice_pair){SCOPE_KIND_CALL, source}))
        return false;
    if (r->scope->roster && r->scope->roster(source))
        return false;
    return !(r->seen && scope_declares_call(file, source));
}

// scope.rs:64-74
struct slice scope_kind_what(enum scope_kind self) {
    switch (self) {
    case SCOPE_KIND_COMPONENT:
        return TEXT("component");
    case SCOPE_KIND_CALL:
        return TEXT("shape or function");
    case SCOPE_KIND_STYLE:
        return TEXT("style");
    case SCOPE_KIND_DECORATION:
        return TEXT("decoration");
    case SCOPE_KIND_ATOM:
        return TEXT("atom");
    case SCOPE_KIND_KEYFRAMES:
        return TEXT("keyframes");
    case SCOPE_KIND_TIMELINE:
        return TEXT("timeline");
    }
    UNREACHABLE("every scope kind is listed");
}

// scope.rs:152-154
struct slice_option syntax_scope_scope_get(struct syntax_scope_scope *self, enum scope_kind kind,
                                           struct slice name) {
    struct slice *to =
        scope_kind_slice_pair_slice_map_get(self->names, (struct scope_kind_slice_pair){kind, name});
    if (!to)
        return (struct slice_option){};
    return (struct slice_option){true, *to};
}

// scope.rs:158-163
const struct elsewhere *syntax_scope_scope_elsewhere(struct syntax_scope_scope *self, enum scope_kind kind,
                                                     struct slice name) {
    struct scope_kind_slice_pair key = {kind, name};
    const struct elsewhere *e = scope_kind_slice_pair_elsewhere_map_get(*self->elsewhere, key);
    if (!e || e->unit == self->unit || scope_kind_slice_pair_slice_map_has(self->names, key))
        return nullptr;
    return e;
}

// scope.rs:167-180
struct slice_option syntax_scope_scope_foreign_shape(struct syntax_scope_scope *self, struct slice name) {
    struct slice_option to = syntax_scope_scope_get(self, SCOPE_KIND_CALL, name);
    if (to.some && slice_set_has(*self->shapes, to.value))
        return (struct slice_option){};
    struct size_slice_pair_list *owners = slice_size_slice_pair_list_map_get(*self->foreign_shapes, name);
    if (!owners)
        return (struct slice_option){};
    EACH_BACK (owner, *owners)
        if (owner->first != self->unit)
            return (struct slice_option){true, owner->second};
    return (struct slice_option){};
}

// scope.rs:186-198
bool syntax_scope_scope_resolve(struct syntax_scope_scope *self, enum scope_kind kind, struct slice name,
                                struct syntax_span span, struct slice_option *out,
                                struct syntax_error *error) {
    (void)error;
    *out = syntax_scope_scope_get(self, kind, name);
    if (out->some)
        return true;
    if (syntax_scope_scope_elsewhere(self, kind, name))
        PUSH(&self->missing, {kind, name, span});
    return true;
}

// scope.rs:204-214
void syntax_scope_scope_rename_source(struct syntax_scope_scope *self, struct slice *name,
                                      struct expr_list args, struct syntax_span span) {
    if (args.count && args.at[0].kind == EXPR_NAMED_ARG) {
        struct slice_option ignored = {};
        struct syntax_error error = {};
        syntax_scope_scope_resolve(self, SCOPE_KIND_CALL, *name, span, &ignored, &error);
    }
    struct slice_option to = syntax_scope_scope_get(self, SCOPE_KIND_CALL, *name);
    if (to.some && slice_set_has(*self->modules, to.value))
        *name = to.value;
}

// scope.rs:216-223
bool syntax_scope_scope_rename(struct syntax_scope_scope *self, enum scope_kind kind, struct slice *name,
                               struct syntax_span span, struct syntax_error *error) {
    struct slice_option to = {};
    TRY(syntax_scope_scope_resolve(self, kind, *name, span, &to, error));
    if (to.some && !slice_equal(to.value, *name))
        *name = to.value;
    return true;
}

// scope.rs:233-235
bool scope_rescope(struct ast_file *file, struct syntax_scope_scope *scope, struct syntax_error *error) {
    return scope_walk(file, rewriter_new(scope, nullptr), error);
}

// scope.rs:237-242
struct scope_seen scope_collect(struct ast_file *file) {
    struct scope_seen seen = {};
    struct syntax_scope_scope scope = syntax_scope_scope_default();
    struct syntax_error error = {};
    scope_walk(file, rewriter_new(&scope, &seen), &error);
    return seen;
}

// scope.rs:253-255
struct slice_set scope_calls(struct ast_file *file) {
    return scope_collect(file).called;
}

// scope.rs:258-260
struct slice_syntax_span_map scope_source_sites(struct ast_file *file) {
    return scope_collect(file).sources;
}

// scope.rs:263-275
struct slice_syntax_span_map scope_component_source_sites(struct ast_component *component,
                                                          void (*command)(void *context, struct slice),
                                                          void *context) {
    struct scope_seen seen = {};
    struct syntax_scope_scope scope = syntax_scope_scope_default();
    struct rewriter r = rewriter_new(&scope, &seen);
    r.command = command;
    r.command_context = context;
    struct syntax_error error = {};
    rewriter_component(&r, component, true, nullptr, TEXT(""), &error);
    return seen.sources;
}

// scope.rs:291-463
bool scope_walk(struct ast_file *file, struct rewriter r, struct syntax_error *error) {
    if (file->names.collections) {
        EACH (decl, file->names.collections->declarations) {
            struct type_expr ty = {TYPE_EXPR_NAMED, .named = {TAKE(&decl->shape), decl->shape_span}};
            TRY(rewriter_ty(&r, &ty, error));
            decl->shape = ty.named.name;
        }
    }
    EACH (m, file->modules) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_CALL, &m->name, m->span, error));
        EACH (field, m->options)
            TRY(rewriter_ty(&r, &field->ty, error));
        EACH (platform, m->words)
            EACH (field, platform->words)
                TRY(rewriter_ty(&r, &field->ty, error));
        if (m->answers.some)
            TRY(rewriter_ty(&r, &m->answers.value, error));
        EACH (ty, m->args)
            TRY(rewriter_ty(&r, ty, error));
    }
    EACH (source, file->sources) {
        TRY(rewriter_params(&r, &source->params, error));
        TRY(rewriter_ty(&r, &source->shape, error));
    }
    EACH (shape, file->shapes) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_CALL, &shape->name, shape->span, error));
        EACH (field, shape->fields)
            TRY(rewriter_ty(&r, &field->ty, error));
    }
    EACH (decl, file->enums) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_CALL, &decl->name, decl->span, error));
        EACH (variant, decl->variants)
            EACH (field, variant->fields)
                TRY(rewriter_ty(&r, &field->ty, error));
    }
    EACH (style, file->styles) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_STYLE, &style->name, style->span, error));
        if (style->base.some)
            TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_STYLE, &style->base.value, style->span, error));
        TRY(rewriter_params(&r, &style->params, error));
        size_t mark = rewriter_bind(&r, scope_param_names(style->params));
        TRY(rewriter_attrs(&r, &style->attrs, error));
        TRY(rewriter_attrs(&r, &style->media, error));
        rewriter_unbind(&r, mark);
    }
    EACH (decoration, file->decorations) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_DECORATION, &decoration->name, decoration->span,
                                      error));
        TRY(rewriter_attrs(&r, &decoration->attrs, error));
    }
    EACH (atom, file->atoms) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_ATOM, &atom->name, atom->span, error));
        TRY(rewriter_attrs(&r, &atom->attrs, error));
    }
    EACH (k, file->keyframes) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_KEYFRAMES, &k->name, k->span, error));
        EACH (frame, k->frames)
            TRY(rewriter_attrs(&r, &frame->attrs, error));
    }
    EACH (t, file->timelines)
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_TIMELINE, &t->name, t->span, error));
    rewriter_place(&r, DIALS_PLACE_FUNCTION);
    EACH (f, file->fns) {
        TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_CALL, &f->name, f->span, error));
        TRY(rewriter_params(&r, &f->params, error));
        TRY(rewriter_ty(&r, &f->ret, error));
        size_t mark = rewriter_bind(&r, scope_param_names(f->params));
        TRY(rewriter_expr(&r, &f->body, error));
        rewriter_unbind(&r, mark);
    }
    rewriter_place(&r, DIALS_PLACE_ROOT);
    if (file->routes.some) {
        struct routes_decl *routes = &file->routes.value;
        EACH (row, routes->rows) {
            if (row->component.some)
                TRY(syntax_scope_scope_rename(r.scope, SCOPE_KIND_COMPONENT, &row->component.value, row->span,
                                              error));
            if (row->guard.some && (r.defaults || r.dials))
                TRY(rewriter_expr(&r, &row->guard.value.condition, error));
            EACH (field, row->fields) {
                struct expr *value = &field->value;
                // `pages=source(args)` names an external data source (see scope_is_data_source).
                if (slice_is(field->name, "pages") && value->kind == EXPR_CALL
                    && scope_is_data_source(&r, file, value->call.name)) {
                    rewriter_source(&r, value->call.name, value->call.span);
                    TRY(rewriter_exprs(&r, &value->call.args, error));
                } else {
                    TRY(rewriter_expr(&r, value, error));
                }
            }
        }
    }
    rewriter_place(&r, DIALS_PLACE_FIXED);
    EACH (prop, file->properties)
        TRY(rewriter_property(&r, prop, error));
    for (uint32_t i = 0; i < file->components.count; i++) {
        struct ast_component *c = &file->components.at[i];
        struct slice orig_name = c->name;
        if (r.dials)
            dials_words_enter(r.dials, orig_name, i == 0);
        TRY(rewriter_component(&r, c, true, file->names.vnext, orig_name, error));
    }
    // A members block's name is the component's that lists it, not a declaration of this file's.
    if (file->members.some) {
        struct ast_component *block = &file->members.value;
        struct slice orig_name = block->name;
        TRY(rewriter_component(&r, block, false, file->names.vnext, orig_name, error));
    }
    if (file->names.vnext) {
        rewriter_place(&r, DIALS_PLACE_FIXED);
        TRY(rewriter_rescope_vnext(&r, file->names.vnext, error));
    }
    return true;
}

// scope.rs:492-505
struct rewriter rewriter_new(struct syntax_scope_scope *scope, struct scope_seen *seen) {
    return (struct rewriter){.scope = scope, .seen = seen};
}

// scope.rs:507-511
void rewriter_place(struct rewriter *self, enum dials_place place) {
    if (self->dials)
        dials_words_at(self->dials, place);
}
