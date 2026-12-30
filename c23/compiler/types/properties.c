// contract/types/src/properties.rs
#include "types.h"

static void properties_check_property(const struct ast_component *c, const struct component_types *ct,
                                      const struct property_decl *prop, const struct types_scope *scope,
                                      const struct types_shapes *shapes, struct sink_sink *sink);
static struct expr_option properties_strip_old_calls(const struct expr *expr, bool allow_old,
                                                     const struct ast_component *c, struct sink_sink *sink);
static bool properties_contains_old(const struct expr *expr);

// properties.rs:9-26
void properties_check_requires_list(struct requires_clause_list requires, const struct types_scope *scope,
                                    const struct types_shapes *shapes, struct sink_sink *sink) {
    for (uint32_t i = 0; i < requires.count; i++) {
        const struct expr *expr = &requires.at[i].expr;
        struct types_ty have;
        struct type_error e = {};
        if (!inference_infer(expr, scope, shapes, &have, &e)) {
            sink_sink_push(sink, e);
            continue;
        }
        if (have.kind != TYPES_TY_BOOL && have.kind != TYPES_TY_UNKNOWN)
            sink_sink_push(
                sink, type_error_new(TEXT("type-requires"),
                                     format("`requires` expects `bool`, given `{}`", types_ty_text(&have)),
                                     expr_span(expr)));
    }
}

// properties.rs:29-40
void properties_check_component_properties(const struct ast_component *c, const struct component_types *ct,
                                           const struct types_scope *scope, const struct types_shapes *shapes,
                                           struct sink_sink *sink) {
    properties_check_requires_list(c->requires, scope, shapes, sink);
    EACH (prop, c->properties)
        properties_check_property(c, ct, prop, scope, shapes, sink);
}

// properties.rs:42-138
static void properties_check_property(const struct ast_component *c, const struct component_types *ct,
                                      const struct property_decl *prop, const struct types_scope *scope,
                                      const struct types_shapes *shapes, struct sink_sink *sink) {
    struct types_scope prop_scope = types_scope_clone(scope);
    bool allow_old;
    switch (prop->kind.kind) {
    case PROPERTY_KIND_ALWAYS:
        allow_old = false;
        break;
    case PROPERTY_KIND_CLOCK:
        allow_old = true;
        break;
    case PROPERTY_KIND_NEVER_REFUSES: {
        bool named = false;
        EACH (a, c->actions)
            named |= slice_equal(a->name, prop->name);
        if (!named)
            sink_sink_push(sink, type_error_new(TEXT("type-property-action"),
                                                format("`never refuses` names unknown action `{}` in `{}`",
                                                       prop->name, c->name),
                                                prop->span));
        return;
    }
    case PROPERTY_KIND_AFTER: {
        uint32_t ai = 0;
        while (ai < c->actions.count && !slice_equal(c->actions.at[ai].name, prop->kind.after))
            ai++;
        if (ai < c->actions.count) {
            const struct ast_action *act = &c->actions.at[ai];
            struct slice_ref_types_ty_triple_list names = {};
            for (uint32_t i = 0; i < act->params.count; i++) {
                struct slice_ref_types_ty_triple triple = {act->params.at[i].name,
                                                           {.kind = REF_PARAM, .param = i},
                                                           types_ty_clone(&ct->actions.at[ai].at[i])};
                PUSH(&names, triple);
            }
            types_scope_push(&prop_scope, names);
        } else {
            sink_sink_push(sink, type_error_new(TEXT("type-property-action"),
                                                format("`after` names unknown action `{}` in `{}`",
                                                       prop->kind.after, c->name),
                                                prop->span));
        }
        allow_old = true;
        break;
    }
    }

    for (uint32_t i = 0; i < prop->lines.count; i++) {
        const struct property_line *line = &prop->lines.at[i];
        switch (line->form.kind) {
        case PROPERTY_FORM_ONLY_WRITES:
            for (uint32_t s = 0; s < line->form.only_writes.count; s++) {
                struct slice slot = line->form.only_writes.at[s];
                bool known = false;
                for (uint32_t k = 0; k < c->states.count && !known; k++)
                    known = slice_equal(c->states.at[k].name, slot);
                for (uint32_t k = 0; k < c->mutations.count && !known; k++)
                    known = slice_equal(c->mutations.at[k].name, slot);
                if (!known)
                    sink_sink_push(
                        sink, type_error_new(
                                  TEXT("type-property-slot"),
                                  format("`only writes` names `{}`, which is not a state or mutation of `{}`",
                                         slot, c->name),
                                  line->span));
            }
            break;
        case PROPERTY_FORM_EXPR: {
            const struct expr *expr = &line->form.expr;
            struct expr_option rewritten = properties_strip_old_calls(expr, allow_old, c, sink);
            if (!rewritten.some)
                continue;
            struct types_ty have;
            struct type_error e = {};
            if (!inference_infer(&rewritten.value, &prop_scope, shapes, &have, &e))
                sink_sink_push(sink, e);
            else if (have.kind != TYPES_TY_BOOL && have.kind != TYPES_TY_UNKNOWN)
                sink_sink_push(sink, type_error_new(TEXT("type-property-expr"),
                                                    format("property `expect` expects `bool`, given `{}`",
                                                           types_ty_text(&have)),
                                                    expr_span(expr)));
            break;
        }
        case PROPERTY_FORM_HOLD:
            if (!types_scope_lookup(&prop_scope, line->form.hold.name).some)
                sink_sink_push(sink, type_error_new(TEXT("type-property-slot"),
                                                    format("property names unknown state/derive `{}`",
                                                           line->form.hold.name),
                                                    line->span));
            break;
        case PROPERTY_FORM_COMMAND:
            break;
        }
    }
}

