// engine/core-eval/src/lib.rs
#include "core-eval.h"

static bool core_eval_resume_callback(struct core_eval_frame *f, struct trap *error);
static bool core_eval_execute_with(struct core_eval_frame *f,
                                   bool (*dispatch)(void *context, struct core_eval_frame *,
                                                    const struct core_eval_step *, struct trap *error),
                                   void *context, struct plan_value *out, struct trap *error);

static struct slice trap_debug_text(const struct trap *t) {
    struct builder b = {};
    trap_debug(&b, t);
    return built(&b);
}

// lib.rs:135-143
struct trap trap_at(struct trap self, struct read_site site) {
    if (self.kind == TRAP_READER || self.kind == TRAP_SLOT_VALUE)
        return self;
    return (struct trap){.kind = TRAP_READER, .reader = {site, BOX(self)}};
}

// lib.rs:145-150
struct trap trap_asking(struct trap self, struct question_site site) {
    return (struct trap){.kind = TRAP_QUESTION, .question = {site, BOX(self)}};
}

// lib.rs:152-162
struct slice trap_bound(const struct trap *self) {
    switch (self->kind) {
    case TRAP_STRING_TOO_LONG:
        return TEXT(": past the 64 MiB a string may hold");
    case TRAP_VALUE_TOO_LARGE:
        return TEXT(": past the 16,777,216 nodes or 64 MiB a value may hold");
    case TRAP_VALUE_TOO_DEEP:
        return TEXT(": past 64 levels");
    case TRAP_ITERATION_LIMIT:
        return TEXT(": past the 65,536 list steps one evaluation may take");
    case TRAP_CALL_LIMIT:
        return TEXT(": past the 65,536 derive calls one evaluation may take");
    case TRAP_CALL_DEPTH:
        return TEXT(": past 64 derive call levels");
    default:
        return TEXT("");
    }
}

// lib.rs:165-209
struct slice trap_request_message(const struct trap *self, const struct plan *plan) {
    if (self->kind == TRAP_READER && self->reader.site.kind == READ_SITE_DERIVE) {
        const struct trap *cause = self->reader.cause;
        struct builder b = {};
        put(&b, TEXT("Trap("));
        trap_debug(&b, cause);
        put(&b, TEXT(") in derive "));
        put_text_debug(&b, plan_str(plan, plan_derive(plan, self->reader.site.derive)->name));
        put(&b, trap_bound(cause));
        return built(&b);
    }
    if (self->kind == TRAP_READER && self->reader.site.kind == READ_SITE_RESOURCE) {
        const struct trap *cause = self->reader.cause;
        struct slice name = plan_str(plan, plan->resources.at[self->reader.site.resource].name);
        if (cause->kind == TRAP_QUESTION) {
            struct question_site site = cause->question.site;
            const struct trap *inner = cause->question.cause;
            struct builder b = {};
            put(&b, TEXT("Trap("));
            trap_debug(&b, inner);
            put(&b, TEXT(") in resource "));
            put_text_debug(&b, name);
            put(&b, TEXT(" "));
            switch (site.kind) {
            case QUESTION_SITE_GATE:
                put(&b, TEXT("gate"));
                break;
            case QUESTION_SITE_ARGUMENT:
                put_format(&b, "argument {}", site.argument + 1);
                break;
            case QUESTION_SITE_LIST:
                put(&b, TEXT("each subject"));
                break;
            case QUESTION_SITE_KEY:
                put(&b, TEXT("each key"));
                break;
            case QUESTION_SITE_PAGE_KEY:
                put(&b, TEXT("query identity"));
                break;
            case QUESTION_SITE_CONTINUATION:
                put(&b, TEXT("next cursor"));
                break;
            }
            put(&b, trap_bound(inner));
            return built(&b);
        }
        if (cause->kind == TRAP_NON_FINITE_KEY) {
            struct builder b = {};
            put(&b, TEXT("ResourceKey { resource: "));
            put_text_debug(&b, name);
            put(&b, TEXT(" }"));
            return built(&b);
        }
        return trap_message(self, plan);
    }
    if (self->kind == TRAP_READER && self->reader.site.kind == READ_SITE_REGION
        && self->reader.cause->kind == TRAP_NON_FINITE_KEY) {
        return format("Instance(KeyKind {{ region: RegionsId({}) }})", self->reader.site.region);
    }
    return trap_message(self, plan);
}

