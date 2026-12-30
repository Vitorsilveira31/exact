// contract/types/src/holes.rs
#include "types.h"

static struct expected holes_expected_ty(struct types_ty ty);
static struct expected holes_expected_slot(struct types_ty_list list, uint32_t i);
static struct types_ty holes_resolved_or_unknown(const struct types_shapes *shapes,
                                                 const struct type_expr *te);
static struct types_ty holes_page_cursor_or_unknown(const struct types_shapes *shapes,
                                                    const struct resource_pages *pages);
static struct types_ty_list holes_source_params(const struct ast_file *file,
                                                const struct types_shapes *shapes, struct slice name);

// holes.rs:377-497
void hole_walker_check_component(struct hole_walker *self, const struct ast_component *c,
                                 const struct component_types *ct, const struct types_scope *scope) {
    for (uint32_t i = 0; i < c->states.count; i++) {
        const struct ast_binding *st = &c->states.at[i];
        const struct expr *inner = &st->expr;
        struct expected exp = holes_expected_slot(ct->slots, i);
        if (st->expr.kind == EXPR_TYPED) {
            inner = st->expr.typed.value;
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            struct type_error error;
            exp = types_shapes_resolve(&self->types->shapes, &st->expr.typed.type, &ty, &error)
                      ? holes_expected_ty(ty)
                      : (struct expected){EXPECTED_ANY};
        }
        hole_walker_check_expr(self, inner, &exp, format("state {}", st->name), scope, c);
    }

    for (uint32_t i = 0; i < c->derives.count; i++) {
        const struct ast_binding *d = &c->derives.at[i];
        struct expected exp = holes_expected_slot(ct->derives, i);
        hole_walker_check_expr(self, &d->expr, &exp, format("derive {}", d->name), scope, c);
    }

    for (uint32_t i = 0; i < c->resources.count; i++) {
        const struct resource_decl *r = &c->resources.at[i];
        struct types_ty_list src_params = holes_source_params(self->file, &self->types->shapes, r->source);
        struct types_scope_option request = {};
        if (r->pages.some) {
            const struct resource_pages *pages = &r->pages.value;
            const struct types_shapes *shapes = &self->types->shapes;
            struct types_ty page = holes_resolved_or_unknown(shapes, &r->shape);
            struct types_ty cursor = holes_page_cursor_or_unknown(shapes, pages);
            struct types_scope next = types_scope_page_next(scope, pages, &page, &cursor);
            request = (struct types_scope_option){true, types_scope_page_args(scope, pages, &cursor)};
            struct types_ty option = {TYPES_TY_OPTION, .option = BOX(cursor)};
            struct expected exp = holes_expected_ty(option);
            hole_walker_check_expr(self, &pages->next, &exp, format("resource {} next", r->name), &next, c);
        }
        const struct types_scope *arg_scope = request.some ? &request.value : scope;
        for (uint32_t idx = 0; idx < r->args.count; idx++) {
            struct expected exp = holes_expected_slot(src_params, idx);
            hole_walker_check_expr(self, &r->args.at[idx], &exp, format("resource {}", r->name), arg_scope,
                                   c);
        }
        if (r->gate.some) {
            struct expected exp = holes_expected_ty((struct types_ty){TYPES_TY_BOOL});
            hole_walker_check_expr(self, &r->gate.value, &exp, format("resource {} gate", r->name), scope, c);
        }
    }

    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        struct types_scope ascope = types_scope_clone(scope);
        struct types_ty_list param_tys =
            ai < ct->actions.count ? ct->actions.at[ai] : (struct types_ty_list){};
        for (uint32_t pi = 0; pi < a->params.count; pi++) {
            const struct syntax_ast_param *p = &a->params.at[pi];
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            if (pi < param_tys.count)
                ty = param_tys.at[pi];
            else if (p->ty.some)
                ty = holes_resolved_or_unknown(&self->types->shapes, &p->ty.value);
            ascope = holes_scope_with(&ascope, p->name, (struct ref){REF_PARAM, .param = pi}, ty);
        }
        EACH (req, a->requires) {
            struct expected exp = holes_expected_ty((struct types_ty){TYPES_TY_BOOL});
            hole_walker_check_expr(self, &req->expr, &exp, format("action {} requires", a->name), &ascope, c);
        }
        hole_walker_check_stmts(self, a->body, &ascope, c);
    }

    hole_walker_check_nodes(self, c->view, scope, c);
}

