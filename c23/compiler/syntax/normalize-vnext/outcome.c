// contract/syntax/src/normalize_vnext/outcome.rs
#include "../syntax.h"

static const struct expr *option_expr(const struct expr_option *option) {
    return option->some ? &option->value : nullptr;
}

static struct expr ident_of(struct slice name, struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

static struct expr failure_of(struct slice name, struct syntax_span nspan, struct syntax_span sp) {
    return (struct expr){EXPR_CALL,
                         .call = {TEXT("failure"), LIST_OF(struct expr_list, ident_of(name, nspan)), sp}};
}

static void rewrite_exprs(struct expr_list exprs, struct outcome_ctx *ctx) {
    EACH (e, exprs)
        outcome_rewrite_outcome_expr(e, ctx);
}

// outcome.rs:26-142
void outcome_rewrite_component_outcomes(struct ast_component *c, struct ast_shape_decl_list shapes) {
    struct slice_expr_option_map res_gates = {};
    EACH (r, c->resources) {
        struct expr_option gate_ref = {};
        if (r->gate.some)
            gate_ref = (struct expr_option){true, ident_of(format("__gate_{}", r->name), r->span)};
        slice_expr_option_map_put(&res_gates, r->name, gate_ref);
    }
    struct slice_bool_bool_pair_map res_shape_fields = {};
    EACH (r, c->resources) {
        if (r->pages.some || r->shape.kind != TYPE_EXPR_NAMED)
            continue;
        const struct ast_shape_decl *shape = nullptr;
        EACH (s, shapes)
            if (slice_equal(s->name, r->shape.named.name)) {
                shape = s;
                break;
            }
        if (!shape)
            continue;
        bool has_ok = false, has_err = false;
        EACH (f, shape->fields) {
            has_ok |= slice_is(f->name, "ok");
            has_err |= slice_is(f->name, "err");
        }
        if (has_ok || has_err)
            slice_bool_bool_pair_map_put(&res_shape_fields, r->name,
                                         (struct bool_bool_pair){has_ok, has_err});
    }
    struct slice_set muts = {};
    EACH (m, c->mutations)
        slice_set_add(&muts, m->name);
    if (!res_gates.count && !muts.count)
        return;

    struct outcome_ctx ctx = {.res_gates = res_gates, .res_shape_fields = res_shape_fields, .muts = muts};
    EACH (s, c->states)
        outcome_rewrite_outcome_expr(&s->expr, &ctx);
    EACH (p, c->provides)
        outcome_rewrite_outcome_expr(&p->expr, &ctx);
    EACH (p, c->exposes)
        outcome_rewrite_outcome_expr(&p->expr, &ctx);
    EACH (d, c->derives)
        outcome_rewrite_outcome_expr(&d->expr, &ctx);
    EACH (r, c->resources) {
        if (r->pages.some) {
            struct resource_pages *pages = &r->pages.value;
            slice_set_add(&ctx.shadowed, pages->page);
            if (pages->prev.some)
                slice_set_add(&ctx.shadowed, pages->prev.value);
            outcome_rewrite_outcome_expr(&pages->next, &ctx);
            ctx.shadowed.count = 0;
            slice_set_add(&ctx.shadowed, pages->cursor);
        }
        EACH (a, r->args)
            outcome_rewrite_outcome_expr(a, &ctx);
        ctx.shadowed.count = 0;
        if (r->gate.some)
            outcome_rewrite_outcome_expr(&r->gate.value, &ctx);
    }
    EACH (a, c->actions) {
        struct slice_list added = {};
        EACH (p, a->params)
            if (slice_set_add(&ctx.shadowed, p->name))
                PUSH(&added, p->name);
        outcome_rewrite_outcome_stmts(&a->body, &ctx);
        EACH (p, added)
            slice_set_remove(&ctx.shadowed, *p);
    }
    EACH (t, c->tasks) {
        if (t->gate.some)
            outcome_rewrite_outcome_expr(&t->gate.value, &ctx);
        if (t->key.some)
            outcome_rewrite_outcome_expr(&t->key.value, &ctx);
    }
    EACH (q, c->sequences) {
        if (q->gate.some)
            outcome_rewrite_outcome_expr(&q->gate.value, &ctx);
        if (q->key.some)
            outcome_rewrite_outcome_expr(&q->key.value, &ctx);
        outcome_rewrite_outcome_expr(&q->tracks, &ctx);
        EACH (opt, q->options)
            outcome_rewrite_outcome_expr(&opt->second, &ctx);
    }
    outcome_rewrite_outcome_nodes(&c->view, &ctx);

    // Only hoist `when cond` into `derive __gate_<r>` for gated resources actually observed
    // by `Outcome` constructs (`P9`: zero extra bytes or unconditional boot eval otherwise).
    if (ctx.used_gates.count || ctx.idle_tests.count) {
        struct ast_binding_list hoisted_gates = {};
        EACH (r, c->resources) {
            r->tests_idle |= slice_set_has(ctx.idle_tests, r->name);
            if (!slice_set_has(ctx.used_gates, r->name))
                continue;
            struct expr_option taken = TAKE(&r->gate);
            if (taken.some) {
                struct slice gname = format("__gate_{}", r->name);
                bool derived = false;
                EACH (d, c->derives)
                    derived |= slice_equal(d->name, gname);
                if (!derived)
                    PUSH(&hoisted_gates, ((struct ast_binding){gname, taken.value, r->span}));
                r->gate = (struct expr_option){true, ident_of(gname, r->span)};
            }
        }
        EXTEND(&c->derives, hoisted_gates);
    }
}

// outcome.rs:144-169
struct outcome_subject *outcome_subject_for(const struct expr *subject, struct outcome_ctx *ctx) {
    if (subject->kind != EXPR_IDENT)
        return nullptr;
    struct slice name = subject->ident.name;
    if (slice_set_has(ctx->shadowed, name))
        return nullptr;
    const struct expr_option *gate = slice_expr_option_map_get(ctx->res_gates, name);
    if (gate) {
        if (gate->some)
            slice_set_add(&ctx->used_gates, name);
        struct expr *gate_copy = gate->some ? BOX(expr_clone(&gate->value)) : nullptr;
        return BOX((struct outcome_subject){name, false, gate_copy});
    }
    if (slice_set_has(ctx->muts, name))
        return BOX((struct outcome_subject){name, true, nullptr});
    return nullptr;
}

// outcome.rs:171-348
void outcome_rewrite_outcome_expr(struct expr *e, struct outcome_ctx *ctx) {
    switch (e->kind) {
    case EXPR_MEMBER: {
        struct syntax_span sp = e->member.span;
        struct slice field = e->member.field;
        struct expr *obj = e->member.base;
        if (obj->kind == EXPR_IDENT && !slice_set_has(ctx->shadowed, obj->ident.name)) {
            struct slice name = obj->ident.name;
            struct syntax_span nspan = obj->ident.span;
            const struct expr_option *gate = slice_expr_option_map_get(ctx->res_gates, name);
            if (gate) {
                const struct bool_bool_pair *shape_fields =
                    slice_bool_bool_pair_map_get(ctx->res_shape_fields, name);
                bool has_ok_field = shape_fields && shape_fields->first;
                bool has_err_field = shape_fields && shape_fields->second;
                if (slice_is(field, "ok") && !has_ok_field) {
                    if (gate->some)
                        slice_set_add(&ctx->used_gates, name);
                    struct expr ready = outcome_resource_ok_cond(name, option_expr(gate), nspan);
                    struct expr *some =
                        BOX((struct expr){EXPR_SOME, .some = {BOX(ident_of(name, nspan)), sp}});
                    *e = (struct expr){
                        EXPR_TERNARY,
                        .ternary = {BOX(ready), some, BOX((struct expr){EXPR_NONE, .none = sp}), sp}};
                    return;
                }
                if (slice_is(field, "err") && !has_err_field) {
                    *e = failure_of(name, nspan, sp);
                    return;
                }
            } else if (slice_set_has(ctx->muts, name)) {
                if (slice_is(field, "ok")) {
                    *e = ident_of(name, nspan);
                    return;
                }
                if (slice_is(field, "err")) {
                    *e = failure_of(name, nspan, sp);
                    return;
                }
            }
        }
        outcome_rewrite_outcome_expr(obj, ctx);
        break;
    }
    case EXPR_OUTCOME_IS: {
        struct syntax_span sp = e->outcome_is.span;
        enum outcome_variant variant = e->outcome_is.variant;
        struct expr *subject = e->outcome_is.subject;
        if (subject->kind == EXPR_IDENT && !slice_set_has(ctx->shadowed, subject->ident.name)) {
            struct slice name = subject->ident.name;
            struct syntax_span nspan = subject->ident.span;
            const struct expr_option *gate = slice_expr_option_map_get(ctx->res_gates, name);
            if (gate) {
                if (variant == OUTCOME_VARIANT_IDLE)
                    slice_set_add(&ctx->idle_tests, name);
                if (gate->some && (variant == OUTCOME_VARIANT_OK || variant == OUTCOME_VARIANT_IDLE))
                    slice_set_add(&ctx->used_gates, name);
                *e = outcome_lower_resource_outcome_is(name, option_expr(gate), variant, nspan, sp);
                return;
            }
            if (slice_set_has(ctx->muts, name)) {
                *e = outcome_lower_mutation_outcome_is(name, variant, nspan, sp);
                return;
            }
        }
        // Leave non-resource/shadowed `OutcomeIs` intact so `contract-types` refuses
        // it loudly with `type-outcome-subject` (`LLP 1223.001` D6).
        outcome_rewrite_outcome_expr(subject, ctx);
        break;
    }
    case EXPR_ENUM_MATCH: {
        if (!e->enum_match.outcome)
            e->enum_match.outcome = outcome_subject_for(e->enum_match.subject, ctx);
        outcome_rewrite_outcome_expr(e->enum_match.subject, ctx);
        EACH (arm, e->enum_match.arms) {
            struct slice_list added = {};
            EACH (b, match_pattern_bindings(&arm->pattern))
                if (!slice_is(*b, "_") && slice_set_add(&ctx->shadowed, *b))
                    PUSH(&added, *b);
            outcome_rewrite_outcome_expr(&arm->body, ctx);
            EACH (b, added)
                slice_set_remove(&ctx->shadowed, *b);
        }
        break;
    }
    case EXPR_MATCH: {
        struct slice var = e->match.var;
        outcome_rewrite_outcome_expr(e->match.subject, ctx);
        bool inserted = slice_set_add(&ctx->shadowed, var);
        outcome_rewrite_outcome_expr(e->match.some, ctx);
        if (inserted)
            slice_set_remove(&ctx->shadowed, var);
        outcome_rewrite_outcome_expr(e->match.none, ctx);
        break;
    }
    case EXPR_LET: {
        struct slice name = e->let.name;
        outcome_rewrite_outcome_expr(e->let.value, ctx);
        bool inserted = slice_set_add(&ctx->shadowed, name);
        outcome_rewrite_outcome_expr(e->let.body, ctx);
        if (inserted)
            slice_set_remove(&ctx->shadowed, name);
        break;
    }
    case EXPR_ARROW: {
        struct slice_list added = {};
        EACH (p, e->arrow.params)
            if (slice_set_add(&ctx->shadowed, *p))
                PUSH(&added, *p);
        outcome_rewrite_outcome_expr(e->arrow.body, ctx);
        EACH (p, added)
            slice_set_remove(&ctx->shadowed, *p);
        break;
    }
    case EXPR_CALL:
        rewrite_exprs(e->call.args, ctx);
        break;
    case EXPR_LIST:
        rewrite_exprs(e->list.items, ctx);
        break;
    case EXPR_ENUM_VARIANT:
        rewrite_exprs(e->enum_variant.args, ctx);
        break;
    case EXPR_RECORD_UPDATE:
        outcome_rewrite_outcome_expr(e->record_update.base, ctx);
        rewrite_exprs(e->record_update.fields, ctx);
        break;
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR)
                outcome_rewrite_outcome_expr(&part->expr, ctx);
        break;
    case EXPR_SOME:
        outcome_rewrite_outcome_expr(e->some.value, ctx);
        break;
    case EXPR_UNARY:
        outcome_rewrite_outcome_expr(e->unary.operand, ctx);
        break;
    case EXPR_NAMED_ARG:
        outcome_rewrite_outcome_expr(e->named_arg.value, ctx);
        break;
    case EXPR_PARSE_ID:
        outcome_rewrite_outcome_expr(e->parse_id.expr, ctx);
        break;
    case EXPR_TYPED:
        outcome_rewrite_outcome_expr(e->typed.value, ctx);
        break;
    case EXPR_BINARY:
        outcome_rewrite_outcome_expr(e->binary.left, ctx);
        outcome_rewrite_outcome_expr(e->binary.right, ctx);
        break;
    case EXPR_TERNARY:
        outcome_rewrite_outcome_expr(e->ternary.condition, ctx);
        outcome_rewrite_outcome_expr(e->ternary.yes, ctx);
        outcome_rewrite_outcome_expr(e->ternary.no, ctx);
        break;
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
    case EXPR_IDENT:
        break;
    }
}
