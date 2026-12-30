// contract/types/src/calls.rs
#include "types.h"

static struct slice_option calls_similar_function(struct slice name, const struct types_scope *scope,
                                                  const struct types_shapes *shapes);

static struct u8_list calls_bytes(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}

static bool calls_is_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((unsigned char)text.at[i] >= 0x80)
            return false;
    return true;
}

static bool calls_always(void *context, struct slice action) {
    (void)context;
    (void)action;
    return true;
}

// calls.rs:804-820
bool types_calls_any_call(struct stmt_list body, bool (*visit)(void *context, struct slice), void *context) {
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_CALL:
            if (visit(context, stmt->call.action) || types_calls_any_call(stmt->call.body, visit, context))
                return true;
            break;
        case STMT_IF:
            if (types_calls_any_call(stmt->if_.then, visit, context)
                || types_calls_any_call(stmt->if_.otherwise, visit, context))
                return true;
            break;
        case STMT_MATCH:
            if (types_calls_any_call(stmt->match.some.second, visit, context)
                || types_calls_any_call(stmt->match.none, visit, context))
                return true;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms) {
                if (types_calls_any_call(arm->body, visit, context))
                    return true;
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
    }
    return false;
}

// The type of `e`, or unknown when it does not infer.
static struct types_ty calls_infer_or_unknown(const struct expr *e, const struct types_scope *scope,
                                              const struct types_shapes *shapes) {
    struct types_ty ty;
    struct type_error error;
    if (inference_infer(e, scope, shapes, &ty, &error))
        return ty;
    return (struct types_ty){TYPES_TY_UNKNOWN};
}

// A frame that binds `name` to local 0 with type `ty`.
static void calls_push_local(struct types_scope *scope, struct slice name, struct types_ty ty) {
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {name, {REF_LOCAL, .local = 0}, ty});
    types_scope_push(scope, names);
}

