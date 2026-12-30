// contract/types/src/actions.rs
#include "types.h"

struct write_shadow_context {
    const struct actions_cx *self;
    const struct collection_write *write;
    const struct lets *lets;
};

// actions.rs:355
static struct slice_syntax_span_pair write_shadow_binding(void *context, struct ref binding) {
    const struct write_shadow_context *w = context;
    return actions_cx_write_shadow(w->self, w->write->target, w->write->action, binding, w->lets);
}

// actions.rs:255-573
bool actions_cx_stmt(struct actions_cx *self, const struct stmt *stmt, const struct types_scope *scope,
                     const struct lets *lets, struct type_error *error) {
    const struct ast_component *c = self->c;
    const struct types_shapes *shapes = self->shapes;
    switch (stmt->kind) {
    case STMT_LET:
        UNREACHABLE("bound by the block");
    case STMT_ASSIGN: {
        const struct slice target = stmt->assign.target;
        const struct expr *expr = &stmt->assign.expr;
        const struct syntax_span span = stmt->assign.span;
        struct slice_syntax_span_pair *bound_at = nullptr;
        EACH_BACK (bound, lets->bound) {
            if (slice_equal(bound->first, target)) {
                bound_at = bound;
                break;
            }
        }
        if (bound_at)
            return sink_err(
                TEXT("type-let-reassign"),
                format("`{}` is the `let` on line {}, and a local is never reassigned: choose its value "
                       "where it is bound, `let {} = cond ? this : that`; or give the new value its own "
                       "`let`, or make `{}` a `state`",
                       target, bound_at->second.line, target, target),
                span, error);
        size_t *state = slice_size_map_get(self->names->states, target);
        if (!state) {
            // A mutation's slot may be assigned (`session = none`); its type is `option<T>` and is never inferred
            // from here.
            size_t *mutation = slice_size_map_get(self->names->mutations, target);
            if (mutation) {
                struct types_ty t = {};
                TRY(inference_infer(expr, scope, shapes, &t, error));
                struct types_ty mt = {.kind = TYPES_TY_OPTION,
                                      .option = BOX(types_ty_clone(&self->ct->mutations.at[*mutation]))};
                if (!enums_accepts_write(&mt, expr, &t, scope, shapes))
                    return sink_err(TEXT("type-assign"), enums_assignment_error(target, &mt, expr, &t), span,
                                    error);
                return true;
            }
            if (slice_set_has(shapes->route_components, c->name) && shapes->route_slot.some
                && slice_equal(shapes->route_slot.value, target)) {
                struct types_ty t = {};
                TRY(inference_infer(expr, scope, shapes, &t, error));
                struct types_ty router = {.kind = TYPES_TY_RECORD, .record = TEXT("Router")};
                if (t.kind != TYPES_TY_UNKNOWN && !types_ty_equal(&t, &router))
                    return sink_err(TEXT("type-assign"),
                                    format("`{}` is `Router`, cannot assign `{}`", target, types_ty_text(&t)),
                                    span, error);
                return true;
            }
            if (slice_types_ty_u8_list_pair_map_has(shapes->static_data, target))
                return sink_err(
                    TEXT("type-assign-const"),
                    format("`{}` is a build-time `data` binding and cannot be reassigned", target), span,
                    error);
            return sink_err(TEXT("type-assign-not-state"),
                            format("`{}` is not a state or a mutation", target), span, error);
        }
        const size_t si = *state;
        struct types_ty t = {};
        TRY(inference_infer(expr, scope, shapes, &t, error));
        struct types_ty *slot = &self->ct->slots.at[si];
        if (enums_contains(slot) || ids_contains(slot) || types_ty_contains_list_maximum(slot)) {
            if (!enums_accepts_write(slot, expr, &t, scope, shapes))
                return sink_err(TEXT("type-assign"), enums_assignment_error(target, slot, expr, &t), span,
                                error);
            PUSH(&self->written, si);
            return true;
        }
        struct types_ty_option unified = types_ty_unify(slot, &t);
        if (!unified.some)
            return sink_err(TEXT("type-assign"), enums_assignment_error(target, slot, expr, &t), span, error);
        self->ct->slots.at[si] = unified.value;
        PUSH(&self->written, si);
        break;
    }
    case STMT_COMMAND: {
        const struct slice name = stmt->command.name;
        const struct expr_list args = stmt->command.args;
        const struct syntax_span span = stmt->command.span;
        const struct collection_write *write = nullptr;
        if (shapes->collections)
            write = syntax_span_collection_write_map_get(shapes->collections->writes, span);
        if (write) {
            struct write_shadow_context context = {self, write, lets};
            return collections_check_write(write, args, scope, shapes, span, write_shadow_binding, &context,
                                           error);
        }
        // A native module's send that answers nothing (LLP 1133.004 D5): its one options record, as a `send`'s
        // arguments are.
        if (slice_set_has(shapes->effects, name)) {
            struct types_ty_list params = {};
            for (size_t i = 0; i < args.count; i++) {
                struct types_ty param = {};
                TRY(types_source_argument(&args.at[i], i, name, scope, shapes, &param, error));
                PUSH(&params, param);
            }
            return types_record_source(self->ct, name, params, (struct types_ty){.kind = TYPES_TY_UNIT}, span,
                                       error);
        }
        // Check prop and inject arguments here, then check the target action after lifting (LLP 1089 D1, D7).
        if (!slice_list_has(HOST_COMMANDS, name)) {
            struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
            if (found.some && found.value.first.kind == REF_PROP
                && found.value.second->kind == TYPES_TY_ACTION)
                return calls_prop_args(name, found.value.second->action, args, scope, shapes, span, error);
        }
        // Refused as ambiguous (LLP 1089 D1): not a host command's too.
        if (syntax_span_set_has(shapes->ambiguous, span))
            return true;
        TRY(account_other(name, span, error));
        return checks_check_command(name, args, scope, shapes, c->name, span, error);
    }
    case STMT_CALL:
        return calls_check(stmt, self->lifted, self->names, self->ct, scope, shapes, self->bindings, error);
    case STMT_SEND: {
        const struct slice target = stmt->send.target;
        const struct slice source = stmt->send.source;
        const struct expr_list args = stmt->send.args;
        const struct syntax_span span = stmt->send.span;
        size_t *mutation = slice_size_map_get(self->names->mutations, target);
        if (!mutation)
            return sink_err(
                TEXT("type-send-not-mutation"),
                format("`{}` is not a mutation: declare `mutation {} as shape T`", target, target), span,
                error);
        const size_t mi = *mutation;
        TRY(mutations_send_key(&c->mutations.at[mi], mi, stmt, self->ct, scope, shapes, error));
        if (slice_in(source, "startActivity", "updateActivity", "endActivity"))
            TRY(activities_send(source, args, scope, shapes, &self->ct->mutations.at[mi], span, error));
        struct types_ty result = types_ty_clone(&self->ct->mutations.at[mi]);
        struct types_ty_list_option own = {};
        if (slice_equal(source, SHARE_SEND)) {
            struct types_ty_list shared = {};
            TRY(commands_share_send(args, scope, shapes, &result, span, &shared, error));
            own.some = true;
            own.value = shared;
        } else {
            TRY(text_ranges_send(source, args, scope, shapes, &result, span, &own, error));
        }
        const bool built_in = own.some;
        struct types_ty_list params = own.some ? own.value : (struct types_ty_list){};
        if (!built_in) {
            for (size_t i = 0; i < args.count; i++) {
                struct types_ty_option option = activities_option_type(source, i);
                struct types_ty param = {};
                if (option.some)
                    param = option.value;
                else
                    TRY(types_source_argument(&args.at[i], i, source, scope, shapes, &param, error));
                PUSH(&params, param);
            }
        }
        if (args.count == 0 && slice_in(source, "exactSignIn", "exactSignOut"))
            TRY(account_fields(source, &result, shapes, span, error));
        else
            TRY(account_other(source, span, error));
        return types_record_source(self->ct, source, params, result, span, error);
    }
    case STMT_MORE: {
        const struct slice target = stmt->more.target;
        if (!types_scope_paginated_resource(scope, target))
            return sink_err(TEXT("type-more-not-paginated"),
                            format("`more {}` needs a resource declared with `pages`", target),
                            stmt->more.span, error);
        break;
    }
    case STMT_RETRY: {
        const struct slice target = stmt->retry.target;
        const struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
        if (!(found.some && found.value.first.kind == REF_RESOURCE
              && found.value.first.resource < c->resources.count))
            return sink_err(TEXT("type-retry-not-resource"),
                            format("name a resource after `retry` instead of `{}`", target), stmt->retry.span,
                            error);
        break;
    }
    case STMT_REFRESH: {
        const struct slice target = stmt->refresh.target;
        const struct syntax_span span = stmt->refresh.span;
        bool served = false;
        if (shapes->collections) {
            const struct collection_decl *decl = collections_collection(shapes->collections, target, span);
            served = decl && decl->served.some;
        }
        if (served)
            return sink_err(
                TEXT("lower-collection-refresh"),
                format("`{}` is asked again when it opens; refreshing a served collection is later work",
                       target),
                span, error);
        bool declared = false;
        EACH (resource, c->resources) {
            if (slice_equal(resource->name, target)) {
                declared = true;
                break;
            }
        }
        if (!declared)
            return sink_err(TEXT("type-refresh-not-resource"), format("`{}` is not a resource", target), span,
                            error);
        break;
    }
    case STMT_IF: {
        struct types_ty ty = {};
        struct type_error cond_error = {};
        if (inference_infer(&stmt->if_.cond, scope, shapes, &ty, &cond_error)) {
            if (ty.kind != TYPES_TY_BOOL)
                sink_sink_push(self->sink, type_error_dependent_if(type_error_new(TEXT("type-condition"),
                                                                                  TEXT("`if` needs a bool"),
                                                                                  expr_span(&stmt->if_.cond)),
                                                                   ty.kind == TYPES_TY_UNKNOWN));
        } else {
            sink_sink_push(self->sink, cond_error);
        }
        actions_cx_block(self, stmt->if_.then, scope, lets);
        actions_cx_block(self, stmt->if_.otherwise, scope, lets);
        break;
    }
    case STMT_MATCH: {
        const struct expr *subject = &stmt->match.subject;
        const struct syntax_span span = stmt->match.span;
        struct types_ty ts = {};
        TRY(inference_infer(subject, scope, shapes, &ts, error));
        if (ts.kind != TYPES_TY_OPTION)
            return sink_err_for_type(&ts, TEXT("type-match-subject"),
                                     format("`match` needs an option, given `{}`", types_ty_text(&ts)),
                                     expr_span(subject), error);
        struct types_scope inner_scope = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list pushed = {};
        PUSH(&pushed, {stmt->match.some.first, {.kind = REF_LOCAL, .local = 0}, types_ty_clone(ts.option)});
        types_scope_push(&inner_scope, pushed);
        if (shapes->collections) {
            struct lets inner_lets = lets_clone(lets);
            const struct syntax_span *named =
                syntax_span_syntax_span_map_get(shapes->collections->names, span);
            PUSH(&inner_lets.patterns, {stmt->match.some.first, named ? *named : span});
            actions_cx_block(self, stmt->match.some.second, &inner_scope, &inner_lets);
        } else {
            actions_cx_block(self, stmt->match.some.second, &inner_scope, lets);
        }
        actions_cx_block(self, stmt->match.none, scope, lets);
        break;
    }
    case STMT_MATCH_ARMS: {
        const struct expr *subject = &stmt->match_arms.subject;
        const struct syntax_span span = stmt->match_arms.span;
        struct match_kind kind = {};
        TRY(match_arms_classify(subject, stmt->match_arms.outcome, scope, shapes, &kind, error));
        struct slice_set covered = {};
        bool has_wildcard = false;
        EACH (arm, stmt->match_arms.arms) {
            struct slice_types_ty_pair_list bindings = {};
            struct type_error arm_error = {};
            if (!match_arms_check_arm_pattern(&kind, &arm->pattern, arm->span, shapes, &covered,
                                              &has_wildcard, &bindings, &arm_error)) {
                sink_sink_push(self->sink, arm_error);
                continue;
            }
            struct types_scope inner_scope = types_scope_clone(scope);
            if (bindings.count) {
                struct slice_ref_types_ty_triple_list pushed = {};
                for (uint32_t i = 0; i < bindings.count; i++)
                    PUSH(&pushed,
                         {bindings.at[i].first, {.kind = REF_LOCAL, .local = i}, bindings.at[i].second});
                types_scope_push(&inner_scope, pushed);
            }
            actions_cx_block(self, arm->body, &inner_scope, lets);
        }
        TRY(match_arms_check_exhaustive(&kind, covered, has_wildcard, span, shapes, error));
        break;
    }
    }
    return true;
}

