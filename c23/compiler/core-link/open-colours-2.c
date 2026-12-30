// engine/core-link/src/open_colours.rs
#include "core-link.h"

static void open_colours_action_arguments(const struct plan *plan, uint32_t target,
                                          void (*visit)(void *context, struct plan_code), void *context);
void open_colours_open_words(const struct plan *plan, struct bindings_row binding,
                             void (*word)(void *context, struct slice), void *context);

// A code body that the open-value walk visits, and the slot that it stores, if any.
struct open_colours_body {
    struct plan_code code;
    struct u32_option slot;
};
LIST(open_colours_body_list, struct open_colours_body);

struct open_colours_caret_scan {
    const struct plan *plan;
    bool found;
};

static void open_colours_caret_word(void *context, struct slice word) {
    struct open_colours_caret_scan *scan = context;
    scan->found |= open_colours_caret_role(scan->plan, word).some;
}

static bool open_colours_caret_value(void *context, struct plan_value value) {
    if (value.kind == PLAN_VALUE_STR)
        open_colours_caret_word(context, value.str);
    return true;
}

// open_colours.rs:98-112
bool open_colours_caret_follows_host(const struct plan *plan, struct bindings_row binding) {
    struct open_colours_caret_scan scan = {plan, false};
    bool closed = code_binding_closed_values(plan, binding, open_colours_caret_value, &scan);
    if (!closed)
        open_colours_open_words(plan, binding, open_colours_caret_word, &scan);
    return scan.found;
}

// The next instruction of a decoded list, or false when the list has ended or the instruction is malformed.
static bool open_colours_step(const struct bytecode_instruction_bytecode_decode_error_result_list *steps,
                              uint32_t *next, struct bytecode_instruction *out) {
    if (*next >= steps->count || !steps->at[*next].ok)
        return false;
    *out = steps->at[(*next)++].value;
    return true;
}

// open_colours.rs:129-156
struct slice_option open_colours_initial_word(const struct plan *plan, struct plan_code expr) {
    struct u8_list code = plan_code_at(plan, expr);
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(code);
    uint32_t next = 0;
    struct bytecode_instruction slot = {}, field = {}, ret = {};
    if (!open_colours_step(&steps, &next, &slot) || !open_colours_step(&steps, &next, &field)
        || !open_colours_step(&steps, &next, &ret))
        return (struct slice_option){};
    if (slot.op != OPCODE_LOAD_SLOT || field.op != OPCODE_FIELD || ret.op != OPCODE_RETURN)
        return (struct slice_option){};
    if (slot.args.at[0] >= plan->slots.count)
        return (struct slice_option){};
    struct u8_list init = plan_code_at(plan, plan->slots.at[slot.args.at[0]].init);
    struct bytecode_instruction_bytecode_decode_error_result_list init_steps = bytecode_instructions(init);
    struct slice_option word = {};
    next = 0;
    for (uint32_t index = 0;; index++) {
        struct bytecode_instruction step = {};
        if (!open_colours_step(&init_steps, &next, &step))
            return (struct slice_option){};
        if (step.op == OPCODE_RECORD) {
            size_t count = plan_type(plan, (uint32_t)step.args.at[0])->fields.len;
            if (index != count)
                return (struct slice_option){};
            struct bytecode_instruction tail = {};
            if (!open_colours_step(&init_steps, &next, &tail) || tail.op != OPCODE_RETURN)
                return (struct slice_option){};
            return word;
        }
        struct size_option inputs = core_eval_fixed_inputs(step.op);
        if (!inputs.some || inputs.value != 0)
            return (struct slice_option){};
        if ((uint64_t)index == field.args.at[0] && step.op == OPCODE_STR)
            word = (struct slice_option){true, plan_str(plan, (struct str_id){(uint32_t)step.args.at[0]})};
    }
}

static bool open_colours_seen_body(const struct open_colours_body_list *seen, struct open_colours_body body) {
    EACH (old, *seen)
        if (old->code.offset == body.code.offset && old->slot.some == body.slot.some
            && (!body.slot.some || old->slot.value == body.slot.value))
            return true;
    return false;
}

static bool open_colours_u32_listed(const struct u32_list *list, uint32_t value) {
    for (uint32_t i = 0; i < list->count; i++)
        if (list->at[i] == value)
            return true;
    return false;
}

static void open_colours_push_argument(void *context, struct plan_code code) {
    struct open_colours_body_list *bodies = context;
    PUSH(bodies, {code, {}});
}

// Whether the action at `action` writes the slot `slot`.
static bool open_colours_writes_slot(const struct plan *plan, const struct actions_row *action,
                                     uint32_t slot) {
    for (uint32_t i = action->writes.start; i < action->writes.start + action->writes.len; i++)
        if (plan_write(plan, i)->slot == slot)
            return true;
    return false;
}

