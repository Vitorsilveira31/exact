// session/verify/src/properties.rs; temporary expression values use the session arena.
#include "properties-eval.h"
#include <math.h>

static struct verify_property_eval property_unknown(struct slice why) {
    return (struct verify_property_eval){.why = why};
}

static struct verify_property_eval property_value(struct verify_property_value value) {
    return (struct verify_property_eval){.known = true, .value = value};
}

static struct verify_property_value property_bool(bool value) {
    return (struct verify_property_value){.kind = VERIFY_PROPERTY_BOOL, .boolean = value};
}

static struct verify_property_value property_number(double value) {
    return (struct verify_property_value){.kind = VERIFY_PROPERTY_NUMBER, .number = value};
}

static struct verify_property_value property_string(struct slice value) {
    return (struct verify_property_value){.kind = VERIFY_PROPERTY_STRING, .string = value};
}

static struct verify_property_eval property_slot(const struct verify_state *state,
                                                 struct slice name) {
    if (!state)
        return property_unknown(format("slot `{}` has no observed state", name));
    for (uint32_t i = 0; i < state->observed.writes.count; i++) {
        const struct verify_write *write = &state->observed.writes.at[i];
        if (!slice_equal(write->slot, name))
            continue;
        struct json parsed = {};
        struct slice parse_error = {};
        if (!json_parse(write->value, &parsed, &parse_error))
            return property_unknown(format("cannot read slot `{}`", name));
        switch (parsed.kind) {
        case JSON_BOOL:
            return property_value(property_bool(parsed.boolean));
        case JSON_UNSIGNED:
            return property_value(property_number((double)parsed.whole));
        case JSON_SIGNED:
            return property_value(property_number((double)parsed.negative));
        case JSON_DOUBLE:
            return property_value(property_number(parsed.number));
        case JSON_STRING:
            return property_value(property_string(parsed.string));
        case JSON_NULL:
            return property_value((struct verify_property_value){.kind = VERIFY_PROPERTY_NONE});
        default:
            return property_unknown(format("slot `{}` has an unsupported value", name));
        }
    }
    return property_unknown(format("unknown slot `{}`", name));
}

struct property_eval_frame {
    const struct verify_property_context *context;
    struct slice derives[33];
    uint32_t derive_count;
};

static struct verify_property_eval property_eval_inner(const struct expr *expr,
                                                       const struct verify_state *state,
                                                       const struct verify_state *old_state,
                                                       struct property_eval_frame *frame,
                                                       uint32_t depth);

static struct verify_property_eval property_ident(const struct expr *expr,
                                                  const struct verify_state *state,
                                                  const struct verify_state *old_state,
                                                  struct property_eval_frame *frame,
                                                  uint32_t depth) {
    struct verify_property_eval slot = property_slot(state, expr->ident.name);
    bool observed = false;
    if (state)
        for (uint32_t i = 0; i < state->observed.writes.count; i++)
            observed |= slice_equal(state->observed.writes.at[i].slot, expr->ident.name);
    if (observed || !frame->context || !frame->context->component)
        return slot;
    const struct ast_component *component = frame->context->component;
    const struct ast_binding *derive = nullptr;
    for (uint32_t i = 0; i < component->derives.count; i++) {
        if (slice_equal(component->derives.at[i].name, expr->ident.name)) {
            derive = &component->derives.at[i];
            break;
        }
    }
    if (!derive)
        return slot;
    for (uint32_t i = 0; i < frame->derive_count; i++)
        if (slice_equal(frame->derives[i], expr->ident.name))
            return property_unknown(format("cyclic derive `{}`", expr->ident.name));
    if (frame->derive_count >= sizeof frame->derives / sizeof frame->derives[0])
        return property_unknown(TEXT("derive nesting limit"));
    frame->derives[frame->derive_count++] = expr->ident.name;
    struct verify_property_eval value =
        property_eval_inner(&derive->expr, state, old_state, frame, depth + 1);
    frame->derive_count--;
    return value;
}

static struct verify_property_eval property_old(const struct expr *expr,
                                                const struct verify_state *old_state) {
    if (expr->call.args.count != 1)
        return property_unknown(TEXT("`old(...)` requires exactly one slot identifier"));
    const struct expr *arg = &expr->call.args.at[0];
    if (arg->kind == EXPR_TYPED)
        arg = arg->typed.value;
    if (arg->kind != EXPR_IDENT)
        return property_unknown(TEXT("`old(...)` requires a slot identifier"));
    if (!old_state)
        return property_unknown(TEXT("`old(...)` requires a prior state"));
    return property_slot(old_state, arg->ident.name);
}

