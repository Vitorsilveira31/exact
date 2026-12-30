// contract/syntax/src/ast/expr.rs
#include "../syntax.h"

// The span of an expression of any kind, including the compiler-only `Let` and `Typed`.
static struct syntax_span *expr_span_of(struct expr *self) {
    switch (self->kind) {
    case EXPR_NUMBER:
        return &self->number.span;
    case EXPR_STR:
        return &self->str.span;
    case EXPR_TEMPLATE:
        return &self->template.span;
    case EXPR_BOOL:
        return &self->bool_.span;
    case EXPR_NONE:
        return &self->none;
    case EXPR_LIST:
        return &self->list.span;
    case EXPR_SOME:
        return &self->some.span;
    case EXPR_IDENT:
        return &self->ident.span;
    case EXPR_MEMBER:
        return &self->member.span;
    case EXPR_RECORD_UPDATE:
        return &self->record_update.span;
    case EXPR_CALL:
        return &self->call.span;
    case EXPR_NAMED_ARG:
        return &self->named_arg.span;
    case EXPR_UNARY:
        return &self->unary.span;
    case EXPR_BINARY:
        return &self->binary.span;
    case EXPR_TERNARY:
        return &self->ternary.span;
    case EXPR_MATCH:
        return &self->match.span;
    case EXPR_PARSE_ID:
        return &self->parse_id.span;
    case EXPR_ENUM_VARIANT:
        return &self->enum_variant.span;
    case EXPR_ENUM_MATCH:
        return &self->enum_match.span;
    case EXPR_HOLE:
        return &self->hole;
    case EXPR_OUTCOME_IS:
        return &self->outcome_is.span;
    case EXPR_ARROW:
        return &self->arrow.span;
    case EXPR_LET:
        return &self->let.span;
    case EXPR_TYPED:
        return &self->typed.span;
    }
    UNREACHABLE("every expression kind has a span");
}

// expr.rs:190-195
struct u32_option expr_expression_id(const struct expr *self) {
    if (self->kind == EXPR_LET || self->kind == EXPR_TYPED)
        return (struct u32_option){};
    return expr_site(self).expression;
}

// expr.rs:198-204
struct f64_option expr_numeric_literal(const struct expr *self) {
    if (self->kind == EXPR_NUMBER)
        return (struct f64_option){true, self->number.value};
    if (self->kind == EXPR_UNARY && self->unary.op == UN_OP_NEG) {
        struct f64_option inner = expr_numeric_literal(self->unary.operand);
        if (inner.some)
            inner.value = -inner.value;
        return inner;
    }
    return (struct f64_option){};
}

// expr.rs:207-215
bool expr_all_results(const struct expr *self, bool (*check)(void *context, const struct expr *),
                      void *context) {
    if (self->kind == EXPR_TERNARY)
        return expr_all_results(self->ternary.yes, check, context)
               && expr_all_results(self->ternary.no, check, context);
    if (self->kind == EXPR_MATCH)
        return expr_all_results(self->match.some, check, context)
               && expr_all_results(self->match.none, check, context);
    return check(context, self);
}

// expr.rs:218-232
bool expr_is_literal_of(const struct expr *self, const struct type_expr *ty) {
    if (self->kind == EXPR_STR && ty->kind == TYPE_EXPR_ENUM)
        return slice_list_has(ty->enum_.values, self->str.text);
    if (self->kind == EXPR_STR && ty->kind == TYPE_EXPR_NAMED)
        return slice_is(ty->named.name, "string");
    if (self->kind == EXPR_BOOL && ty->kind == TYPE_EXPR_NAMED)
        return slice_is(ty->named.name, "bool");
    if (self->kind == EXPR_ENUM_VARIANT && ty->kind == TYPE_EXPR_NAMED)
        return slice_equal(self->enum_variant.enum_name, ty->named.name) && !self->enum_variant.args.count;
    if (ty->kind == TYPE_EXPR_NAMED)
        return slice_is(ty->named.name, "number") && expr_numeric_literal(self).some;
    return false;
}

// expr.rs:235-237
struct syntax_span expr_span(const struct expr *self) {
    return syntax_span_token(expr_site(self));
}

// expr.rs:247-253
bool expr_in_optional_chain(const struct expr *self) {
    while (self->kind == EXPR_MEMBER)
        self = self->member.base;
    return self->kind == EXPR_IDENT && slice_starts(self->ident.name, EXPR_OPT_BINDER);
}

// expr.rs:255-283
void expr_mark_expression(struct expr *self, uint32_t id) {
    if (self->kind == EXPR_LET || self->kind == EXPR_TYPED)
        UNREACHABLE("the parser emits authored expressions");
    expr_span_of(self)->expression = (struct u32_option){true, id};
}

// expr.rs:285-312
struct syntax_span expr_site(const struct expr *self) {
    return *expr_span_of((struct expr *)self);
}
