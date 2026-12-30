// contract/syntax/src/walk.rs
#include "syntax.h"

static struct expr_ref_binds_pair_option expr_next_operand(const struct expr *self, size_t *at);

// The operand at index `at` of a list, or null past its end.
static const struct expr *expr_list_operand(struct expr_list items, size_t at) {
    return at < items.count ? &items.at[at] : nullptr;
}

// The only operand of a one-operand expression, at index 0.
static const struct expr *expr_single_operand(const struct expr *operand, size_t at) {
    return at == 0 ? operand : nullptr;
}

// walk.rs:431-506
[[maybe_unused]]
static struct expr_ref_binds_pair_option expr_next_operand(const struct expr *self, size_t *at) {
    struct binds binds = BINDS_NONE;
    const struct expr *operand = nullptr;
    switch (self->kind) {
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
    case EXPR_IDENT:
        break;
    case EXPR_TEMPLATE:
        for (;;) {
            if (*at >= self->template.parts.count)
                break;
            const struct template_part *part = &self->template.parts.at[*at];
            if (part->kind == TEMPLATE_PART_EXPR) {
                operand = &part->expr;
                break;
            }
            *at += 1;
        }
        break;
    case EXPR_LIST:
        operand = expr_list_operand(self->list.items, *at);
        break;
    case EXPR_CALL:
        operand = expr_list_operand(self->call.args, *at);
        break;
    case EXPR_ENUM_VARIANT:
        operand = expr_list_operand(self->enum_variant.args, *at);
        break;
    case EXPR_RECORD_UPDATE:
        operand =
            *at == 0 ? self->record_update.base : expr_list_operand(self->record_update.fields, *at - 1);
        break;
    case EXPR_SOME:
        operand = expr_single_operand(self->some.value, *at);
        break;
    case EXPR_MEMBER:
        operand = expr_single_operand(self->member.base, *at);
        break;
    case EXPR_NAMED_ARG:
        operand = expr_single_operand(self->named_arg.value, *at);
        break;
    case EXPR_UNARY:
        operand = expr_single_operand(self->unary.operand, *at);
        break;
    case EXPR_TYPED:
        operand = expr_single_operand(self->typed.value, *at);
        break;
    case EXPR_OUTCOME_IS:
        operand = expr_single_operand(self->outcome_is.subject, *at);
        break;
    case EXPR_PARSE_ID:
        operand = expr_single_operand(self->parse_id.expr, *at);
        break;
    case EXPR_BINARY: {
        const struct expr *sides[] = {self->binary.left, self->binary.right};
        operand = *at < 2 ? sides[*at] : nullptr;
        break;
    }
    case EXPR_TERNARY: {
        const struct expr *parts[] = {self->ternary.condition, self->ternary.yes, self->ternary.no};
        operand = *at < 3 ? parts[*at] : nullptr;
        break;
    }
    case EXPR_MATCH: {
        if (*at == 1)
            binds = binds_one(self->match.var);
        const struct expr *parts[] = {self->match.subject, self->match.some, self->match.none};
        operand = *at < 3 ? parts[*at] : nullptr;
        break;
    }
    case EXPR_ENUM_MATCH: {
        const struct expr *gate = self->enum_match.outcome ? self->enum_match.outcome->gate : nullptr;
        if (*at == 0) {
            operand = self->enum_match.subject;
        } else if (*at == 1 && gate) {
            operand = gate;
        } else {
            // The arms come after the subject and the gate.
            size_t index = *at - (gate ? 2 : 1);
            if (index < self->enum_match.arms.count) {
                const struct enum_match_arm *arm = &self->enum_match.arms.at[index];
                binds.names = match_pattern_bindings(&arm->pattern);
                operand = &arm->body;
            }
        }
        break;
    }
    case EXPR_ARROW:
        binds.names = self->arrow.params;
        operand = expr_single_operand(self->arrow.body, *at);
        break;
    case EXPR_LET: {
        if (*at == 1)
            binds = binds_one(self->let.name);
        const struct expr *parts[] = {self->let.value, self->let.body};
        operand = *at < 2 ? parts[*at] : nullptr;
        break;
    }
    }
    if (!operand)
        return (struct expr_ref_binds_pair_option){};
    *at += 1;
    return (struct expr_ref_binds_pair_option){true, {operand, binds}};
}