// open_colours.rs:161-203
void open_colours_open_words(const struct plan *plan, struct bindings_row binding,
                             void (*word)(void *context, struct slice), void *context) {
    struct open_colours_body_list bodies = {};
    PUSH(&bodies, {binding.expr, {}});
    struct open_colours_body_list seen = {};
    while (bodies.count) {
        struct open_colours_body body = *POP(&bodies);
        if (open_colours_seen_body(&seen, body))
            continue;
        PUSH(&seen, body);
        struct u8_list code = plan_code_at(plan, body.code);
        struct bytes_reader reader = bytes_reader_new(code);
        struct opcode_u64_x3_pair step = {};
        struct trap error = {};
        while (steps_instruction(&reader, &step, &error)) {
            enum opcode op = step.first;
            if (!(op == OPCODE_STR || op == OPCODE_LOAD_SLOT || op == OPCODE_LOAD_DERIVE)
                || !open_colours_becomes(plan, code, bytes_reader_position(&reader), body.slot))
                continue;
            uint32_t id = (uint32_t)step.second.at[0];
            if (op == OPCODE_STR) {
                word(context, plan_str(plan, (struct str_id){id}));
            } else if (op == OPCODE_LOAD_DERIVE) {
                if (id < plan->derives.count)
                    PUSH(&bodies, {plan->derives.at[id].body, {}});
            } else {
                struct slice_option value = open_colours_initial_word(plan, body.code);
                if (value.some)
                    word(context, value.value);
                else if (id < plan->slots.count)
                    PUSH(&bodies, {plan->slots.at[id].init, {}});
                for (uint32_t at = 0; at < plan->actions.count; at++) {
                    const struct actions_row *action = &plan->actions.at[at];
                    if (!open_colours_writes_slot(plan, action, id))
                        continue;
                    PUSH(&bodies, {action->body, (struct u32_option){true, id}});
                    open_colours_action_arguments(plan, at, open_colours_push_argument, &bodies);
                }
            }
        }
    }
}

// open_colours.rs:207-239
static void open_colours_action_arguments(const struct plan *plan, uint32_t target,
                                          void (*visit)(void *context, struct plan_code), void *context) {
    struct u32_list actions = {};
    struct u32_list seen = {};
    PUSH(&actions, target);
    while (actions.count) {
        uint32_t action = *POP(&actions);
        if (open_colours_u32_listed(&seen, action))
            continue;
        PUSH(&seen, action);
        for (uint32_t h = 0; h < plan->handlers.count; h++) {
            const struct handlers_row *handler = &plan->handlers.at[h];
            if (handler->action != action)
                continue;
            for (uint32_t i = handler->args.start; i < handler->args.start + handler->args.len; i++)
                visit(context, plan_arg(plan, i)->expr);
        }
        for (uint32_t f = 0; f < plan->component_use_frames.count; f++) {
            const struct component_use_frames_row *frame = &plan->component_use_frames.at[f];
            uint32_t def = plan_component_use(plan, frame->use_id)->def;
            const struct component_def_frames_row *params = plan_def_frame(plan, def);
            if (!params)
                continue;
            uint32_t pairs = params->action_props.len < frame->action_args.len ? params->action_props.len
                                                                               : frame->action_args.len;
            for (uint32_t i = 0; i < pairs; i++) {
                const struct component_use_actions_row *supplied =
                    plan_component_use_action(plan, frame->action_args.start + i);
                if (supplied->target != action)
                    continue;
                PUSH(&actions, params->action_props.start + i);
                for (uint32_t k = supplied->curried.start;
                     k < supplied->curried.start + supplied->curried.len; k++)
                    visit(context, plan_arg(plan, k)->expr);
            }
        }
    }
}

// open_colours.rs:242-269
bool open_colours_becomes(const struct plan *plan, struct u8_list code, size_t at, struct u32_option slot) {
    // Later fields sit above this value until the record consumes them.
    size_t above = 0;
    while (at <= code.count) {
        struct bytes_reader reader = bytes_reader_at(code, at);
        struct opcode_u64_x3_pair step = {};
        struct trap error = {};
        if (!steps_instruction(&reader, &step, &error))
            return false;
        at = bytes_reader_position(&reader);
        enum opcode op = step.first;
        struct u64_x3 args = step.second;
        if (op == OPCODE_RETURN)
            return !slot.some && above == 0;
        if (op == OPCODE_BIND_LOCAL)
            return true;
        if (op == OPCODE_STORE_SLOT)
            return slot.some && (uint64_t)slot.value == args.at[0] && above == 0;
        if (op == OPCODE_DROP_LOCAL || op == OPCODE_SOME || op == OPCODE_JUMP_IF_NONE || op == OPCODE_FIELD)
            continue;
        if (op == OPCODE_JUMP && args.at[0] >= at) {
            at = args.at[0];
            continue;
        }
        if (op == OPCODE_RECORD) {
            size_t count = plan_type(plan, (uint32_t)args.at[0])->fields.len;
            above = above + 1 > count ? above + 1 - count : 0;
            continue;
        }
        struct size_option inputs = core_eval_fixed_inputs(op);
        if (!inputs.some || inputs.value > above)
            return false;
        above = above - inputs.value + 1;
    }
    return false;
}