static struct verify_property_eval property_eval_inner(const struct expr *expr,
                                                       const struct verify_state *state,
                                                       const struct verify_state *old_state,
                                                       struct property_eval_frame *frame,
                                                       uint32_t depth) {
    if (depth > 32)
        return property_unknown(TEXT("expression nesting limit"));
    switch (expr->kind) {
    case EXPR_BOOL:
        return property_value(property_bool(expr->bool_.value));
    case EXPR_NUMBER:
        return property_value(property_number(expr->number.value));
    case EXPR_STR:
        return property_value(property_string(expr->str.text));
    case EXPR_NONE:
        return property_value((struct verify_property_value){.kind = VERIFY_PROPERTY_NONE});
    case EXPR_ENUM_VARIANT:
        return property_unknown(TEXT("an enum value, which properties do not compare"));
    case EXPR_IDENT:
        return property_ident(expr, state, old_state, frame, depth);
    case EXPR_TYPED:
        return property_eval_inner(expr->typed.value, state, old_state, frame, depth + 1);
    case EXPR_CALL:
        if (slice_equal(expr->call.name, TEXT("old")))
            return property_old(expr, old_state);
        return property_unknown(TEXT("unsupported property call"));
    case EXPR_UNARY: {
        struct verify_property_eval value =
            property_eval_inner(expr->unary.operand, state, old_state, frame, depth + 1);
        if (!value.known)
            return value;
        if (expr->unary.op == UN_OP_NOT && value.value.kind == VERIFY_PROPERTY_BOOL)
            return property_value(property_bool(!value.value.boolean));
        if (expr->unary.op == UN_OP_NEG && value.value.kind == VERIFY_PROPERTY_NUMBER)
            return property_value(property_number(-value.value.number));
        return property_unknown(TEXT("unary property operator has the wrong value type"));
    }
    case EXPR_BINARY: {
        struct verify_property_eval left =
            property_eval_inner(expr->binary.left, state, old_state, frame, depth + 1);
        if (!left.known)
            return left;
        if (expr->binary.op == BIN_OP_AND || expr->binary.op == BIN_OP_OR) {
            if (left.value.kind != VERIFY_PROPERTY_BOOL)
                return property_unknown(TEXT("logical property operator requires bool"));
            if ((expr->binary.op == BIN_OP_AND && !left.value.boolean)
                || (expr->binary.op == BIN_OP_OR && left.value.boolean))
                return left;
        }
        struct verify_property_eval right =
            property_eval_inner(expr->binary.right, state, old_state, frame, depth + 1);
        if (!right.known)
            return right;
        if (expr->binary.op == BIN_OP_AND || expr->binary.op == BIN_OP_OR) {
            if (right.value.kind != VERIFY_PROPERTY_BOOL)
                return property_unknown(TEXT("logical property operator requires bool"));
            return property_value(property_bool(expr->binary.op == BIN_OP_AND
                                                     ? left.value.boolean && right.value.boolean
                                                     : left.value.boolean || right.value.boolean));
        }
        if (expr->binary.op == BIN_OP_EQ || expr->binary.op == BIN_OP_NE) {
            bool equal = left.value.kind == right.value.kind;
            if (equal) {
                switch (left.value.kind) {
                case VERIFY_PROPERTY_BOOL:
                    equal = left.value.boolean == right.value.boolean;
                    break;
                case VERIFY_PROPERTY_NUMBER:
                    equal = left.value.number == right.value.number;
                    break;
                case VERIFY_PROPERTY_STRING:
                    equal = slice_equal(left.value.string, right.value.string);
                    break;
                case VERIFY_PROPERTY_NONE:
                    break;
                default:
                    equal = false;
                    break;
                }
            }
            return property_value(property_bool(expr->binary.op == BIN_OP_EQ ? equal : !equal));
        }
        if (expr->binary.op == BIN_OP_ADD
            && left.value.kind == VERIFY_PROPERTY_STRING
            && right.value.kind == VERIFY_PROPERTY_STRING)
            return property_value(property_string(
                format("{}{}", left.value.string, right.value.string)));
        if (left.value.kind != VERIFY_PROPERTY_NUMBER || right.value.kind != VERIFY_PROPERTY_NUMBER)
            return property_unknown(TEXT("numeric property operator requires numbers"));
        double a = left.value.number, b = right.value.number;
        switch (expr->binary.op) {
        case BIN_OP_ADD: return property_value(property_number(a + b));
        case BIN_OP_SUB: return property_value(property_number(a - b));
        case BIN_OP_MUL: return property_value(property_number(a * b));
        case BIN_OP_DIV: return property_value(property_number(a / b));
        case BIN_OP_REM: return property_value(property_number(fmod(a, b)));
        case BIN_OP_LT: return property_value(property_bool(a < b));
        case BIN_OP_LE: return property_value(property_bool(a <= b));
        case BIN_OP_GT: return property_value(property_bool(a > b));
        case BIN_OP_GE: return property_value(property_bool(a >= b));
        default: return property_unknown(TEXT("unsupported binary property operator"));
        }
    }
    case EXPR_TERNARY: {
        struct verify_property_eval condition =
            property_eval_inner(expr->ternary.condition, state, old_state, frame, depth + 1);
        if (!condition.known)
            return condition;
        if (condition.value.kind != VERIFY_PROPERTY_BOOL)
            return property_unknown(TEXT("ternary property condition requires bool"));
        return property_eval_inner(condition.value.boolean ? expr->ternary.yes : expr->ternary.no,
                                   state, old_state, frame, depth + 1);
    }
    default:
        return property_unknown(TEXT("unsupported expression form in dynamic property evaluator"));
    }
}

struct verify_property_eval verify_property_expr_with_context(
    const struct expr *expr, const struct verify_state *state,
    const struct verify_state *old_state, const struct verify_property_context *context,
    uint32_t depth) {
    struct property_eval_frame frame = {.context = context};
    return property_eval_inner(expr, state, old_state, &frame, depth);
}

struct verify_property_eval verify_property_expr(const struct expr *expr,
                                                 const struct verify_state *state,
                                                 const struct verify_state *old_state,
                                                 uint32_t depth) {
    return verify_property_expr_with_context(expr, state, old_state, nullptr, depth);
}