// properties.rs:141-251
// Validate `old(slot)` calls and rewrite them to their bare slot identifier for type inference.
static struct expr_option properties_strip_old_calls(const struct expr *expr, bool allow_old,
                                                     const struct ast_component *c, struct sink_sink *sink) {
    if (expr->kind == EXPR_CALL && slice_is(expr->call.name, "old")) {
        if (!allow_old) {
            sink_sink_push(sink, type_error_new(TEXT("type-property-old"),
                                                TEXT("`old(...)` is only allowed inside `after` properties"),
                                                expr->call.span));
            return (struct expr_option){};
        }
        if (expr->call.args.count != 1 || expr->call.args.at[0].kind != EXPR_IDENT) {
            sink_sink_push(sink, type_error_new(TEXT("type-property-old"),
                                                TEXT("`old(...)` takes one bare state or derive identifier"),
                                                expr->call.span));
            return (struct expr_option){};
        }
        struct slice slot = expr->call.args.at[0].ident.name;
        struct syntax_span id_span = expr->call.args.at[0].ident.span;
        bool known = false;
        for (uint32_t i = 0; i < c->states.count && !known; i++)
            known = slice_equal(c->states.at[i].name, slot);
        for (uint32_t i = 0; i < c->derives.count && !known; i++)
            known = slice_equal(c->derives.at[i].name, slot);
        for (uint32_t i = 0; i < c->mutations.count && !known; i++)
            known = slice_equal(c->mutations.at[i].name, slot);
        if (!known) {
            sink_sink_push(sink,
                           type_error_new(TEXT("type-property-old"),
                                          format("`old({})` must name a state, derive, or mutation of `{}`",
                                                 slot, c->name),
                                          id_span));
            return (struct expr_option){};
        }
        return (struct expr_option){true, {EXPR_IDENT, .ident = {slot, id_span}}};
    }
    switch (expr->kind) {
    case EXPR_UNARY: {
        struct expr_option operand = properties_strip_old_calls(expr->unary.operand, allow_old, c, sink);
        if (!operand.some)
            return (struct expr_option){};
        struct expr out = {EXPR_UNARY, .unary = {expr->unary.op, BOX(operand.value), expr->unary.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_BINARY: {
        struct expr_option left = properties_strip_old_calls(expr->binary.left, allow_old, c, sink);
        if (!left.some)
            return (struct expr_option){};
        struct expr_option right = properties_strip_old_calls(expr->binary.right, allow_old, c, sink);
        if (!right.some)
            return (struct expr_option){};
        struct expr out = {EXPR_BINARY,
                           .binary = {expr->binary.op, BOX(left.value), BOX(right.value), expr->binary.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_TERNARY: {
        struct expr_option condition =
            properties_strip_old_calls(expr->ternary.condition, allow_old, c, sink);
        if (!condition.some)
            return (struct expr_option){};
        struct expr_option yes = properties_strip_old_calls(expr->ternary.yes, allow_old, c, sink);
        if (!yes.some)
            return (struct expr_option){};
        struct expr_option no = properties_strip_old_calls(expr->ternary.no, allow_old, c, sink);
        if (!no.some)
            return (struct expr_option){};
        struct expr out = {EXPR_TERNARY, .ternary = {BOX(condition.value), BOX(yes.value), BOX(no.value),
                                                     expr->ternary.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_CALL: {
        struct expr_list args = {};
        for (uint32_t i = 0; i < expr->call.args.count; i++) {
            struct expr_option arg = properties_strip_old_calls(&expr->call.args.at[i], allow_old, c, sink);
            if (!arg.some)
                return (struct expr_option){};
            PUSH(&args, arg.value);
        }
        struct expr out = {EXPR_CALL, .call = {expr->call.name, args, expr->call.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_MEMBER: {
        struct expr_option base = properties_strip_old_calls(expr->member.base, allow_old, c, sink);
        if (!base.some)
            return (struct expr_option){};
        struct expr out = {EXPR_MEMBER, .member = {BOX(base.value), expr->member.field, expr->member.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_SOME: {
        struct expr_option value = properties_strip_old_calls(expr->some.value, allow_old, c, sink);
        if (!value.some)
            return (struct expr_option){};
        struct expr out = {EXPR_SOME, .some = {BOX(value.value), expr->some.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_TYPED: {
        struct expr_option value = properties_strip_old_calls(expr->typed.value, allow_old, c, sink);
        if (!value.some)
            return (struct expr_option){};
        struct expr out = {EXPR_TYPED,
                           .typed = {BOX(value.value), type_expr_clone(&expr->typed.type), expr->typed.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_PARSE_ID: {
        struct expr_option inner = properties_strip_old_calls(expr->parse_id.expr, allow_old, c, sink);
        if (!inner.some)
            return (struct expr_option){};
        struct expr out = {EXPR_PARSE_ID, .parse_id = {expr->parse_id.entity, expr->parse_id.carrier,
                                                       BOX(inner.value), expr->parse_id.span}};
        return (struct expr_option){true, out};
    }
    case EXPR_LIST: {
        struct expr_list items = {};
        for (uint32_t i = 0; i < expr->list.items.count; i++) {
            struct expr_option item = properties_strip_old_calls(&expr->list.items.at[i], allow_old, c, sink);
            if (!item.some)
                return (struct expr_option){};
            PUSH(&items, item.value);
        }
        struct expr out = {EXPR_LIST, .list = {items, expr->list.span}};
        return (struct expr_option){true, out};
    }
    default: {
        // Check no nested `old(...)` hides inside other compound expressions.
        struct expr_ref_list children = expr_operands(expr);
        for (uint32_t i = 0; i < children.count; i++) {
            if (properties_contains_old(children.at[i])) {
                sink_sink_push(sink,
                               type_error_new(TEXT("type-property-old"),
                                              TEXT("`old(...)` is not supported inside this subexpression"),
                                              properties_span_of(children.at[i])));
                return (struct expr_option){};
            }
        }
        return (struct expr_option){true, expr_clone(expr)};
    }
    }
}

// properties.rs:253-255
static bool properties_contains_old(const struct expr *expr) {
    if (expr->kind == EXPR_CALL && slice_is(expr->call.name, "old"))
        return true;
    struct expr_ref_list children = expr_operands(expr);
    for (uint32_t i = 0; i < children.count; i++) {
        if (properties_contains_old(children.at[i]))
            return true;
    }
    return false;
}

// properties.rs:257-259
struct syntax_span properties_span_of(const struct expr *expr) {
    return expr_span(expr);
}