// The names read by a statement's arguments, then by its mutation's key (`send ... key`).
static void names_of_args(const struct stmt *stmt, struct expr_list args, struct slice_list *bound,
                          struct slice_syntax_span_pair_list *reads) {
    EACH (arg, args)
        actions_names(arg, bound, reads);
    const struct expr *key = stmt_send_key(stmt);
    if (key)
        actions_names(key, bound, reads);
}

// actions.rs:578-616
struct type_error_option actions_read_too_early(const struct stmt *stmt, const struct types_scope *scope,
                                                const struct lets *lets) {
    if (!lets->later.count)
        return (struct type_error_option){};
    struct slice_list bound = {};
    struct slice_syntax_span_pair_list reads = {};
    switch (stmt->kind) {
    case STMT_LET:
        actions_names(&stmt->let.expr, &bound, &reads);
        break;
    case STMT_ASSIGN:
        actions_names(&stmt->assign.expr, &bound, &reads);
        break;
    case STMT_COMMAND:
        names_of_args(stmt, stmt->command.args, &bound, &reads);
        break;
    case STMT_SEND:
        names_of_args(stmt, stmt->send.args, &bound, &reads);
        break;
    case STMT_CALL:
        names_of_args(stmt, stmt->call.args, &bound, &reads);
        break;
    case STMT_IF:
        actions_names(&stmt->if_.cond, &bound, &reads);
        break;
    case STMT_MATCH:
        actions_names(&stmt->match.subject, &bound, &reads);
        break;
    case STMT_MATCH_ARMS:
        actions_names(&stmt->match_arms.subject, &bound, &reads);
        if (stmt->match_arms.outcome && stmt->match_arms.outcome->gate)
            actions_names(stmt->match_arms.outcome->gate, &bound, &reads);
        break;
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY:
        break;
    }
    EACH (reading, reads) {
        const struct slice_syntax_span_pair *declared = nullptr;
        EACH (decl, lets->later) {
            if (slice_equal(decl->first, reading->first)) {
                declared = decl;
                break;
            }
        }
        if (declared && !types_scope_lookup(scope, reading->first).some)
            return (struct type_error_option){
                true,
                type_error_new(
                    TEXT("type-let-before-declaration"),
                    format("`{}` is read before the `let` on line {} declares it: a local is visible only "
                           "to the statements after it",
                           reading->first, declared->second.line),
                    reading->second)};
    }
    return (struct type_error_option){};
}

// actions.rs:619-631
void actions_names(const struct expr *e, struct slice_list *bound, struct slice_syntax_span_pair_list *out) {
    if (e->kind == EXPR_IDENT && !slice_list_has(*bound, e->ident.name))
        PUSH(out, {e->ident.name, e->ident.span});
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    EACH (operand, operands) {
        const uint32_t depth = bound->count;
        EXTEND(bound, operand->second.names);
        if (operand->second.index.some)
            PUSH(bound, operand->second.index.value);
        actions_names(operand->first, bound, out);
        bound->count = depth;
    }
}