// holes.rs:499-619
void hole_walker_check_stmts(struct hole_walker *self, struct stmt_list stmts,
                             const struct types_scope *scope, const struct ast_component *c) {
    struct types_scope current = types_scope_clone(scope);
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_ASSIGN: {
            struct expected exp = {EXPECTED_ANY};
            struct ref_types_ty_ref_pair_option found = types_scope_lookup(&current, s->assign.target);
            if (found.some && found.value.second->kind != TYPES_TY_UNKNOWN)
                exp = holes_expected_ty(*found.value.second);
            hole_walker_check_expr(self, &s->assign.expr, &exp, format("assign {}", s->assign.target),
                                   &current, c);
            break;
        }
        case STMT_LET: {
            struct expected any = {EXPECTED_ANY};
            hole_walker_check_expr(self, &s->let.expr, &any, format("let {}", s->let.name), &current, c);
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            struct type_error error;
            if (!inference_infer(&s->let.expr, &current, &self->types->shapes, &ty, &error))
                ty = (struct types_ty){TYPES_TY_UNKNOWN};
            current = holes_scope_with(&current, s->let.name, (struct ref){REF_LOCAL, .local = 0}, ty);
            break;
        }
        case STMT_COMMAND:
            hole_walker_check_action_or_cmd_args(self, s->command.name, s->command.args, &current, c);
            break;
        case STMT_CALL:
            hole_walker_check_action_or_cmd_args(self, s->call.action, s->call.args, &current, c);
            break;
        case STMT_SEND: {
            if (s->send.key.some) {
                struct expected any = {EXPECTED_ANY};
                hole_walker_check_expr(self, &s->send.key.value, &any, TEXT("send key"), &current, c);
            }
            struct types_ty_list src_params =
                holes_source_params(self->file, &self->types->shapes, s->send.source);
            for (uint32_t i = 0; i < s->send.args.count; i++) {
                struct expected exp = holes_expected_slot(src_params, i);
                hole_walker_check_expr(self, &s->send.args.at[i], &exp, format("send {}", s->send.source),
                                       &current, c);
            }
            break;
        }
        case STMT_IF: {
            struct expected cond = holes_expected_ty((struct types_ty){TYPES_TY_BOOL});
            hole_walker_check_expr(self, &s->if_.cond, &cond, TEXT("if condition"), &current, c);
            hole_walker_check_stmts(self, s->if_.then, &current, c);
            hole_walker_check_stmts(self, s->if_.otherwise, &current, c);
            break;
        }
        case STMT_MATCH: {
            struct expected option_of = {EXPECTED_OPTION_OF};
            hole_walker_check_expr(self, &s->match.subject, &option_of, TEXT("match subject"), &current, c);
            struct types_ty subject_ty = {TYPES_TY_UNKNOWN};
            struct type_error error;
            struct types_ty inner_ty = {TYPES_TY_UNKNOWN};
            if (inference_infer(&s->match.subject, &current, &self->types->shapes, &subject_ty, &error)
                && subject_ty.kind == TYPES_TY_OPTION)
                inner_ty = *subject_ty.option;
            struct types_scope some_scope = holes_scope_with(&current, s->match.some.first,
                                                             (struct ref){REF_BOUND, .bound = 0}, inner_ty);
            hole_walker_check_stmts(self, s->match.some.second, &some_scope, c);
            hole_walker_check_stmts(self, s->match.none, &current, c);
            break;
        }
        case STMT_MATCH_ARMS: {
            struct expected any = {EXPECTED_ANY};
            hole_walker_check_expr(self, &s->match_arms.subject, &any, TEXT("match subject"), &current, c);
            struct types_ty subj_ty = {TYPES_TY_UNKNOWN};
            struct type_error error;
            bool subj_known =
                inference_infer(&s->match_arms.subject, &current, &self->types->shapes, &subj_ty, &error);
            EACH (arm, s->match_arms.arms) {
                struct types_scope arm_scope = hole_walker_bind_match_arm_scope(
                    self, &current, subj_known ? &subj_ty : nullptr, s->match_arms.outcome, &arm->pattern);
                hole_walker_check_stmts(self, arm->body, &arm_scope, c);
            }
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

static struct expected holes_expected_ty(struct types_ty ty) {
    return (struct expected){EXPECTED_TY, .ty = ty};
}

// The expectation of the `i`th slot, derive or argument, unless its type is not known.
static struct expected holes_expected_slot(struct types_ty_list list, uint32_t i) {
    if (i < list.count && list.at[i].kind != TYPES_TY_UNKNOWN)
        return holes_expected_ty(list.at[i]);
    return (struct expected){EXPECTED_ANY};
}

static struct types_ty holes_resolved_or_unknown(const struct types_shapes *shapes,
                                                 const struct type_expr *te) {
    struct types_ty ty = {TYPES_TY_UNKNOWN};
    struct type_error error;
    return types_shapes_resolve(shapes, te, &ty, &error) ? ty : (struct types_ty){TYPES_TY_UNKNOWN};
}

static struct types_ty holes_page_cursor_or_unknown(const struct types_shapes *shapes,
                                                    const struct resource_pages *pages) {
    struct types_ty ty = {TYPES_TY_UNKNOWN};
    struct type_error error;
    return types_shapes_page_cursor(shapes, pages, &ty, &error) ? ty : (struct types_ty){TYPES_TY_UNKNOWN};
}

// The parameter types of the source called `name`, empty when no source has that name.
static struct types_ty_list holes_source_params(const struct ast_file *file,
                                                const struct types_shapes *shapes, struct slice name) {
    struct types_ty_list out = {};
    EACH (s, file->sources) {
        if (!slice_equal(s->name, name))
            continue;
        EACH (p, s->params) {
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            if (p->ty.some)
                ty = holes_resolved_or_unknown(shapes, &p->ty.value);
            PUSH(&out, ty);
        }
        break;
    }
    return out;
}
