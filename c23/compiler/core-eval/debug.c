// The `{:?}` text of types of core-eval.h: what messages and tests show.
#include "core-eval.h"

void question_site_debug(struct builder *b, struct question_site x) {
    switch (x.kind) {
    case QUESTION_SITE_GATE:
        put(b, TEXT("Gate"));
        break;
    case QUESTION_SITE_ARGUMENT:
        put(b, TEXT("Argument("));
        put_format(b, "{}", x.argument);
        put(b, TEXT(")"));
        break;
    case QUESTION_SITE_LIST:
        put(b, TEXT("List"));
        break;
    case QUESTION_SITE_KEY:
        put(b, TEXT("Key"));
        break;
    case QUESTION_SITE_PAGE_KEY:
        put(b, TEXT("PageKey"));
        break;
    case QUESTION_SITE_CONTINUATION:
        put(b, TEXT("Continuation"));
        break;
    }
}

void read_site_debug(struct builder *b, struct read_site x) {
    switch (x.kind) {
    case READ_SITE_DERIVE:
        put(b, TEXT("Derive("));
        put_format(b, "DerivesId({})", x.derive);
        put(b, TEXT(")"));
        break;
    case READ_SITE_BINDING:
        put(b, TEXT("Binding("));
        put_format(b, "BindingsId({})", x.binding);
        put(b, TEXT(")"));
        break;
    case READ_SITE_RESOURCE:
        put(b, TEXT("Resource("));
        put_format(b, "{}", x.resource);
        put(b, TEXT(")"));
        break;
    case READ_SITE_REGION:
        put(b, TEXT("Region("));
        put_format(b, "{}", x.region);
        put(b, TEXT(")"));
        break;
    }
}

void trap_debug(struct builder *b, const struct trap *x) {
    switch (x->kind) {
    case TRAP_QUESTION:
        put(b, TEXT("Question { "));
        put(b, TEXT("site: "));
        question_site_debug(b, x->question.site);
        put(b, TEXT(", cause: "));
        trap_debug(b, x->question.cause);
        put(b, TEXT(" }"));
        break;
    case TRAP_READER:
        put(b, TEXT("Reader { "));
        put(b, TEXT("site: "));
        read_site_debug(b, x->reader.site);
        put(b, TEXT(", cause: "));
        trap_debug(b, x->reader.cause);
        put(b, TEXT(" }"));
        break;
    case TRAP_NON_FINITE_SOURCE_ARGUMENT:
        put(b, TEXT("NonFiniteSourceArgument { "));
        put(b, TEXT("pc: "));
        size_option_debug(b, x->non_finite_source_argument.pc);
        put(b, TEXT(", argument: "));
        put_format(b, "{}", x->non_finite_source_argument.argument);
        put(b, TEXT(" }"));
        break;
    case TRAP_MALFORMED:
        put(b, TEXT("Malformed { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->malformed.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_STACK_UNDERFLOW:
        put(b, TEXT("StackUnderflow { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->stack_underflow.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_UNWRAP_NONE:
        put(b, TEXT("UnwrapNone { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->unwrap_none.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_TYPE_MISMATCH:
        put(b, TEXT("TypeMismatch { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->type_mismatch.pc);
        put(b, TEXT(", op: "));
        opcode_debug(b, x->type_mismatch.op);
        put(b, TEXT(" }"));
        break;
    case TRAP_WRITE_NOT_DECLARED:
        put(b, TEXT("WriteNotDeclared { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->write_not_declared.pc);
        put(b, TEXT(", slot: "));
        put_format(b, "{}", x->write_not_declared.slot);
        put(b, TEXT(" }"));
        break;
    case TRAP_BAD_PARAM:
        put(b, TEXT("BadParam { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_param.pc);
        put(b, TEXT(", index: "));
        put_format(b, "{}", x->bad_param.index);
        put(b, TEXT(" }"));
        break;
    case TRAP_BAD_SCOPE:
        put(b, TEXT("BadScope { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_scope.pc);
        put(b, TEXT(", depth: "));
        put_format(b, "{}", x->bad_scope.depth);
        put(b, TEXT(" }"));
        break;
    case TRAP_BAD_FIELD:
        put(b, TEXT("BadField { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_field.pc);
        put(b, TEXT(", index: "));
        put_format(b, "{}", x->bad_field.index);
        put(b, TEXT(" }"));
        break;
    case TRAP_BAD_JUMP:
        put(b, TEXT("BadJump { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->bad_jump.pc);
        put(b, TEXT(", target: "));
        put_format(b, "{}", x->bad_jump.target);
        put(b, TEXT(" }"));
        break;
    case TRAP_STRING_TOO_LONG:
        put(b, TEXT("StringTooLong { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->string_too_long.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_VALUE_TOO_LARGE:
        put(b, TEXT("ValueTooLarge { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->value_too_large.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_VALUE_TOO_DEEP:
        put(b, TEXT("ValueTooDeep { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->value_too_deep.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_RANGE_COUNT:
        put(b, TEXT("RangeCount { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->range_count.pc);
        put(b, TEXT(", non_finite: "));
        put(b, x->range_count.non_finite ? TEXT("true") : TEXT("false"));
        put(b, TEXT(" }"));
        break;
    case TRAP_PATH_PARAMETER:
        put(b, TEXT("PathParameter { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->path_parameter.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_ITERATION_LIMIT:
        put(b, TEXT("IterationLimit { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->iteration_limit.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_ARITY:
        put(b, TEXT("Arity { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->arity.pc);
        put(b, TEXT(", expected: "));
        put_format(b, "{}", x->arity.expected);
        put(b, TEXT(" }"));
        break;
    case TRAP_CALL_DEPTH:
        put(b, TEXT("CallDepth { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->call_depth.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_CALL_LIMIT:
        put(b, TEXT("CallLimit { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->call_limit.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_NON_FINITE_KEY:
        put(b, TEXT("NonFiniteKey { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->non_finite_key.pc);
        put(b, TEXT(" }"));
        break;
    case TRAP_NO_RESULT:
        put(b, TEXT("NoResult"));
        break;
    case TRAP_CONSTRAINT:
        put(b, TEXT("Constraint("));
        put_text_debug(b, x->constraint);
        put(b, TEXT(")"));
        break;
    case TRAP_ARM_BINDINGS:
        put(b, TEXT("ArmBindings("));
        put_text_debug(b, x->arm_bindings);
        put(b, TEXT(")"));
        break;
    case TRAP_SLOT_VALUE:
        put(b, TEXT("SlotValue { "));
        put(b, TEXT("slot: "));
        put_format(b, "{}", x->slot_value.slot);
        put(b, TEXT(", typed: "));
        put(b, x->slot_value.typed ? TEXT("true") : TEXT("false"));
        put(b, TEXT(" }"));
        break;
    case TRAP_MISSING_CAPABILITY:
        put(b, TEXT("MissingCapability { "));
        put(b, TEXT("pc: "));
        put_format(b, "{}", x->missing_capability.pc);
        put(b, TEXT(", capability: "));
        put_text_debug(b, x->missing_capability.capability);
        put(b, TEXT(" }"));
        break;
    }
}