// lib.rs:211-220
struct slice_option trap_constraint(const struct trap *self) {
    switch (self->kind) {
    case TRAP_ARM_BINDINGS:
        return (struct slice_option){true, TEXT("regions.arm-bindings")};
    case TRAP_CONSTRAINT: {
        struct slice key, rest;
        if (slice_split_once(self->constraint, TEXT(". "), &key, &rest))
            return (struct slice_option){true, key};
        return (struct slice_option){true, self->constraint};
    }
    case TRAP_READER:
        return trap_constraint(self->reader.cause);
    case TRAP_QUESTION:
        return trap_constraint(self->question.cause);
    default:
        return (struct slice_option){};
    }
}

// lib.rs:223-275
struct slice trap_message(const struct trap *self, const struct plan *plan) {
    switch (self->kind) {
    case TRAP_QUESTION:
        return trap_message(self->question.cause, plan);
    case TRAP_CONSTRAINT:
        return self->constraint;
    case TRAP_ARM_BINDINGS:
        return format("regions.arm-bindings. Rebuild the plan and its evaluator together ({}).",
                      self->arm_bindings);
    case TRAP_READER: {
        struct read_site site = self->reader.site;
        struct builder place = {};
        switch (site.kind) {
        case READ_SITE_DERIVE:
            put_format(&place, "derive `{}`", plan_str(plan, plan_derive(plan, site.derive)->name));
            break;
        case READ_SITE_RESOURCE:
            put_format(&place, "resource `{}`", plan_str(plan, plan->resources.at[site.resource].name));
            break;
        case READ_SITE_BINDING:
            put_format(&place, "binding {}", site.binding);
            break;
        case READ_SITE_REGION:
            put_format(&place, "region {}", site.region);
            break;
        }
        return format("{} refused because {}", built(&place), trap_message(self->reader.cause, plan));
    }
    case TRAP_NON_FINITE_SOURCE_ARGUMENT: {
        struct slice detail = format("source argument {} contains a non-finite number",
                                     self->non_finite_source_argument.argument + 1);
        if (self->non_finite_source_argument.pc.some)
            return format("{} at byte {}", detail, self->non_finite_source_argument.pc.value);
        return detail;
    }
    case TRAP_ITERATION_LIMIT:
        return format("{}{}", trap_debug_text(self), trap_bound(self));
    case TRAP_RANGE_COUNT:
        return format("range requires a finite, nonnegative whole count at byte {}", self->range_count.pc);
    case TRAP_NON_FINITE_KEY:
        return format("the row key contains a non-finite number at byte {}", self->non_finite_key.pc);
    case TRAP_PATH_PARAMETER:
        return format("the path parameter is empty, a dot segment or reserved at byte {}",
                      self->path_parameter.pc);
    case TRAP_SLOT_VALUE: {
        struct slice name = plan_str(plan, plan->slots.at[self->slot_value.slot].name);
        struct slice held =
            self->slot_value.typed ? TEXT("a number that is not finite") : TEXT("a value of the wrong type");
        return format("slot `{}` initialized with {}", name, held);
    }
    case TRAP_MISSING_CAPABILITY:
        return format("{} at byte {}", self->missing_capability.capability, self->missing_capability.pc);
    default:
        return trap_debug_text(self);
    }
}

// lib.rs:279-289
bool trap_refused(const struct trap *self) {
    switch (self->kind) {
    case TRAP_PATH_PARAMETER:
    case TRAP_STRING_TOO_LONG:
    case TRAP_VALUE_TOO_LARGE:
    case TRAP_VALUE_TOO_DEEP:
    case TRAP_RANGE_COUNT:
    case TRAP_ITERATION_LIMIT:
        return true;
    default:
        return false;
    }
}

// lib.rs:296-316
bool core_eval_check_value(const struct plan *p, uint32_t ty, const struct plan_value *v, bool capture,
                           enum value_error *error) {
    if (capture) {
        if (plan_value_typed(v, p, ty))
            return true;
        *error = VALUE_ERROR_TYPE;
        return false;
    }
    if (!plan_value_conforms(v, p, ty)) {
        *error = plan_value_typed(v, p, ty) ? VALUE_ERROR_NON_FINITE : VALUE_ERROR_TYPE;
        return false;
    }
    if (plan_value_text_len(v) > MAX_STRING) {
        *error = VALUE_ERROR_STRING_TOO_LONG;
        return false;
    }
    return true;
}

