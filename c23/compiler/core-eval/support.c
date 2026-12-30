// Copies, equality and order of the types of core-eval.h.
#include "core-eval.h"

struct bounds_size bounds_size_clone(struct bounds_size x) {
    return x;
}
bool bounds_size_equal(struct bounds_size a, struct bounds_size b) {
    return a.nodes == b.nodes && a.bytes == b.bytes && a.depth == b.depth;
}
int bounds_size_compare(struct bounds_size a, struct bounds_size b) {
    int order = (a.nodes > b.nodes) - (a.nodes < b.nodes);
    if (!order) order = (a.bytes > b.bytes) - (a.bytes < b.bytes);
    return order ? order : (a.depth > b.depth) - (a.depth < b.depth);
}
struct callback_callback callback_callback_clone(const struct callback_callback *x) {
    struct callback_callback copy = *x;
    copy.items = plan_value_clone(&copy.items);
    copy.out = plan_value_list_clone(copy.out);
    return copy;
}
bool callback_callback_equal(const struct callback_callback *a, const struct callback_callback *b) {
    return a->start == b->start && a->end == b->end && a->locals == b->locals && a->resume == b->resume && a->caller_stack_base == b->caller_stack_base && a->pc == b->pc && plan_value_equal(&a->items, &b->items) && plan_value_list_equal(a->out, b->out) && bounds_size_equal(a->size, b->size) && a->index == b->index && a->all_kept == b->all_kept;
}
int callback_callback_compare(const struct callback_callback *a, const struct callback_callback *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->locals > b->locals) - (a->locals < b->locals);
    if (!order) order = 0;
    if (!order) order = (a->caller_stack_base > b->caller_stack_base) - (a->caller_stack_base < b->caller_stack_base);
    if (!order) order = (a->pc > b->pc) - (a->pc < b->pc);
    if (!order) order = plan_value_compare(&a->items, &b->items);
    if (!order) order = plan_value_list_compare(a->out, b->out);
    if (!order) order = bounds_size_compare(a->size, b->size);
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    return order ? order : (a->all_kept > b->all_kept) - (a->all_kept < b->all_kept);
}
struct callback_key callback_key_clone(const struct callback_key *x) {
    return *x;
}
bool callback_key_equal(const struct callback_key *a, const struct callback_key *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CALLBACK_KEY_NUMBER:
        return a->number == b->number;
    case CALLBACK_KEY_BOOL:
        return a->bool_ == b->bool_;
    case CALLBACK_KEY_TEXT:
        return slice_equal(a->text, b->text);
    default:
        return true;
    }
}
int callback_key_compare(const struct callback_key *a, const struct callback_key *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CALLBACK_KEY_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case CALLBACK_KEY_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case CALLBACK_KEY_TEXT: {
        return slice_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct args args_clone(const struct args *x) {
    struct args copy = *x;
    copy.values = plan_value_list_clone(copy.values);
    return copy;
}
bool args_equal(const struct args *a, const struct args *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && plan_value_list_equal(a->values, b->values) && a->scope == b->scope && a->pc == b->pc && (a->steps == b->steps || (a->steps && b->steps && (*a->steps) == (*b->steps)));
}
int args_compare(const struct args *a, const struct args *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = plan_value_list_compare(a->values, b->values);
    if (!order) order = 0;
    if (!order) order = (a->pc > b->pc) - (a->pc < b->pc);
    return order ? order : (!a->steps || !b->steps ? !!a->steps - !!b->steps : ((*a->steps) > (*b->steps)) - ((*a->steps) < (*b->steps)));
}
struct buf buf_clone(const struct buf *x) {
    return *x;
}
bool buf_equal(const struct buf *a, const struct buf *b) {
    return u8_x64_equal(&a->first, &b->first) && a->second == b->second && slice_option_equal(a->third, b->third);
}
int buf_compare(const struct buf *a, const struct buf *b) {
    int order = u8_x64_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : slice_option_compare(a->third, b->third);
}
struct core_eval_locale_record core_eval_locale_record_clone(const struct core_eval_locale_record *x) {
    struct core_eval_locale_record copy = *x;
    copy.rest = slice_list_clone(copy.rest);
    return copy;
}
bool core_eval_locale_record_equal(const struct core_eval_locale_record *a, const struct core_eval_locale_record *b) {
    return slice_list_equal(a->rest, b->rest) && a->parsed == b->parsed && slice_x38_equal(&a->fields, &b->fields);
}
int core_eval_locale_record_compare(const struct core_eval_locale_record *a, const struct core_eval_locale_record *b) {
    int order = slice_list_compare(a->rest, b->rest);
    if (!order) order = (a->parsed > b->parsed) - (a->parsed < b->parsed);
    return order ? order : slice_x38_compare(&a->fields, &b->fields);
}
struct decimal decimal_clone(const struct decimal *x) {
    return *x;
}
bool decimal_equal(const struct decimal *a, const struct decimal *b) {
    return u8_x413_equal(&a->bytes, &b->bytes) && a->end == b->end && size_option_equal(a->point, b->point);
}
int decimal_compare(const struct decimal *a, const struct decimal *b) {
    int order = u8_x413_compare(&a->bytes, &b->bytes);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    return order ? order : size_option_compare(a->point, b->point);
}
struct words words_clone(const struct words *x) {
    return *x;
}
bool words_equal(const struct words *a, const struct words *b) {
    return slice_equal(a->forms, b->forms) && slice_equal(a->negative, b->negative) && a->digits == b->digits;
}
int words_compare(const struct words *a, const struct words *b) {
    int order = slice_compare(a->forms, b->forms);
    if (!order) order = slice_compare(a->negative, b->negative);
    return order ? order : 0;
}
struct question_site question_site_clone(struct question_site x) {
    return x;
}
bool question_site_equal(struct question_site a, struct question_site b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case QUESTION_SITE_ARGUMENT:
        return a.argument == b.argument;
    default:
        return true;
    }
}
int question_site_compare(struct question_site a, struct question_site b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case QUESTION_SITE_ARGUMENT: {
        return (a.argument > b.argument) - (a.argument < b.argument);
    }
    default:
        return 0;
    }
}
struct read_site read_site_clone(struct read_site x) {
    return x;
}
bool read_site_equal(struct read_site a, struct read_site b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case READ_SITE_DERIVE:
        return a.derive == b.derive;
    case READ_SITE_BINDING:
        return a.binding == b.binding;
    case READ_SITE_RESOURCE:
        return a.resource == b.resource;
    case READ_SITE_REGION:
        return a.region == b.region;
    default:
        return true;
    }
}
int read_site_compare(struct read_site a, struct read_site b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case READ_SITE_DERIVE: {
        return (a.derive > b.derive) - (a.derive < b.derive);
    }
    case READ_SITE_BINDING: {
        return (a.binding > b.binding) - (a.binding < b.binding);
    }
    case READ_SITE_RESOURCE: {
        return (a.resource > b.resource) - (a.resource < b.resource);
    }
    case READ_SITE_REGION: {
        return (a.region > b.region) - (a.region < b.region);
    }
    default:
        return 0;
    }
}
struct trap trap_clone(const struct trap *x) {
    struct trap copy = *x;
    switch (copy.kind) {
    case TRAP_QUESTION:
        copy.question.cause = copy.question.cause ? BOX(trap_clone(copy.question.cause)) : nullptr;
        break;
    case TRAP_READER:
        copy.reader.cause = copy.reader.cause ? BOX(trap_clone(copy.reader.cause)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool trap_equal(const struct trap *a, const struct trap *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TRAP_QUESTION:
        return question_site_equal(a->question.site, b->question.site) && (a->question.cause == b->question.cause || (a->question.cause && b->question.cause && trap_equal(a->question.cause, b->question.cause)));
    case TRAP_READER:
        return read_site_equal(a->reader.site, b->reader.site) && (a->reader.cause == b->reader.cause || (a->reader.cause && b->reader.cause && trap_equal(a->reader.cause, b->reader.cause)));
    case TRAP_NON_FINITE_SOURCE_ARGUMENT:
        return size_option_equal(a->non_finite_source_argument.pc, b->non_finite_source_argument.pc) && a->non_finite_source_argument.argument == b->non_finite_source_argument.argument;
    case TRAP_MALFORMED:
        return a->malformed.pc == b->malformed.pc;
    case TRAP_STACK_UNDERFLOW:
        return a->stack_underflow.pc == b->stack_underflow.pc;
    case TRAP_UNWRAP_NONE:
        return a->unwrap_none.pc == b->unwrap_none.pc;
    case TRAP_TYPE_MISMATCH:
        return a->type_mismatch.pc == b->type_mismatch.pc && a->type_mismatch.op == b->type_mismatch.op;
    case TRAP_WRITE_NOT_DECLARED:
        return a->write_not_declared.pc == b->write_not_declared.pc && a->write_not_declared.slot == b->write_not_declared.slot;
    case TRAP_BAD_PARAM:
        return a->bad_param.pc == b->bad_param.pc && a->bad_param.index == b->bad_param.index;
    case TRAP_BAD_SCOPE:
        return a->bad_scope.pc == b->bad_scope.pc && a->bad_scope.depth == b->bad_scope.depth;
    case TRAP_BAD_FIELD:
        return a->bad_field.pc == b->bad_field.pc && a->bad_field.index == b->bad_field.index;
    case TRAP_BAD_JUMP:
        return a->bad_jump.pc == b->bad_jump.pc && a->bad_jump.target == b->bad_jump.target;
    case TRAP_STRING_TOO_LONG:
        return a->string_too_long.pc == b->string_too_long.pc;
    case TRAP_VALUE_TOO_LARGE:
        return a->value_too_large.pc == b->value_too_large.pc;
    case TRAP_VALUE_TOO_DEEP:
        return a->value_too_deep.pc == b->value_too_deep.pc;
    case TRAP_RANGE_COUNT:
        return a->range_count.pc == b->range_count.pc && a->range_count.non_finite == b->range_count.non_finite;
    case TRAP_PATH_PARAMETER:
        return a->path_parameter.pc == b->path_parameter.pc;
    case TRAP_ITERATION_LIMIT:
        return a->iteration_limit.pc == b->iteration_limit.pc;
    case TRAP_ARITY:
        return a->arity.pc == b->arity.pc && a->arity.expected == b->arity.expected;
    case TRAP_CALL_DEPTH:
        return a->call_depth.pc == b->call_depth.pc;
    case TRAP_CALL_LIMIT:
        return a->call_limit.pc == b->call_limit.pc;
    case TRAP_NON_FINITE_KEY:
        return a->non_finite_key.pc == b->non_finite_key.pc;
    case TRAP_CONSTRAINT:
        return slice_equal(a->constraint, b->constraint);
    case TRAP_ARM_BINDINGS:
        return slice_equal(a->arm_bindings, b->arm_bindings);
    case TRAP_SLOT_VALUE:
        return a->slot_value.slot == b->slot_value.slot && a->slot_value.typed == b->slot_value.typed;
    case TRAP_MISSING_CAPABILITY:
        return a->missing_capability.pc == b->missing_capability.pc && slice_equal(a->missing_capability.capability, b->missing_capability.capability);
    default:
        return true;
    }
}
int trap_compare(const struct trap *a, const struct trap *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TRAP_QUESTION: {
        int order = question_site_compare(a->question.site, b->question.site);
        return order ? order : (!a->question.cause || !b->question.cause ? !!a->question.cause - !!b->question.cause : trap_compare(a->question.cause, b->question.cause));
    }
    case TRAP_READER: {
        int order = read_site_compare(a->reader.site, b->reader.site);
        return order ? order : (!a->reader.cause || !b->reader.cause ? !!a->reader.cause - !!b->reader.cause : trap_compare(a->reader.cause, b->reader.cause));
    }
    case TRAP_NON_FINITE_SOURCE_ARGUMENT: {
        int order = size_option_compare(a->non_finite_source_argument.pc, b->non_finite_source_argument.pc);
        return order ? order : (a->non_finite_source_argument.argument > b->non_finite_source_argument.argument) - (a->non_finite_source_argument.argument < b->non_finite_source_argument.argument);
    }
    case TRAP_MALFORMED: {
        return (a->malformed.pc > b->malformed.pc) - (a->malformed.pc < b->malformed.pc);
    }
    case TRAP_STACK_UNDERFLOW: {
        return (a->stack_underflow.pc > b->stack_underflow.pc) - (a->stack_underflow.pc < b->stack_underflow.pc);
    }
    case TRAP_UNWRAP_NONE: {
        return (a->unwrap_none.pc > b->unwrap_none.pc) - (a->unwrap_none.pc < b->unwrap_none.pc);
    }
    case TRAP_TYPE_MISMATCH: {
        int order = (a->type_mismatch.pc > b->type_mismatch.pc) - (a->type_mismatch.pc < b->type_mismatch.pc);
        return order ? order : (a->type_mismatch.op > b->type_mismatch.op) - (a->type_mismatch.op < b->type_mismatch.op);
    }
    case TRAP_WRITE_NOT_DECLARED: {
        int order = (a->write_not_declared.pc > b->write_not_declared.pc) - (a->write_not_declared.pc < b->write_not_declared.pc);
        return order ? order : (a->write_not_declared.slot > b->write_not_declared.slot) - (a->write_not_declared.slot < b->write_not_declared.slot);
    }
    case TRAP_BAD_PARAM: {
        int order = (a->bad_param.pc > b->bad_param.pc) - (a->bad_param.pc < b->bad_param.pc);
        return order ? order : (a->bad_param.index > b->bad_param.index) - (a->bad_param.index < b->bad_param.index);
    }
    case TRAP_BAD_SCOPE: {
        int order = (a->bad_scope.pc > b->bad_scope.pc) - (a->bad_scope.pc < b->bad_scope.pc);
        return order ? order : (a->bad_scope.depth > b->bad_scope.depth) - (a->bad_scope.depth < b->bad_scope.depth);
    }
    case TRAP_BAD_FIELD: {
        int order = (a->bad_field.pc > b->bad_field.pc) - (a->bad_field.pc < b->bad_field.pc);
        return order ? order : (a->bad_field.index > b->bad_field.index) - (a->bad_field.index < b->bad_field.index);
    }
    case TRAP_BAD_JUMP: {
        int order = (a->bad_jump.pc > b->bad_jump.pc) - (a->bad_jump.pc < b->bad_jump.pc);
        return order ? order : (a->bad_jump.target > b->bad_jump.target) - (a->bad_jump.target < b->bad_jump.target);
    }
    case TRAP_STRING_TOO_LONG: {
        return (a->string_too_long.pc > b->string_too_long.pc) - (a->string_too_long.pc < b->string_too_long.pc);
    }
    case TRAP_VALUE_TOO_LARGE: {
        return (a->value_too_large.pc > b->value_too_large.pc) - (a->value_too_large.pc < b->value_too_large.pc);
    }
    case TRAP_VALUE_TOO_DEEP: {
        return (a->value_too_deep.pc > b->value_too_deep.pc) - (a->value_too_deep.pc < b->value_too_deep.pc);
    }
    case TRAP_RANGE_COUNT: {
        int order = (a->range_count.pc > b->range_count.pc) - (a->range_count.pc < b->range_count.pc);
        return order ? order : (a->range_count.non_finite > b->range_count.non_finite) - (a->range_count.non_finite < b->range_count.non_finite);
    }
    case TRAP_PATH_PARAMETER: {
        return (a->path_parameter.pc > b->path_parameter.pc) - (a->path_parameter.pc < b->path_parameter.pc);
    }
    case TRAP_ITERATION_LIMIT: {
        return (a->iteration_limit.pc > b->iteration_limit.pc) - (a->iteration_limit.pc < b->iteration_limit.pc);
    }
    case TRAP_ARITY: {
        int order = (a->arity.pc > b->arity.pc) - (a->arity.pc < b->arity.pc);
        return order ? order : (a->arity.expected > b->arity.expected) - (a->arity.expected < b->arity.expected);
    }
    case TRAP_CALL_DEPTH: {
        return (a->call_depth.pc > b->call_depth.pc) - (a->call_depth.pc < b->call_depth.pc);
    }
    case TRAP_CALL_LIMIT: {
        return (a->call_limit.pc > b->call_limit.pc) - (a->call_limit.pc < b->call_limit.pc);
    }
    case TRAP_NON_FINITE_KEY: {
        return (a->non_finite_key.pc > b->non_finite_key.pc) - (a->non_finite_key.pc < b->non_finite_key.pc);
    }
    case TRAP_CONSTRAINT: {
        return slice_compare(a->constraint, b->constraint);
    }
    case TRAP_ARM_BINDINGS: {
        return slice_compare(a->arm_bindings, b->arm_bindings);
    }
    case TRAP_SLOT_VALUE: {
        int order = (a->slot_value.slot > b->slot_value.slot) - (a->slot_value.slot < b->slot_value.slot);
        return order ? order : (a->slot_value.typed > b->slot_value.typed) - (a->slot_value.typed < b->slot_value.typed);
    }
    case TRAP_MISSING_CAPABILITY: {
        int order = (a->missing_capability.pc > b->missing_capability.pc) - (a->missing_capability.pc < b->missing_capability.pc);
        return order ? order : slice_compare(a->missing_capability.capability, b->missing_capability.capability);
    }
    default:
        return 0;
    }
}
struct core_eval_step core_eval_step_clone(const struct core_eval_step *x) {
    return *x;
}
bool core_eval_step_equal(const struct core_eval_step *a, const struct core_eval_step *b) {
    return a->run == b->run && a->pc == b->pc && a->operand == b->operand;
}
int core_eval_step_compare(const struct core_eval_step *a, const struct core_eval_step *b) {
    int order = 0;
    if (!order) order = (a->pc > b->pc) - (a->pc < b->pc);
    return order ? order : (a->operand > b->operand) - (a->operand < b->operand);
}
struct core_eval_step_list core_eval_step_list_clone(struct core_eval_step_list x) {
    struct core_eval_step_list copy = COPY(x);
    return copy;
}
bool core_eval_step_list_equal(struct core_eval_step_list a, struct core_eval_step_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_eval_step_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_eval_step_list_compare(struct core_eval_step_list a, struct core_eval_step_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_eval_step_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct callback_callback_list callback_callback_list_clone(struct callback_callback_list x) {
    struct callback_callback_list copy = COPY(x);
    EACH (item, copy) *item = callback_callback_clone(item);
    return copy;
}
bool callback_callback_list_equal(struct callback_callback_list a, struct callback_callback_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(callback_callback_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int callback_callback_list_compare(struct callback_callback_list a, struct callback_callback_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = callback_callback_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_eval_frame core_eval_frame_clone(const struct core_eval_frame *x) {
    struct core_eval_frame copy = *x;
    copy.steps = core_eval_step_list_clone(copy.steps);
    copy.stack = plan_value_list_clone(copy.stack);
    copy.locals = plan_value_list_clone(copy.locals);
    copy.callbacks = callback_callback_list_clone(copy.callbacks);
    return copy;
}
bool core_eval_frame_equal(const struct core_eval_frame *a, const struct core_eval_frame *b) {
    return core_eval_step_list_equal(a->steps, b->steps) && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && a->scope == b->scope && plan_value_list_equal(a->stack, b->stack) && plan_value_list_equal(a->locals, b->locals) && callback_callback_list_equal(a->callbacks, b->callbacks) && (a->fuel == b->fuel || (a->fuel && b->fuel && fuel_equal(a->fuel, b->fuel))) && a->next == b->next && a->callback_end == b->callback_end && a->stack_base == b->stack_base && a->locals_base == b->locals_base && a->callback_base == b->callback_base && a->depth == b->depth && a->cut == b->cut && a->done == b->done;
}
int core_eval_frame_compare(const struct core_eval_frame *a, const struct core_eval_frame *b) {
    int order = core_eval_step_list_compare(a->steps, b->steps);
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = 0;
    if (!order) order = plan_value_list_compare(a->stack, b->stack);
    if (!order) order = plan_value_list_compare(a->locals, b->locals);
    if (!order) order = callback_callback_list_compare(a->callbacks, b->callbacks);
    if (!order) order = (!a->fuel || !b->fuel ? !!a->fuel - !!b->fuel : fuel_compare(a->fuel, b->fuel));
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->callback_end > b->callback_end) - (a->callback_end < b->callback_end);
    if (!order) order = (a->stack_base > b->stack_base) - (a->stack_base < b->stack_base);
    if (!order) order = (a->locals_base > b->locals_base) - (a->locals_base < b->locals_base);
    if (!order) order = (a->callback_base > b->callback_base) - (a->callback_base < b->callback_base);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = (a->cut > b->cut) - (a->cut < b->cut);
    return order ? order : (a->done > b->done) - (a->done < b->done);
}
struct core_eval_scratch core_eval_scratch_clone(const struct core_eval_scratch *x) {
    struct core_eval_scratch copy = *x;
    copy.stack = plan_value_list_clone(copy.stack);
    copy.locals = plan_value_list_clone(copy.locals);
    return copy;
}
bool core_eval_scratch_equal(const struct core_eval_scratch *a, const struct core_eval_scratch *b) {
    return plan_value_list_equal(a->stack, b->stack) && plan_value_list_equal(a->locals, b->locals);
}
int core_eval_scratch_compare(const struct core_eval_scratch *a, const struct core_eval_scratch *b) {
    int order = plan_value_list_compare(a->stack, b->stack);
    return order ? order : plan_value_list_compare(a->locals, b->locals);
}
struct core_eval_cache_input_list core_eval_cache_input_list_clone(struct core_eval_cache_input_list x) {
    struct core_eval_cache_input_list copy = COPY(x);
    return copy;
}
bool core_eval_cache_input_list_equal(struct core_eval_cache_input_list a, struct core_eval_cache_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_eval_cache_input_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_eval_cache_input_list_compare(struct core_eval_cache_input_list a, struct core_eval_cache_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_eval_cache_input_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_eval_cache_input_list_option core_eval_cache_input_list_option_clone(struct core_eval_cache_input_list_option x) {
    struct core_eval_cache_input_list_option copy = x;
    if (copy.some) copy.value = core_eval_cache_input_list_clone(copy.value);
    return copy;
}
bool core_eval_cache_input_list_option_equal(struct core_eval_cache_input_list_option a, struct core_eval_cache_input_list_option b) {
    return a.some == b.some && (!a.some || core_eval_cache_input_list_equal(a.value, b.value));
}
int core_eval_cache_input_list_option_compare(struct core_eval_cache_input_list_option a, struct core_eval_cache_input_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_eval_cache_input_list_compare(a.value, b.value);
}
struct fuel fuel_clone(const struct fuel *x) {
    struct fuel copy = *x;
    copy.inputs = core_eval_cache_input_list_option_clone(copy.inputs);
    return copy;
}
bool fuel_equal(const struct fuel *a, const struct fuel *b) {
    return a->lists == b->lists && a->calls == b->calls && a->deepest == b->deepest && core_eval_cache_input_list_option_equal(a->inputs, b->inputs);
}
int fuel_compare(const struct fuel *a, const struct fuel *b) {
    int order = (a->lists > b->lists) - (a->lists < b->lists);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    if (!order) order = (a->deepest > b->deepest) - (a->deepest < b->deepest);
    return order ? order : core_eval_cache_input_list_option_compare(a->inputs, b->inputs);
}
struct core_eval_native_input core_eval_native_input_clone(const struct core_eval_native_input *x) {
    return *x;
}
bool core_eval_native_input_equal(const struct core_eval_native_input *a, const struct core_eval_native_input *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_EVAL_NATIVE_INPUT_SLOT:
        return a->slot == b->slot;
    case CORE_EVAL_NATIVE_INPUT_DERIVE:
        return a->derive == b->derive;
    default:
        return true;
    }
}
int core_eval_native_input_compare(const struct core_eval_native_input *a, const struct core_eval_native_input *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_EVAL_NATIVE_INPUT_SLOT: {
        return (a->slot > b->slot) - (a->slot < b->slot);
    }
    case CORE_EVAL_NATIVE_INPUT_DERIVE: {
        return (a->derive > b->derive) - (a->derive < b->derive);
    }
    default:
        return 0;
    }
}
struct core_eval_native_props_json_list core_eval_native_props_json_list_clone(struct core_eval_native_props_json_list x) {
    struct core_eval_native_props_json_list copy = COPY(x);
    EACH (item, copy) *item = core_eval_native_props_json_clone(item);
    return copy;
}
bool core_eval_native_props_json_list_equal(struct core_eval_native_props_json_list a, struct core_eval_native_props_json_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_eval_native_props_json_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_eval_native_props_json_list_compare(struct core_eval_native_props_json_list a, struct core_eval_native_props_json_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_eval_native_props_json_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_core_eval_native_props_json_pair_list slice_core_eval_native_props_json_pair_list_clone(struct slice_core_eval_native_props_json_pair_list x) {
    struct slice_core_eval_native_props_json_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_core_eval_native_props_json_pair_clone(item);
    return copy;
}
bool slice_core_eval_native_props_json_pair_list_equal(struct slice_core_eval_native_props_json_pair_list a, struct slice_core_eval_native_props_json_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_core_eval_native_props_json_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_core_eval_native_props_json_pair_list_compare(struct slice_core_eval_native_props_json_pair_list a, struct slice_core_eval_native_props_json_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_core_eval_native_props_json_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_eval_native_props_json core_eval_native_props_json_clone(const struct core_eval_native_props_json *x) {
    struct core_eval_native_props_json copy = *x;
    switch (copy.kind) {
    case CORE_EVAL_NATIVE_PROPS_JSON_ARRAY:
        copy.array = core_eval_native_props_json_list_clone(copy.array);
        break;
    case CORE_EVAL_NATIVE_PROPS_JSON_OBJECT:
        copy.object = slice_core_eval_native_props_json_pair_list_clone(copy.object);
        break;
    default:
        break;
    }
    return copy;
}
bool core_eval_native_props_json_equal(const struct core_eval_native_props_json *a, const struct core_eval_native_props_json *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_EVAL_NATIVE_PROPS_JSON_STR:
        return slice_equal(a->str, b->str);
    case CORE_EVAL_NATIVE_PROPS_JSON_ARRAY:
        return core_eval_native_props_json_list_equal(a->array, b->array);
    case CORE_EVAL_NATIVE_PROPS_JSON_OBJECT:
        return slice_core_eval_native_props_json_pair_list_equal(a->object, b->object);
    default:
        return true;
    }
}
int core_eval_native_props_json_compare(const struct core_eval_native_props_json *a, const struct core_eval_native_props_json *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_EVAL_NATIVE_PROPS_JSON_STR: {
        return slice_compare(a->str, b->str);
    }
    case CORE_EVAL_NATIVE_PROPS_JSON_ARRAY: {
        return core_eval_native_props_json_list_compare(a->array, b->array);
    }
    case CORE_EVAL_NATIVE_PROPS_JSON_OBJECT: {
        return slice_core_eval_native_props_json_pair_list_compare(a->object, b->object);
    }
    default:
        return 0;
    }
}
struct native_props_parser native_props_parser_clone(const struct native_props_parser *x) {
    return *x;
}
bool native_props_parser_equal(const struct native_props_parser *a, const struct native_props_parser *b) {
    return slice_equal(a->s, b->s) && a->pos == b->pos;
}
int native_props_parser_compare(const struct native_props_parser *a, const struct native_props_parser *b) {
    int order = slice_compare(a->s, b->s);
    return order ? order : (a->pos > b->pos) - (a->pos < b->pos);
}
struct pixels pixels_clone(const struct pixels *x) {
    struct pixels copy = *x;
    copy.value = core_eval_step_list_clone(copy.value);
    return copy;
}
bool pixels_equal(const struct pixels *a, const struct pixels *b) {
    return core_eval_step_list_equal(a->value, b->value);
}
int pixels_compare(const struct pixels *a, const struct pixels *b) {
    return core_eval_step_list_compare(a->value, b->value);
}
struct shareable shareable_clone(const struct shareable *x) {
    struct shareable copy = *x;
    copy.value = bool_option_list_clone(copy.value);
    return copy;
}
bool shareable_equal(const struct shareable *a, const struct shareable *b) {
    return bool_option_list_equal(a->value, b->value);
}
int shareable_compare(const struct shareable *a, const struct shareable *b) {
    return bool_option_list_compare(a->value, b->value);
}
struct core_eval_cache_input core_eval_cache_input_clone(struct core_eval_cache_input x) {
    return x;
}
bool core_eval_cache_input_equal(struct core_eval_cache_input a, struct core_eval_cache_input b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CORE_EVAL_CACHE_INPUT_SLOT:
        return a.slot == b.slot;
    case CORE_EVAL_CACHE_INPUT_PROP:
        return a.prop == b.prop;
    case CORE_EVAL_CACHE_INPUT_ITEM:
        return a.item == b.item;
    case CORE_EVAL_CACHE_INPUT_INDEX:
        return a.index == b.index;
    case CORE_EVAL_CACHE_INPUT_BOUND:
        return a.bound == b.bound;
    default:
        return true;
    }
}
int core_eval_cache_input_compare(struct core_eval_cache_input a, struct core_eval_cache_input b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CORE_EVAL_CACHE_INPUT_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    case CORE_EVAL_CACHE_INPUT_PROP: {
        return (a.prop > b.prop) - (a.prop < b.prop);
    }
    case CORE_EVAL_CACHE_INPUT_ITEM: {
        return (a.item > b.item) - (a.item < b.item);
    }
    case CORE_EVAL_CACHE_INPUT_INDEX: {
        return (a.index > b.index) - (a.index < b.index);
    }
    case CORE_EVAL_CACHE_INPUT_BOUND: {
        return (a.bound > b.bound) - (a.bound < b.bound);
    }
    default:
        return 0;
    }
}
struct cache_kept cache_kept_clone(const struct cache_kept *x) {
    struct cache_kept copy = *x;
    copy.value = plan_value_clone(&copy.value);
    copy.cells = size_set_clone(copy.cells);
    copy.inputs = core_eval_cache_input_list_clone(copy.inputs);
    return copy;
}
bool cache_kept_equal(const struct cache_kept *a, const struct cache_kept *b) {
    return plan_value_equal(&a->value, &b->value) && size_set_equal(a->cells, b->cells) && core_eval_cache_input_list_equal(a->inputs, b->inputs) && a->cut == b->cut && a->lists == b->lists && a->calls == b->calls && a->levels == b->levels;
}
int cache_kept_compare(const struct cache_kept *a, const struct cache_kept *b) {
    int order = plan_value_compare(&a->value, &b->value);
    if (!order) order = size_set_compare(a->cells, b->cells);
    if (!order) order = core_eval_cache_input_list_compare(a->inputs, b->inputs);
    if (!order) order = (a->cut > b->cut) - (a->cut < b->cut);
    if (!order) order = (a->lists > b->lists) - (a->lists < b->lists);
    if (!order) order = (a->calls > b->calls) - (a->calls < b->calls);
    return order ? order : (a->levels > b->levels) - (a->levels < b->levels);
}
struct u32_cache_kept_shared_pair_list u32_cache_kept_shared_pair_list_clone(struct u32_cache_kept_shared_pair_list x) {
    struct u32_cache_kept_shared_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_cache_kept_shared_pair_clone((*item));
    return copy;
}
bool u32_cache_kept_shared_pair_list_equal(struct u32_cache_kept_shared_pair_list a, struct u32_cache_kept_shared_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_cache_kept_shared_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_cache_kept_shared_pair_list_compare(struct u32_cache_kept_shared_pair_list a, struct u32_cache_kept_shared_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_cache_kept_shared_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cache_shared cache_shared_clone(const struct cache_shared *x) {
    struct cache_shared copy = *x;
    copy.value = u32_cache_kept_shared_pair_list_clone(copy.value);
    return copy;
}
bool cache_shared_equal(const struct cache_shared *a, const struct cache_shared *b) {
    return u32_cache_kept_shared_pair_list_equal(a->value, b->value);
}
int cache_shared_compare(const struct cache_shared *a, const struct cache_shared *b) {
    return u32_cache_kept_shared_pair_list_compare(a->value, b->value);
}
struct too_long too_long_clone(const struct too_long *x) {
    return *x;
}
bool too_long_equal(const struct too_long *a, const struct too_long *b) {
    (void)a;
    (void)b;
    return true;
}
int too_long_compare(const struct too_long *a, const struct too_long *b) {
    (void)a;
    (void)b;
    return 0;
}
struct strings_built strings_built_clone(const struct strings_built *x) {
    return *x;
}
bool strings_built_equal(const struct strings_built *a, const struct strings_built *b) {
    return slice_equal(a->out, b->out) && u16_option_equal(a->pending, b->pending) && a->limit == b->limit;
}
int strings_built_compare(const struct strings_built *a, const struct strings_built *b) {
    int order = slice_compare(a->out, b->out);
    if (!order) order = u16_option_compare(a->pending, b->pending);
    return order ? order : (a->limit > b->limit) - (a->limit < b->limit);
}
struct strings_part strings_part_clone(const struct strings_part *x) {
    return *x;
}
bool strings_part_equal(const struct strings_part *a, const struct strings_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STRINGS_PART_TEXT:
        return slice_equal(a->text, b->text);
    default:
        return true;
    }
}
int strings_part_compare(const struct strings_part *a, const struct strings_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STRINGS_PART_TEXT: {
        return slice_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct core_eval_step_list_option core_eval_step_list_option_clone(struct core_eval_step_list_option x) {
    struct core_eval_step_list_option copy = x;
    if (copy.some) copy.value = core_eval_step_list_clone(copy.value);
    return copy;
}
bool core_eval_step_list_option_equal(struct core_eval_step_list_option a, struct core_eval_step_list_option b) {
    return a.some == b.some && (!a.some || core_eval_step_list_equal(a.value, b.value));
}
int core_eval_step_list_option_compare(struct core_eval_step_list_option a, struct core_eval_step_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_eval_step_list_compare(a.value, b.value);
}
struct u32_cache_kept_shared_pair u32_cache_kept_shared_pair_clone(struct u32_cache_kept_shared_pair x) {
    struct u32_cache_kept_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool u32_cache_kept_shared_pair_equal(struct u32_cache_kept_shared_pair a, struct u32_cache_kept_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && cache_kept_equal(a.second, b.second)));
}
int u32_cache_kept_shared_pair_compare(struct u32_cache_kept_shared_pair a, struct u32_cache_kept_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : cache_kept_compare(a.second, b.second));
}
struct size_core_eval_step_list_pair_list size_core_eval_step_list_pair_list_clone(struct size_core_eval_step_list_pair_list x) {
    struct size_core_eval_step_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_core_eval_step_list_pair_clone(item);
    return copy;
}
bool size_core_eval_step_list_pair_list_equal(struct size_core_eval_step_list_pair_list a, struct size_core_eval_step_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_core_eval_step_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_core_eval_step_list_pair_list_compare(struct size_core_eval_step_list_pair_list a, struct size_core_eval_step_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_core_eval_step_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_eval_step_list_pair size_core_eval_step_list_pair_clone(const struct size_core_eval_step_list_pair *x) {
    struct size_core_eval_step_list_pair copy = *x;
    copy.second = core_eval_step_list_clone(copy.second);
    return copy;
}
bool size_core_eval_step_list_pair_equal(const struct size_core_eval_step_list_pair *a, const struct size_core_eval_step_list_pair *b) {
    return a->first == b->first && core_eval_step_list_equal(a->second, b->second);
}
int size_core_eval_step_list_pair_compare(const struct size_core_eval_step_list_pair *a, const struct size_core_eval_step_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : core_eval_step_list_compare(a->second, b->second);
}
struct core_eval_step_list_list core_eval_step_list_list_clone(struct core_eval_step_list_list x) {
    struct core_eval_step_list_list copy = COPY(x);
    EACH (item, copy) *item = core_eval_step_list_clone((*item));
    return copy;
}
bool core_eval_step_list_list_equal(struct core_eval_step_list_list a, struct core_eval_step_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_eval_step_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_eval_step_list_list_compare(struct core_eval_step_list_list a, struct core_eval_step_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_eval_step_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u32_pair_core_eval_step_list_map u32_u32_pair_core_eval_step_list_map_clone(struct u32_u32_pair_core_eval_step_list_map x) {
    struct u32_u32_pair_core_eval_step_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = core_eval_step_list_clone(item->value);
    }
    return copy;
}
bool u32_u32_pair_core_eval_step_list_map_equal(struct u32_u32_pair_core_eval_step_list_map a, struct u32_u32_pair_core_eval_step_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && core_eval_step_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_u32_pair_core_eval_step_list_map_compare(struct u32_u32_pair_core_eval_step_list_map a, struct u32_u32_pair_core_eval_step_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = core_eval_step_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_core_eval_step_list_map size_core_eval_step_list_map_clone(struct size_core_eval_step_list_map x) {
    struct size_core_eval_step_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = core_eval_step_list_clone(item->value);
    }
    return copy;
}
bool size_core_eval_step_list_map_equal(struct size_core_eval_step_list_map a, struct size_core_eval_step_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && core_eval_step_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_core_eval_step_list_map_compare(struct size_core_eval_step_list_map a, struct size_core_eval_step_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = core_eval_step_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_number_evaluator_pair_list u32_number_evaluator_pair_list_clone(struct u32_number_evaluator_pair_list x) {
    struct u32_number_evaluator_pair_list copy = COPY(x);
    return copy;
}
bool u32_number_evaluator_pair_list_equal(struct u32_number_evaluator_pair_list a, struct u32_number_evaluator_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_number_evaluator_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_number_evaluator_pair_list_compare(struct u32_number_evaluator_pair_list a, struct u32_number_evaluator_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_number_evaluator_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct number_evaluator number_evaluator_clone(struct number_evaluator x) {
    return x;
}
bool number_evaluator_equal(struct number_evaluator a, struct number_evaluator b) {
    return a.call == b.call;
}
int number_evaluator_compare(struct number_evaluator a, struct number_evaluator b) {
    return 0;
}
struct u32_number_evaluator_pair u32_number_evaluator_pair_clone(struct u32_number_evaluator_pair x) {
    return x;
}
bool u32_number_evaluator_pair_equal(struct u32_number_evaluator_pair a, struct u32_number_evaluator_pair b) {
    return a.first == b.first && number_evaluator_equal(a.second, b.second);
}
int u32_number_evaluator_pair_compare(struct u32_number_evaluator_pair a, struct u32_number_evaluator_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : number_evaluator_compare(a.second, b.second);
}
struct size_demand_map size_demand_map_clone(struct size_demand_map x) {
    struct size_demand_map copy = COPY(x);
    return copy;
}
bool size_demand_map_equal(struct size_demand_map a, struct size_demand_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int size_demand_map_compare(struct size_demand_map a, struct size_demand_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_demand_pair_list size_demand_pair_list_clone(struct size_demand_pair_list x) {
    struct size_demand_pair_list copy = COPY(x);
    return copy;
}
bool size_demand_pair_list_equal(struct size_demand_pair_list a, struct size_demand_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_demand_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_demand_pair_list_compare(struct size_demand_pair_list a, struct size_demand_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_demand_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_demand_pair size_demand_pair_clone(struct size_demand_pair x) {
    return x;
}
bool size_demand_pair_equal(struct size_demand_pair a, struct size_demand_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_demand_pair_compare(struct size_demand_pair a, struct size_demand_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct callback_key_option callback_key_option_clone(struct callback_key_option x) {
    return x;
}
bool callback_key_option_equal(struct callback_key_option a, struct callback_key_option b) {
    return a.some == b.some && (!a.some || callback_key_equal(&a.value, &b.value));
}
int callback_key_option_compare(struct callback_key_option a, struct callback_key_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return callback_key_compare(&a.value, &b.value);
}
struct core_eval_operation core_eval_operation_clone(struct core_eval_operation x) {
    return x;
}
bool core_eval_operation_equal(struct core_eval_operation a, struct core_eval_operation b) {
    return a.call == b.call;
}
int core_eval_operation_compare(struct core_eval_operation a, struct core_eval_operation b) {
    return 0;
}
struct core_eval_operation_slice_pair core_eval_operation_slice_pair_clone(struct core_eval_operation_slice_pair x) {
    return x;
}
bool core_eval_operation_slice_pair_equal(struct core_eval_operation_slice_pair a, struct core_eval_operation_slice_pair b) {
    return core_eval_operation_equal(a.first, b.first) && slice_equal(a.second, b.second);
}
int core_eval_operation_slice_pair_compare(struct core_eval_operation_slice_pair a, struct core_eval_operation_slice_pair b) {
    int order = core_eval_operation_compare(a.first, b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct core_eval_operation_slice_pair_option core_eval_operation_slice_pair_option_clone(struct core_eval_operation_slice_pair_option x) {
    return x;
}
bool core_eval_operation_slice_pair_option_equal(struct core_eval_operation_slice_pair_option a, struct core_eval_operation_slice_pair_option b) {
    return a.some == b.some && (!a.some || core_eval_operation_slice_pair_equal(a.value, b.value));
}
int core_eval_operation_slice_pair_option_compare(struct core_eval_operation_slice_pair_option a, struct core_eval_operation_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_eval_operation_slice_pair_compare(a.value, b.value);
}
struct slice_core_eval_native_props_json_pair slice_core_eval_native_props_json_pair_clone(const struct slice_core_eval_native_props_json_pair *x) {
    struct slice_core_eval_native_props_json_pair copy = *x;
    copy.second = core_eval_native_props_json_clone(&copy.second);
    return copy;
}
bool slice_core_eval_native_props_json_pair_equal(const struct slice_core_eval_native_props_json_pair *a, const struct slice_core_eval_native_props_json_pair *b) {
    return slice_equal(a->first, b->first) && core_eval_native_props_json_equal(&a->second, &b->second);
}
int slice_core_eval_native_props_json_pair_compare(const struct slice_core_eval_native_props_json_pair *a, const struct slice_core_eval_native_props_json_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : core_eval_native_props_json_compare(&a->second, &b->second);
}
struct core_eval_native_props_json_option core_eval_native_props_json_option_clone(struct core_eval_native_props_json_option x) {
    struct core_eval_native_props_json_option copy = x;
    if (copy.some) copy.value = core_eval_native_props_json_clone(&copy.value);
    return copy;
}
bool core_eval_native_props_json_option_equal(struct core_eval_native_props_json_option a, struct core_eval_native_props_json_option b) {
    return a.some == b.some && (!a.some || core_eval_native_props_json_equal(&a.value, &b.value));
}
int core_eval_native_props_json_option_compare(struct core_eval_native_props_json_option a, struct core_eval_native_props_json_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_eval_native_props_json_compare(&a.value, &b.value);
}
struct locale_field_locale_field_pair locale_field_locale_field_pair_clone(struct locale_field_locale_field_pair x) {
    return x;
}
bool locale_field_locale_field_pair_equal(struct locale_field_locale_field_pair a, struct locale_field_locale_field_pair b) {
    return a.first == b.first && a.second == b.second;
}
int locale_field_locale_field_pair_compare(struct locale_field_locale_field_pair a, struct locale_field_locale_field_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct f64_f64_apart_triple f64_f64_apart_triple_clone(struct f64_f64_apart_triple x) {
    return x;
}
bool f64_f64_apart_triple_equal(struct f64_f64_apart_triple a, struct f64_f64_apart_triple b) {
    return a.first == b.first && a.second == b.second && a.third == b.third;
}
int f64_f64_apart_triple_compare(struct f64_f64_apart_triple a, struct f64_f64_apart_triple b) {
    int order = (a.first > b.first) - (a.first < b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : (a.third > b.third) - (a.third < b.third);
}
struct f64_f64_apart_triple_option f64_f64_apart_triple_option_clone(struct f64_f64_apart_triple_option x) {
    return x;
}
bool f64_f64_apart_triple_option_equal(struct f64_f64_apart_triple_option a, struct f64_f64_apart_triple_option b) {
    return a.some == b.some && (!a.some || f64_f64_apart_triple_equal(a.value, b.value));
}
int f64_f64_apart_triple_option_compare(struct f64_f64_apart_triple_option a, struct f64_f64_apart_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return f64_f64_apart_triple_compare(a.value, b.value);
}
struct strings_part_list strings_part_list_clone(struct strings_part_list x) {
    struct strings_part_list copy = COPY(x);
    return copy;
}
bool strings_part_list_equal(struct strings_part_list a, struct strings_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(strings_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int strings_part_list_compare(struct strings_part_list a, struct strings_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = strings_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pixels_option pixels_option_clone(struct pixels_option x) {
    struct pixels_option copy = x;
    if (copy.some) copy.value = pixels_clone(&copy.value);
    return copy;
}
bool pixels_option_equal(struct pixels_option a, struct pixels_option b) {
    return a.some == b.some && (!a.some || pixels_equal(&a.value, &b.value));
}
int pixels_option_compare(struct pixels_option a, struct pixels_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return pixels_compare(&a.value, &b.value);
}
struct resource_part_option resource_part_option_clone(struct resource_part_option x) {
    return x;
}
bool resource_part_option_equal(struct resource_part_option a, struct resource_part_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int resource_part_option_compare(struct resource_part_option a, struct resource_part_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct plan_value_trap_result plan_value_trap_result_clone(const struct plan_value_trap_result *x) {
    struct plan_value_trap_result copy = *x;
    if (copy.ok) copy.value = plan_value_clone(&copy.value);
    if (!copy.ok) copy.error = trap_clone(&copy.error);
    return copy;
}
bool plan_value_trap_result_equal(const struct plan_value_trap_result *a, const struct plan_value_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? plan_value_equal(&a->value, &b->value) : trap_equal(&a->error, &b->error);
}
int plan_value_trap_result_compare(const struct plan_value_trap_result *a, const struct plan_value_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? plan_value_compare(&a->value, &b->value) : trap_compare(&a->error, &b->error);
}
struct core_tree_node_plan_value_list_any_box_pair_trap_result core_tree_node_plan_value_list_any_box_pair_trap_result_clone(const struct core_tree_node_plan_value_list_any_box_pair_trap_result *x) {
    struct core_tree_node_plan_value_list_any_box_pair_trap_result copy = *x;
    if (copy.ok) copy.value = core_tree_node_plan_value_list_any_box_pair_clone(&copy.value);
    if (!copy.ok) copy.error = trap_clone(&copy.error);
    return copy;
}
bool core_tree_node_plan_value_list_any_box_pair_trap_result_equal(const struct core_tree_node_plan_value_list_any_box_pair_trap_result *a, const struct core_tree_node_plan_value_list_any_box_pair_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? core_tree_node_plan_value_list_any_box_pair_equal(&a->value, &b->value) : trap_equal(&a->error, &b->error);
}
int core_tree_node_plan_value_list_any_box_pair_trap_result_compare(const struct core_tree_node_plan_value_list_any_box_pair_trap_result *a, const struct core_tree_node_plan_value_list_any_box_pair_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? core_tree_node_plan_value_list_any_box_pair_compare(&a->value, &b->value) : trap_compare(&a->error, &b->error);
}
struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_clone(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result *x) {
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result copy = *x;
    if (copy.ok) copy.value = core_tree_node_plan_value_list_instances_instances_plan_value_pair_clone(&copy.value);
    if (!copy.ok) copy.error = trap_clone(&copy.error);
    return copy;
}
bool core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_equal(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? core_tree_node_plan_value_list_instances_instances_plan_value_pair_equal(&a->value, &b->value) : trap_equal(&a->error, &b->error);
}
int core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_compare(const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result *a, const struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? core_tree_node_plan_value_list_instances_instances_plan_value_pair_compare(&a->value, &b->value) : trap_compare(&a->error, &b->error);
}
struct core_eval_step_list_option_list core_eval_step_list_option_list_clone(struct core_eval_step_list_option_list x) {
    struct core_eval_step_list_option_list copy = COPY(x);
    EACH (item, copy) *item = core_eval_step_list_option_clone((*item));
    return copy;
}
bool core_eval_step_list_option_list_equal(struct core_eval_step_list_option_list a, struct core_eval_step_list_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_eval_step_list_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int core_eval_step_list_option_list_compare(struct core_eval_step_list_option_list a, struct core_eval_step_list_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_eval_step_list_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