// calls.rs:824-889
// Each call in `body` (not in a call's body: that is its callee's own), with the scope where it stands.
void calls_each_call(struct stmt_list body, const struct types_scope *scope,
                     const struct types_shapes *shapes, struct stmt_ref_types_scope_pair_list *out) {
    struct types_scope here = types_scope_clone(scope);
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_LET: {
            struct types_ty ty = calls_infer_or_unknown(&stmt->let.expr, &here, shapes);
            calls_push_local(&here, stmt->let.name, ty);
            break;
        }
        case STMT_IF:
            calls_each_call(stmt->if_.then, &here, shapes, out);
            calls_each_call(stmt->if_.otherwise, &here, shapes, out);
            break;
        case STMT_MATCH: {
            struct types_ty subject;
            struct type_error error;
            struct types_ty inner = {TYPES_TY_UNKNOWN};
            if (inference_infer(&stmt->match.subject, &here, shapes, &subject, &error)
                && subject.kind == TYPES_TY_OPTION)
                inner = *subject.option;
            struct types_scope arm = types_scope_clone(&here);
            calls_push_local(&arm, stmt->match.some.first, inner);
            calls_each_call(stmt->match.some.second, &arm, shapes, out);
            calls_each_call(stmt->match.none, &here, shapes, out);
            break;
        }
        case STMT_MATCH_ARMS: {
            struct match_kind kind;
            struct type_error error;
            if (!match_arms_classify(&stmt->match_arms.subject, stmt->match_arms.outcome, &here, shapes,
                                     &kind, &error))
                kind = (struct match_kind){.kind = MATCH_KIND_UNKNOWN};
            EACH (arm, stmt->match_arms.arms) {
                struct types_scope inner = types_scope_clone(&here);
                struct slice_types_ty_pair_list binds =
                    match_arms_arm_bindings_lenient(&kind, &arm->pattern, shapes);
                if (binds.count) {
                    struct slice_ref_types_ty_triple_list names = {};
                    for (uint32_t i = 0; i < binds.count; i++)
                        PUSH(&names, {binds.at[i].first, {REF_LOCAL, .local = i}, binds.at[i].second});
                    types_scope_push(&inner, names);
                }
                calls_each_call(arm->body, &inner, shapes, out);
            }
            break;
        }
        case STMT_CALL:
            PUSH(out, {stmt, types_scope_clone(&here)});
            break;
        case STMT_COMMAND:
            if (types_shapes_named_origin_add(shapes, stmt->command.span))
                types_scope_push_write_id(&here, stmt->command.span, 0);
            break;
        case STMT_ASSIGN:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// Whether `candidate` names a global function: a status call, `path` with a route table, a declared
// `fn`, or a stdlib function whose table the shapes give.
static bool calls_is_global(struct slice candidate, const struct types_shapes *shapes) {
    if (slice_list_has(STATUS_CALLS, candidate) || (slice_is(candidate, "path") && shapes->routes.some)
        || slice_types_ty_list_types_ty_pair_map_has(shapes->fns, candidate))
        return true;
    struct stdlib_option f = stdlib_from_name(candidate);
    struct type_error error;
    return f.some && routes_require_table(f.value, shapes, (struct syntax_span){}, &error);
}

// Records `candidate` in `found` when it is one spelling edit from `name` and global. False when another
// candidate fits as well.
static bool calls_pick(struct slice name, struct slice candidate, const struct types_shapes *shapes,
                       struct slice_option *found) {
    if (!spelling_one_spelling_edit(calls_bytes(name), calls_bytes(candidate))
        || !calls_is_global(candidate, shapes))
        return true;
    if (found->some && !slice_equal(found->value, candidate))
        return false;
    *found = (struct slice_option){true, candidate};
    return true;
}

// calls.rs:896-995
void calls_refine(const struct ast_component *c, struct component_types *ct, const struct types *types,
                  struct handlers *names) {
    const struct types_shapes *shapes = &types->shapes;
    // One declarations scope for every caller, its callees' types refreshed
    // as calls refine them: building it again for each caller is quadratic
    // in a large root.
    struct types_scope declarations = types_component_scope(types, c, ct);
    size_t first_action = declarations.frames.at[0]->names.count - c->actions.count;
    // The first pass visits the actions in order, `first_start` being the next one; then `revisit`.
    size_t first_start = 0;
    struct size_set revisit = {};
    for (;;) {
        size_t ai;
        if (first_start < c->actions.count) {
            ai = first_start++;
        } else if (revisit.count) {
            ai = revisit.at[0];
            size_set_remove(&revisit, ai);
        } else {
            break;
        }
        if (!types_calls_any_call(c->actions.at[ai].body, calls_always, nullptr))
            continue;
        struct types_scope scope = types_scope_clone(&declarations);
        struct slice_ref_types_ty_triple_list params = {};
        for (uint32_t i = 0; i < c->actions.at[ai].params.count; i++)
            PUSH(&params, {c->actions.at[ai].params.at[i].name,
                           {REF_PARAM, .param = i},
                           types_ty_clone(&ct->actions.at[ai].at[i])});
        types_scope_push(&scope, params);
        types_scope_enter_action(&scope);
        struct stmt_ref_types_scope_pair_list calls = {};
        calls_each_call(c->actions.at[ai].body, &scope, shapes, &calls);
        struct size_list refined = {};
        EACH (call, calls) {
            const struct stmt *stmt = call->first;
            const struct types_scope *call_scope = &call->second;
            if (stmt->kind != STMT_CALL)
                continue;
            const size_t *callee = slice_size_map_get(names->actions, stmt->call.action);
            if (!callee)
                continue;
            size_t ci = *callee;
            // The whole list when it fits (a lifted callee's captures are passed too); else the call's own, at
            // the cut.
            size_t captures =
                types_scope_action_captures(&declarations, (struct ref){REF_ACTION, .action = ci});
            struct expr_list given = stmt->call.args;
            size_t from = 0;
            if (stmt->call.args.count != ct->actions.at[ci].count) {
                size_t start = stmt->call.args.count > stmt->call.authored
                                   ? stmt->call.args.count - stmt->call.authored
                                   : 0;
                given = SUBLIST(stmt->call.args, start, stmt->call.args.count);
                from = captures + stmt->call.curried;
            }
            for (uint32_t i = 0; i < given.count; i++) {
                size_t at = from + i;
                if (at >= ct->actions.at[ci].count)
                    break;
                struct types_ty t;
                struct type_error error;
                if (!inference_infer(&given.at[i], call_scope, shapes, &t, &error))
                    continue;
                // Actions are not call arguments (D1). Propagating their
                // unknown parameter types can double a type at each call.
                struct types_ty *param = &ct->actions.at[ci].at[at];
                if (calls_contains_action(&t) || types_ty_contains_enum(param)
                    || (c->actions.at[ci].params.at[at].ty.some && types_ty_contains_list_maximum(param)))
                    continue;
                struct types_ty_option u = types_ty_unify(param, &t);
                if (!u.some || types_ty_equal(param, &u.value))
                    continue;
                if (ci < first_start && at < captures && !types_ty_is_complete(param)
                    && types_ty_is_complete(&u.value))
                    size_set_add(&revisit, ci);
                *param = u.value;
                PUSH(&refined, ci);
            }
        }
        SORT(&refined, size_order);
        DEDUP(&refined, size_order);
        // The declarations are changed in place after this action's scope has gone out of use.
        EACH (ci, refined)
            types_scope_retype(&declarations, first_action + *ci,
                               (struct types_ty){TYPES_TY_ACTION,
                                                 .action = {true, types_ty_list_clone(ct->actions.at[*ci])}});
    }
}

// calls.rs:1002-1022
struct type_error_option calls_unquoted_token(enum un_op op, const struct expr *inner,
                                              const struct types_scope *scope, struct syntax_span minus) {
    if (op != UN_OP_NEG || inner->kind != EXPR_IDENT)
        return (struct type_error_option){};
    struct slice name = inner->ident.name;
    struct syntax_span at = inner->ident.span;
    bool subtraction = false;
    for (uint32_t i = 0; i < name.length && !subtraction; i++)
        subtraction = name.at[i] == '-' && i > TEXT("exact").length
                      && types_scope_lookup(scope, slice_to(name, i)).some;
    if (!slice_starts(name, TEXT("exact-")) || types_scope_lookup(scope, name).some || subtraction)
        return (struct type_error_option){};
    struct syntax_span span =
        at.line == minus.line ? syntax_span_at(minus.line, minus.col, at.end_col, minus.source_id) : at;
    struct slice message = format("unknown name `{}`: `-{}` reads as a minus and a name; if it is a platform "
                                  "token, it is a string: write `\"-{}\"`",
                                  name, name, name);
    return (struct type_error_option){true, type_error_new(TEXT("type-unknown-name"), message, span)};
}

// calls.rs:1026-1089
// Suggestions change only a refusal's text. Global functions have authored names here; lifted child
// actions do not, so scoped actions only disambiguate.
struct type_error calls_unknown_function(struct slice name, const struct types_scope *scope,
                                         const struct types_shapes *shapes, struct syntax_span span) {
    if (slice_is(name, "now"))
        return type_error_new(TEXT("type-now-renamed"), NOW_REFUSED, span);
    // The web's list operations and number formatters Contract refuses
    // (LLP 1017.003 §Diagnostics) say what to do instead.
    struct slice_option why = idioms_refusal(name);
    if (why.some)
        return type_error_new(TEXT("type-refused-idiom"), why.value, span);
    // LLP 1116.014 D1: an `empty()` outside a resource's `else` is a list's `[]`.
    if (slice_equal(name, PLACEHOLDER_EMPTY))
        return type_error_new(TEXT("type-unknown-function"),
                              TEXT("write `[]` for an empty list; `empty()` is only a resource's `else`"),
                              span);
    struct slice message = format("`{}` is not in the stdlib roster and is not an action; data comes from a "
                                  "`resource`",
                                  name);
    // The runner's own sources (the `SOURCE` of runner/src/time.rs, viewport.rs, page.rs, delivery.rs,
    // surface_record.rs, transport.rs, midi.rs), called like functions (for example: `exactTime().epochAtZero`).
    if (slice_in(name, "exactTime", "exactViewport", "exactPage", "exactDelivery", "exactSurface",
                 "exactCanvasPerformance", "exactTransport", "exactMIDI", "exactActivities")) {
        struct slice call = slice_in(name, "exactSurface", "exactCanvasPerformance")
                                ? format("{}(\"world\")", name)
                                : format("{}()", name);
        message =
            format("{}; `{}` is a source the runner answers: declare `resource r = {} as shape S` in the "
                   "root component, with a shape S of the fields you read, and read `r.field`",
                   message, name, call);
    } else {
        struct slice_option similar = calls_similar_function(name, scope, shapes);
        if (similar.some) {
            // A method's name is offered as the method (LLP 1116.015 D2).
            struct slice candidate = similar.value;
            if (slice_is(candidate, "length"))
                candidate = TEXT("x.length");
            else if (idioms_is_method(candidate))
                candidate = format("x.{}(…)", candidate);
            message = format("{}; did you mean `{}`?", message, candidate);
        }
    }
    return type_error_dependent_if(type_error_new(TEXT("type-unknown-function"), message, span),
                                   slice_is(name, "?"));
}

// calls.rs:1091-1137
static struct slice_option calls_similar_function(struct slice name, const struct types_scope *scope,
                                                  const struct types_shapes *shapes) {
    if (scope->probing || !calls_is_ascii(name) || name.length < 3 || name.length > 64)
        return (struct slice_option){};
    // Every candidate is tested in the order of the Rust chain; two different fitting candidates refuse.
    struct slice_option found = {};
    EACH (entry, shapes->fns)
        if (!calls_pick(name, entry->key, shapes, &found))
            return (struct slice_option){};
    EACH (f, STDLIB_ALL)
        if (!calls_pick(name, stdlib_name(*f), shapes, &found))
            return (struct slice_option){};
    EACH (status, STATUS_CALLS)
        if (!calls_pick(name, *status, shapes, &found))
            return (struct slice_option){};
    if (!calls_pick(name, TEXT("path"), shapes, &found))
        return (struct slice_option){};
    if (!found.some)
        return (struct slice_option){};
    EACH (frame, scope->frames) {
        EACH (entry, (*frame)->names) {
            // Expansion can append instance suffixes. The stem is only a
            // conservative ambiguity veto, never an offered correction.
            struct slice authored = entry->first;
            uint32_t hash = slice_find(authored, TEXT("#"), 0);
            if (hash != NONE)
                authored = slice_to(authored, hash);
            if (slice_equal(authored, found.value)
                || !spelling_one_spelling_edit(calls_bytes(name), calls_bytes(authored)))
                continue;
            struct ref_types_ty_ref_pair_option hit = types_scope_lookup(scope, entry->first);
            if (hit.some && (hit.value.first.kind == REF_ACTION || hit.value.first.kind == REF_PROP)
                && hit.value.second->kind == TYPES_TY_ACTION)
                return (struct slice_option){};
        }
    }
    return found;
}