// lib.rs:561-568
enum demand demand_merge(enum demand self, enum demand other) {
    if (self == DEMAND_REFRESH || other == DEMAND_REFRESH)
        return DEMAND_REFRESH;
    if (self == DEMAND_OBSERVE)
        return other;
    if (other == DEMAND_OBSERVE)
        return self;
    if (self == other)
        return self;
    return DEMAND_MORE_OR_RETRY;
}

// lib.rs:595-605
struct resource_part_option resource_part_from_opcode(enum opcode op) {
    switch (op) {
    case OPCODE_LOAD_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_VALUE};
    case OPCODE_PENDING_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_PENDING};
    case OPCODE_FAILED_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_FAILED};
    case OPCODE_CURRENT_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_CURRENT};
    case OPCODE_HAS_MORE_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_HAS_MORE};
    case OPCODE_CAPPED_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_CAPPED};
    case OPCODE_PENDING_MORE_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_PENDING_MORE};
    case OPCODE_FAILED_MORE_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_FAILED_MORE};
    case OPCODE_FAILURE_MORE_RESOURCE:
        return (struct resource_part_option){true, RESOURCE_PART_FAILURE_MORE};
    default:
        return (struct resource_part_option){};
    }
}

// lib.rs:608-610
bool core_eval_reads_resource(enum opcode op) {
    return op == OPCODE_FAILURE_RESOURCE || resource_part_from_opcode(op).some;
}

// lib.rs:619-621
struct trap core_eval_step_mismatch(const struct core_eval_step *self, enum opcode op) {
    return (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {self->pc, op}};
}

// The read of a projected length, installed by core_eval_step_projected_length.
static bool core_eval_projected_length_read(struct core_eval_frame *f, const struct core_eval_step *s,
                                            struct trap *error) {
    struct plan_value lengths;
    if (!f->scope->slot(f->scope->self, (uint32_t)(s->operand >> 32), s->pc, &lengths, error))
        return false;
    if (lengths.kind != PLAN_VALUE_LIST) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    double n = 0.;
    if (lengths.list.count) {
        uint32_t at = (uint32_t)s->operand;
        struct f64_option item =
            at < lengths.list.count ? plan_value_as_number(&lengths.list.at[at]) : (struct f64_option){};
        if (!item.some) {
            *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
            return false;
        }
        n = item.value;
    }
    PUSH(&f->stack, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n}));
    f->next += 1;
    return true;
}

// lib.rs:625-645
void core_eval_step_projected_length(struct core_eval_step *self, uint32_t slot, uint32_t index) {
    self->operand = ((uint64_t)slot << 32) | index;
    self->run = core_eval_projected_length_read;
}

// lib.rs:667-690
struct core_eval_frame core_eval_frame_new(struct core_eval_step_list steps, const struct plan *plan,
                                           struct core_eval_scope *scope, struct fuel *fuel) {
    return (struct core_eval_frame){
        .steps = steps, .plan = plan, .scope = scope, .fuel = fuel, .callback_end = SIZE_MAX};
}

// lib.rs:691-696
uint32_t core_eval_frame_wire(const struct core_eval_frame *self, size_t index) {
    size_t n = self->steps.count;
    if (index < n)
        return (uint32_t)self->steps.at[index].pc;
    if (n)
        return (uint32_t)self->steps.at[n - 1].pc + 1;
    return 0;
}

// lib.rs:699-703
bool core_eval_frame_index(const struct core_eval_frame *self, const struct core_eval_step *s, size_t len,
                           uint32_t *out, struct trap *error) {
    (void)self;
    if (s->operand < len) {
        *out = (uint32_t)s->operand;
        return true;
    }
    *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
    return false;
}

// lib.rs:705-710
struct size_option core_eval_frame_arguments(const struct core_eval_frame *self, size_t count) {
    if (self->stack.count < count)
        return (struct size_option){};
    size_t at = self->stack.count - count;
    if (at < self->stack_base)
        return (struct size_option){};
    return (struct size_option){true, at};
}

// lib.rs:712-720
bool core_eval_frame_intent_args(struct core_eval_frame *self, const struct core_eval_step *s,
                                 struct plan_value_list *out, struct trap *error) {
    if (self->depth != 0) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    struct size_option start = core_eval_frame_arguments(self, (uint16_t)s->operand);
    if (!start.some) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {s->pc}};
        return false;
    }
    struct plan_value_list items = {};
    for (size_t i = start.value; i < self->stack.count; i++)
        PUSH(&items, self->stack.at[i]);
    self->stack.count = start.value;
    *out = items;
    return true;
}

