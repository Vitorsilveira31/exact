// modules/schema/src/predicates.rs
#include "modules.h"

static struct resolved_term_option predicates_resolve_term(const struct predicate_term *term,
                                                           struct slice_json_map request,
                                                           const struct json *reply);

// predicates.rs:161-167
struct f64_option resolved_term_as_f64(const struct resolved_term *self) {
    switch (self->kind) {
    case RESOLVED_TERM_JSON: {
        double number;
        if (json_is_f64(self->json, &number))
            return (struct f64_option){true, number};
        return (struct f64_option){};
    }
    case RESOLVED_TERM_INT:
        return (struct f64_option){true, (double)self->int_};
    case RESOLVED_TERM_STR:
    case RESOLVED_TERM_BOOL:
        return (struct f64_option){};
    }
    UNREACHABLE("resolved_term_as_f64: unknown term kind");
}

// Whether a JSON number is the integer `n`. serde_json keeps a non-negative integer as an unsigned
// number and a negative one as a signed number, and a float never equals an integer.
static bool predicates_json_is_int(const struct json *x, int64_t n) {
    if (n < 0)
        return x->kind == JSON_SIGNED && x->negative == n;
    return x->kind == JSON_UNSIGNED && x->whole == (uint64_t)n;
}

// predicates.rs:169-184
bool resolved_term_equals(const struct resolved_term *self, const struct resolved_term *other) {
    if (self->kind == RESOLVED_TERM_JSON && other->kind == RESOLVED_TERM_JSON)
        return json_equal(*self->json, *other->json);
    if (self->kind == RESOLVED_TERM_INT && other->kind == RESOLVED_TERM_INT)
        return self->int_ == other->int_;
    if (self->kind == RESOLVED_TERM_STR && other->kind == RESOLVED_TERM_STR)
        return slice_equal(self->str, other->str);
    if (self->kind == RESOLVED_TERM_BOOL && other->kind == RESOLVED_TERM_BOOL)
        return self->bool_ == other->bool_;
    if (self->kind == RESOLVED_TERM_JSON && other->kind == RESOLVED_TERM_INT)
        return predicates_json_is_int(self->json, other->int_);
    if (self->kind == RESOLVED_TERM_INT && other->kind == RESOLVED_TERM_JSON)
        return predicates_json_is_int(other->json, self->int_);
    if (self->kind == RESOLVED_TERM_JSON && other->kind == RESOLVED_TERM_STR) {
        struct slice text;
        return json_is_text(self->json, &text) && slice_equal(text, other->str);
    }
    if (self->kind == RESOLVED_TERM_STR && other->kind == RESOLVED_TERM_JSON) {
        struct slice text;
        return json_is_text(other->json, &text) && slice_equal(text, self->str);
    }
    if (self->kind == RESOLVED_TERM_JSON && other->kind == RESOLVED_TERM_BOOL) {
        bool value;
        return json_is_bool(self->json, &value) && value == other->bool_;
    }
    if (self->kind == RESOLVED_TERM_BOOL && other->kind == RESOLVED_TERM_JSON) {
        bool value;
        return json_is_bool(other->json, &value) && value == self->bool_;
    }
    return false;
}

// predicates.rs:187-201
static struct resolved_term_option predicates_resolve_term(const struct predicate_term *term,
                                                           struct slice_json_map request,
                                                           const struct json *reply) {
    switch (term->kind) {
    case PREDICATE_TERM_REQUEST_FIELD: {
        struct json *value = slice_json_map_get(request, term->request_field.field);
        if (!value)
            return (struct resolved_term_option){};
        return (struct resolved_term_option){.some = true,
                                             .value = {.kind = RESOLVED_TERM_JSON, .json = value}};
    }
    case PREDICATE_TERM_REPLY_FIELD: {
        const struct slice_json_map *object = json_is_object(reply);
        if (!object)
            return (struct resolved_term_option){};
        struct json *value = slice_json_map_get(*object, term->reply_field.field);
        if (!value)
            return (struct resolved_term_option){};
        return (struct resolved_term_option){.some = true,
                                             .value = {.kind = RESOLVED_TERM_JSON, .json = value}};
    }
    case PREDICATE_TERM_INT_LIT:
        return (struct resolved_term_option){
            .some = true, .value = {.kind = RESOLVED_TERM_INT, .int_ = term->int_lit.value}};
    case PREDICATE_TERM_STR_LIT:
        return (struct resolved_term_option){
            .some = true, .value = {.kind = RESOLVED_TERM_STR, .str = term->str_lit.value}};
    case PREDICATE_TERM_BOOL_LIT:
        return (struct resolved_term_option){
            .some = true, .value = {.kind = RESOLVED_TERM_BOOL, .bool_ = term->bool_lit.value}};
    }
    UNREACHABLE("predicates_resolve_term: unknown term kind");
}

// predicates.rs:205-235
bool predicates_evaluate_response_predicate(const struct response_predicate *pred,
                                            struct slice_json_map request, const struct json *reply) {
    struct resolved_term_option lhs = predicates_resolve_term(&pred->lhs, request, reply);
    struct resolved_term_option rhs = predicates_resolve_term(&pred->rhs, request, reply);
    if (!lhs.some || !rhs.some)
        return false;
    if (pred->op == PREDICATE_OP_EQ)
        return resolved_term_equals(&lhs.value, &rhs.value);
    if (pred->op == PREDICATE_OP_NE)
        return !resolved_term_equals(&lhs.value, &rhs.value);
    struct f64_option a = resolved_term_as_f64(&lhs.value);
    struct f64_option b = resolved_term_as_f64(&rhs.value);
    if (!a.some || !b.some || !isfinite(a.value) || !isfinite(b.value))
        return false;
    switch (pred->op) {
    case PREDICATE_OP_LT:
        return a.value < b.value;
    case PREDICATE_OP_LE:
        return a.value <= b.value;
    case PREDICATE_OP_GT:
        return a.value > b.value;
    case PREDICATE_OP_GE:
        return a.value >= b.value;
    case PREDICATE_OP_EQ:
    case PREDICATE_OP_NE:
        break;
    }
    UNREACHABLE("predicates_evaluate_response_predicate: unknown operator");
}
