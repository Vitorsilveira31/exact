// contract/types/src/component/captures.rs
#include "../types.h"

static struct slice_syntax_span_pair_option captures_handed_on(struct stmt_list body, struct slice capture);

// captures.rs:5-24
void captures_share_captures(const struct ast_component *c, struct component_types *ct) {
    struct slice_types_ty_ref_map typed = {};
    for (uint32_t i = 0; i < c->actions.count && i < ct->actions.count; i++) {
        const struct ast_action *a = &c->actions.at[i];
        const struct types_ty_list *params = &ct->actions.at[i];
        for (uint32_t j = 0; j < a->params.count && j < params->count; j++) {
            const struct syntax_ast_param *p = &a->params.at[j];
            const struct types_ty *t = &params->at[j];
            if (slice_starts(p->name, TYPES_CALLS_CAPTURE) && types_ty_is_complete(t)) {
                bool fresh = false;
                const struct types_ty **known = slice_types_ty_ref_map_entry(&typed, p->name, &fresh);
                if (fresh)
                    *known = BOX(types_ty_clone(t));
            }
        }
    }
    if (!typed.count)
        return;
    for (uint32_t i = 0; i < c->actions.count && i < ct->actions.count; i++) {
        const struct ast_action *a = &c->actions.at[i];
        struct types_ty_list *params = &ct->actions.at[i];
        for (uint32_t j = 0; j < a->params.count && j < params->count; j++) {
            const struct types_ty **known = slice_types_ty_ref_map_get(typed, a->params.at[j].name);
            if (!known)
                continue;
            struct types_ty_option unified = types_ty_unify(&params->at[j], *known);
            if (unified.some)
                params->at[j] = unified.value;
        }
    }
}

// captures.rs:29-40
struct type_error captures_untyped_capture(const struct ast_component *c, struct slice capture,
                                           struct syntax_span declared) {
    const struct ast_action *caller = nullptr;
    struct slice_syntax_span_pair_option found = {};
    for (uint32_t i = 0; i < c->actions.count && !found.some; i++) {
        found = captures_handed_on(c->actions.at[i].body, capture);
        if (found.some)
            caller = &c->actions.at[i];
    }
    struct slice message =
        TEXT("cannot infer the type of what this action prop was curried with: bind the action "
             "that calls it to a handler or call it from one");
    if (found.some) {
        struct slice caller_name = calls_shown(caller->name);
        struct slice callee_name = calls_shown(found.value.first);
        message =
            format("cannot infer the type of what `{}` carries from this binding into `{}`, which calls it: "
                   "bind `{}` to a handler or call it from one",
                   callee_name, caller_name, caller_name);
    }
    struct syntax_span span = found.some ? found.value.second : declared;
    return type_error_new(TEXT("type-cannot-infer"), message, span);
}

// captures.rs:44-71
// The call in `body` that hands `capture` on, as its callee and the binding of the prop it calls
// through.
static struct slice_syntax_span_pair_option captures_handed_on(struct stmt_list body, struct slice capture) {
    EACH (s, body) {
        struct slice_syntax_span_pair_option found = {};
        switch (s->kind) {
        case STMT_CALL: {
            bool passed = false;
            if (s->call.binding.some)
                EACH (x, s->call.args)
                    passed |= x->kind == EXPR_IDENT && slice_equal(x->ident.name, capture);
            if (passed)
                found = (struct slice_syntax_span_pair_option){true, {s->call.action, s->call.binding.value}};
            else
                found = captures_handed_on(s->call.body, capture);
            break;
        }
        case STMT_IF:
            found = captures_handed_on(s->if_.then, capture);
            if (!found.some)
                found = captures_handed_on(s->if_.otherwise, capture);
            break;
        case STMT_MATCH:
            found = captures_handed_on(s->match.some.second, capture);
            if (!found.some)
                found = captures_handed_on(s->match.none, capture);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms) {
                found = captures_handed_on(arm->body, capture);
                if (found.some)
                    break;
            }
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
        if (found.some)
            return found;
    }
    return (struct slice_syntax_span_pair_option){};
}

static bool captures_no_call(void *context, struct slice name, struct syntax_span span) {
    (void)context;
    (void)name;
    (void)span;
    return false;
}

static bool captures_in_scope(void *context, struct slice name) {
    const struct types_scope *scope = context;
    return types_scope_lookup(scope, name).some;
}

// captures.rs:75-77
// The first name in `e` the component declares: state a placeholder's arguments may not read
// (LLP 1048.003 D6).
struct slice_syntax_span_pair_option captures_reads_state(const struct expr *e,
                                                          const struct types_scope *scope) {
    return dependencies_first_free(e, captures_no_call, nullptr, captures_in_scope, (void *)scope);
}

// captures.rs:79-93
struct types_scope captures_state_scope(const struct ast_component *c, const struct component_types *ct) {
    struct types_scope scope = types_scope_default();
    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < c->props.count; i++)
        PUSH(&names, {c->props.at[i].name, {REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])});
    for (uint32_t j = 0; j < c->injects.count; j++) {
        uint32_t i = c->props.count + j;
        PUSH(&names, {c->injects.at[j].name, {REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])});
    }
    types_scope_push(&scope, names);
    return scope;
}

// captures.rs:97-132
// An empty list or option can get its type from a write. Replay later initializers in dependency
// order so copies and calls see the new type.
void captures_revisit_initializers(const struct ast_component *c, struct component_types *ct,
                                   const struct types *types, struct inline_owner_list_option owners,
                                   struct sink_sink *sink) {
    struct types_scope scope = captures_state_scope(c, ct);
    for (uint32_t i = 0; i < c->states.count; i++) {
        const struct ast_binding *state = &c->states.at[i];
        bool root = true;
        if (owners.some && i < owners.value.count)
            root = owners.value.at[i].kind == INLINE_OWNER_ROOT;
        if (i > 0 && root && ct->slots.at[i].kind != TYPES_TY_UNKNOWN) {
            struct types_ty ty = {};
            struct type_error error = {};
            if (!component_state_type(state, &scope, &types->shapes, &ty, &error)) {
                sink_sink_push(sink, error);
            } else {
                struct types_ty_option unified =
                    types_fits(&ct->slots.at[i], &ty, &state->expr, &scope, &types->shapes);
                if (unified.some) {
                    ct->slots.at[i] = unified.value;
                } else {
                    struct slice message =
                        format("the initializer of `{}` has type {}, but its writes require {}", state->name,
                               types_ty_text(&ty), types_ty_text(&ct->slots.at[i]));
                    sink_sink_push(sink, type_error_new(TEXT("type-state-initializer"), message,
                                                        expr_span(&state->expr)));
                }
            }
        }
        types_scope_push_name(&scope, (struct slice_ref_types_ty_triple){state->name,
                                                                         {REF_SLOT, .slot = i},
                                                                         types_ty_clone(&ct->slots.at[i])});
    }
}
