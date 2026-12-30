// contract/types/src/component/derives.rs
#include "../types.h"

static struct slice_slice_syntax_span_triple_option derives_untyped_literal_in(
    const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes);

// derives.rs:14-21
struct dependencies dependencies_new(const struct ast_component *c) {
    struct binding_dependencies graph = binding_dependencies_new(c->derives);
    return (struct dependencies){graph.reads, graph.order, binding_dependencies_cyclic(&graph)};
}

// derives.rs:27-51
// Derives to a fixpoint, so order does not matter and `?` fills. Each is inferred after the derives
// it reads, and its type enters the scope at once, so a set without a cycle settles in one round
// (and one to confirm) rather than one round per link of a chain.
void dependencies_settle(const struct dependencies *self, const struct ast_component *c,
                         struct component_types *ct, const struct types *types) {
    if (!c->derives.count)
        return;
    size_t first_derive = c->props.count + c->injects.count + c->states.count;
    struct types_scope scope = types_scope_for_probe(types_component_scope(types, c, ct));
    for (size_t pass = 0; pass < c->derives.count + 2; pass++) {
        bool changed = false;
        EACH (index, self->order) {
            size_t i = *index;
            // An expression over a derive not yet typed (`current.ok` while `current` is still `?`)
            // waits for a later round; the strict pass reports what never types.
            struct types_ty t = {};
            struct type_error error = {};
            if (inference_infer(&c->derives.at[i].expr, &scope, &types->shapes, &t, &error)
                && !types_ty_equal(&t, &ct->derives.at[i])) {
                types_scope_retype(&scope, first_derive + i, types_ty_clone(&t));
                ct->derives.at[i] = t;
                changed = true;
            }
        }
        if (!changed)
            break;
    }
}

// Whether `name` is a state slot whose type is not yet complete.
static bool derives_untyped_slot(void *context, struct slice name) {
    const struct types_scope *scope = context;
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    return found.some && found.value.first.kind == REF_SLOT && !types_ty_is_complete(found.value.second);
}

static bool derives_no_call(void *context, struct slice name, struct syntax_span span) {
    (void)context;
    (void)name;
    (void)span;
    return false;
}

// derives.rs:53-119
void dependencies_check(const struct dependencies *self, const struct ast_component *c,
                        struct component_types *ct, struct types_scope *scope, const struct types *types,
                        struct sink_sink *sink) {
    if (!c->derives.count)
        return;
    size_t first_derive = c->props.count + c->injects.count + c->states.count;
    LIST(result_list, struct types_ty_type_error_result);
    struct result_list results = {};
    EACH (d, c->derives) {
        struct types_ty_type_error_result result = {};
        struct types_ty t = {};
        struct type_error error = {};
        if (inference_infer(&d->expr, scope, &types->shapes, &t, &error)) {
            result.ok = true;
            result.value = t;
        } else {
            result.error = error;
        }
        PUSH(&results, result);
    }
    struct bool_list refused = {};
    for (uint32_t i = 0; i < results.count; i++) {
        const struct types_ty_type_error_result *r = &results.at[i];
        PUSH(&refused, !r->ok || (self->cyclic.at[i] && !types_ty_is_complete(&r->value)));
    }
    EACH (index, self->order) {
        size_t i = *index;
        const struct types_ty_type_error_result *r = &results.at[i];
        if (!r->ok || types_ty_is_complete(&r->value) || self->cyclic.at[i])
            continue;
        bool untyped_state = dependencies_first_free(&c->derives.at[i].expr, derives_no_call, nullptr,
                                                     derives_untyped_slot, scope)
                                 .some;
        bool read_refused = false;
        EACH (read, self->reads.at[i])
            read_refused |= refused.at[*read];
        if (untyped_state || read_refused) {
            refused.at[i] = true;
            continue;
        }
        const struct ast_binding *d = &c->derives.at[i];
        struct slice_slice_syntax_span_triple_option untyped =
            derives_untyped_literal_in(&d->expr, scope, &types->shapes);
        struct slice message;
        struct syntax_span span;
        if (untyped.some) {
            message = format(
                "cannot infer what `{}` holds in `{}`: pair it with a typed arm (`match`/`?:`) or write "
                "it where {} is declared",
                untyped.value.first, d->name, untyped.value.second);
            span = untyped.value.third;
        } else {
            message = format("cannot infer the type of `{}`: its expression needs a typed value", d->name);
            span = d->span;
        }
        results.at[i] = (struct types_ty_type_error_result){
            .ok = false, .error = type_error_new(TEXT("type-cannot-infer"), message, span)};
        refused.at[i] = true;
    }
    // Report dependencies first so the sink drops consequential errors.
    EACH (index, self->order) {
        size_t i = *index;
        const struct ast_binding *d = &c->derives.at[i];
        const struct types_ty_type_error_result *r = &results.at[i];
        if (!r->ok) {
            sink_sink_push(sink, r->error);
            continue;
        }
        bool complete = types_ty_is_complete(&r->value);
        if (!complete && self->cyclic.at[i]) {
            sink_sink_push(
                sink, type_error_new(TEXT("type-derive-cycle"),
                                     format("cannot infer the type of `{}`: it depends on itself through "
                                            "other derives",
                                            d->name),
                                     d->span));
            continue;
        }
        if (!complete && refused.at[i])
            continue;
        if (types_ty_equal(&ct->derives.at[i], &r->value))
            continue;
        types_scope_retype(scope, first_derive + i, types_ty_clone(&r->value));
        ct->derives.at[i] = types_ty_clone(&r->value);
    }
}