// lib.rs:722-727
bool core_eval_frame_pop(struct core_eval_frame *self, size_t pc, struct plan_value *out,
                         struct trap *error) {
    if (self->stack.count == self->stack_base) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {pc}};
        return false;
    }
    *out = *POP(&self->stack);
    return true;
}

// lib.rs:729-733
bool core_eval_frame_top_mut(struct core_eval_frame *self, size_t pc, struct plan_value **out,
                             struct trap *error) {
    if (self->stack.count <= self->stack_base) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {pc}};
        return false;
    }
    *out = &self->stack.at[self->stack.count - 1];
    return true;
}

// lib.rs:734-736
const struct callback_callback *core_eval_frame_active_callback(const struct core_eval_frame *self) {
    if (self->callbacks.count <= self->callback_base)
        return nullptr;
    return &self->callbacks.at[self->callbacks.count - 1];
}

// lib.rs:748-766
bool core_eval_scratch_run(struct core_eval_scratch *self, struct core_eval_step_list steps,
                           const struct plan *plan, struct core_eval_scope *scope, struct plan_value *out,
                           struct trap *error) {
    struct fuel fuel = {};
    struct core_eval_frame frame = core_eval_frame_new(steps, plan, scope, &fuel);
    frame.stack = TAKE(&self->stack);
    frame.locals = TAKE(&self->locals);
    if (!core_eval_execute(&frame, out, error))
        return false;
    frame.stack.count = 0;
    frame.locals.count = 0;
    self->stack = frame.stack;
    self->locals = frame.locals;
    return true;
}

// lib.rs:769-771
bool core_eval_run(struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope,
                   struct plan_value *out, struct trap *error) {
    return core_eval_run_at_depth(steps, plan, scope, 0, out, error);
}

// lib.rs:780-793
bool core_eval_run_at_depth(struct core_eval_step_list steps, const struct plan *plan,
                            struct core_eval_scope *scope, size_t depth, struct plan_value *out,
                            struct trap *error) {
    struct fuel fuel = {};
    struct core_eval_frame f = core_eval_frame_new(steps, plan, scope, &fuel);
    f.depth = depth;
    return core_eval_execute(&f, out, error);
}

// lib.rs:854-857
static bool core_eval_resume_callback(struct core_eval_frame *f, struct trap *error) {
    const struct callback_callback *c = core_eval_frame_active_callback(f);
    if (!c) {
        *error = (struct trap){.kind = TRAP_NO_RESULT};
        return false;
    }
    size_t end = c->end;
    bool (*resume)(struct core_eval_frame *, size_t, struct trap *error) = c->resume;
    return resume(f, core_eval_frame_wire(f, end), error);
}

static bool core_eval_dispatch_step(void *context, struct core_eval_frame *f,
                                    const struct core_eval_step *step, struct trap *error) {
    (void)context;
    return step->run(f, step, error);
}

// lib.rs:859-861
bool core_eval_execute(struct core_eval_frame *f, struct plan_value *out, struct trap *error) {
    return core_eval_execute_with(f, core_eval_dispatch_step, nullptr, out, error);
}

// lib.rs:863-883
static bool core_eval_execute_with(struct core_eval_frame *f,
                                   bool (*dispatch)(void *context, struct core_eval_frame *,
                                                    const struct core_eval_step *, struct trap *error),
                                   void *context, struct plan_value *out, struct trap *error) {
    struct core_eval_step_list steps = f->steps;
    for (;;) {
        if (f->next == f->callback_end) {
            if (!core_eval_resume_callback(f, error))
                return false;
            continue;
        }
        if (f->next >= steps.count) {
            if (!f->done) {
                *error = (struct trap){.kind = TRAP_NO_RESULT};
                return false;
            }
            struct plan_value value = {.kind = PLAN_VALUE_UNIT};
            struct plan_value popped;
            struct trap ignored = {};
            if (core_eval_frame_pop(f, 0, &popped, &ignored))
                value = popped;
            *out = value;
            return true;
        }
        const struct core_eval_step *step = &steps.at[f->next];
        f->next += 1;
        if (!dispatch(context, f, step, error))
            return false;
    }
}

// lib.rs:894-897
bool op_number(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    (void)error;
    PUSH(&f->stack, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = bits_double(s->operand)}));
    return true;
}