// The first untyped literal among `items`, with its context.
static struct slice_slice_syntax_span_triple_option derives_untyped_in_list(
    struct expr_list items, const struct types_scope *scope, const struct types_shapes *shapes) {
    EACH (item, items) {
        struct slice_slice_syntax_span_triple_option found = derives_untyped_literal_in(item, scope, shapes);
        if (found.some)
            return found;
    }
    return (struct slice_slice_syntax_span_triple_option){};
}

static struct slice_slice_syntax_span_triple_option derives_untyped_either(
    const struct expr *a, const struct expr *b, const struct types_scope *scope,
    const struct types_shapes *shapes) {
    struct slice_slice_syntax_span_triple_option found = derives_untyped_literal_in(a, scope, shapes);
    if (found.some)
        return found;
    return derives_untyped_literal_in(b, scope, shapes);
}

// derives.rs:122-230
static struct slice_slice_syntax_span_triple_option derives_untyped_literal_in(
    const struct expr *e, const struct types_scope *scope, const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (inference_infer(e, scope, shapes, &ty, &error) && types_ty_is_complete(&ty))
        return (struct slice_slice_syntax_span_triple_option){};
    struct slice_slice_syntax_span_triple_option found = {};
    switch (e->kind) {
    case EXPR_NONE:
        return (struct slice_slice_syntax_span_triple_option){
            true, {TEXT("none"), TEXT("an `option<T>`"), e->none}};
    case EXPR_LIST:
        if (!e->list.items.count)
            return (struct slice_slice_syntax_span_triple_option){
                true, {TEXT("[]"), TEXT("a `T[]`"), e->list.span}};
        return derives_untyped_in_list(e->list.items, scope, shapes);
    case EXPR_SOME:
        return derives_untyped_literal_in(e->some.value, scope, shapes);
    case EXPR_MEMBER:
        return derives_untyped_literal_in(e->member.base, scope, shapes);
    case EXPR_RECORD_UPDATE:
        found = derives_untyped_literal_in(e->record_update.base, scope, shapes);
        if (found.some)
            return found;
        return derives_untyped_in_list(e->record_update.fields, scope, shapes);
    case EXPR_CALL:
        EACH (arg, e->call.args) {
            if (arg->kind == EXPR_ARROW) {
                if (!e->call.args.count)
                    return (struct slice_slice_syntax_span_triple_option){};
                struct types_ty first = {};
                if (!inference_infer(&e->call.args.at[0], scope, shapes, &first, &error))
                    return (struct slice_slice_syntax_span_triple_option){};
                const struct types_ty *item = nullptr;
                if (first.kind == TYPES_TY_LIST)
                    item = first.list;
                else if (first.kind == TYPES_TY_BOUNDED_LIST)
                    item = first.bounded_list.item;
                else
                    return (struct slice_slice_syntax_span_triple_option){};
                struct expr_ref_types_scope_pair callback = {};
                if (!lists_callback(e->call.name, arg, *item, scope, &callback, &error))
                    return (struct slice_slice_syntax_span_triple_option){};
                found = derives_untyped_literal_in(callback.first, &callback.second, shapes);
            } else {
                found = derives_untyped_literal_in(arg, scope, shapes);
            }
            if (found.some)
                return found;
        }
        return (struct slice_slice_syntax_span_triple_option){};
    case EXPR_NAMED_ARG:
        return derives_untyped_literal_in(e->named_arg.value, scope, shapes);
    case EXPR_UNARY:
        return derives_untyped_literal_in(e->unary.operand, scope, shapes);
    case EXPR_BINARY:
        return derives_untyped_either(e->binary.left, e->binary.right, scope, shapes);
    case EXPR_TERNARY:
        // A condition cannot supply the result's missing type.
        return derives_untyped_either(e->ternary.yes, e->ternary.no, scope, shapes);
    case EXPR_MATCH: {
        struct types_ty subject = {};
        if (!inference_infer(e->match.subject, scope, shapes, &subject, &error)
            || subject.kind != TYPES_TY_OPTION)
            return (struct slice_slice_syntax_span_triple_option){};
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->match.var, {REF_LOCAL, .local = 0}, *subject.option});
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push(&inner, names);
        found = derives_untyped_literal_in(e->match.subject, scope, shapes);
        if (found.some)
            return found;
        found = derives_untyped_literal_in(e->match.some, &inner, shapes);
        if (found.some)
            return found;
        return derives_untyped_literal_in(e->match.none, scope, shapes);
    }
    case EXPR_LET: {
        struct types_ty value_ty = {};
        if (!inference_infer(e->let.value, scope, shapes, &value_ty, &error))
            return (struct slice_slice_syntax_span_triple_option){};
        struct slice_ref_types_ty_triple_list names = {};
        PUSH(&names, {e->let.name, {REF_LOCAL, .local = 0}, value_ty});
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push(&inner, names);
        found = derives_untyped_literal_in(e->let.value, scope, shapes);
        if (found.some)
            return found;
        return derives_untyped_literal_in(e->let.body, &inner, shapes);
    }
    case EXPR_ENUM_VARIANT:
        return derives_untyped_in_list(e->enum_variant.args, scope, shapes);
    case EXPR_ENUM_MATCH: {
        found = derives_untyped_literal_in(e->enum_match.subject, scope, shapes);
        if (found.some)
            return found;
        struct match_kind kind = {};
        if (!match_arms_classify(e->enum_match.subject, e->enum_match.outcome, scope, shapes, &kind, &error))
            return (struct slice_slice_syntax_span_triple_option){};
        EACH (arm, e->enum_match.arms) {
            struct types_scope inner = types_scope_clone(scope);
            struct slice_types_ty_pair_list bindings =
                match_arms_arm_bindings_lenient(&kind, &arm->pattern, shapes);
            struct slice_ref_types_ty_triple_list locals = {};
            EACH (binding, bindings)
                PUSH(&locals, {binding->first, {REF_LOCAL, .local = 0}, binding->second});
            if (locals.count)
                types_scope_push(&inner, locals);
            found = derives_untyped_literal_in(&arm->body, &inner, shapes);
            if (found.some)
                return found;
        }
        return (struct slice_slice_syntax_span_triple_option){};
    }
    case EXPR_OUTCOME_IS:
        return derives_untyped_literal_in(e->outcome_is.subject, scope, shapes);
    case EXPR_TYPED:
        return derives_untyped_literal_in(e->typed.value, scope, shapes);
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR) {
                found = derives_untyped_literal_in(&part->expr, scope, shapes);
                if (found.some)
                    return found;
            }
        }
        return (struct slice_slice_syntax_span_triple_option){};
    case EXPR_PARSE_ID:
        return derives_untyped_literal_in(e->parse_id.expr, scope, shapes);
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_IDENT:
    case EXPR_HOLE:
    case EXPR_ARROW:
        return (struct slice_slice_syntax_span_triple_option){};
    }
    return (struct slice_slice_syntax_span_triple_option){};
}
