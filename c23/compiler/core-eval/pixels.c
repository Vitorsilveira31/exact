// engine/core-eval/src/pixels.rs
#include "core-eval.h"

static bool pixels_keep_x(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
static bool pixels_keep_y(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);

static bool pixels_is(const struct bytecode_instruction_list *body, size_t at, enum opcode op) {
    return body->at[at].op == op;
}

// A call of `to_string`, the numeral of a number's text.
static bool pixels_numeral(const struct bytecode_instruction_list *body, size_t at) {
    return pixels_is(body, at, OPCODE_CALL) && body->at[at].args.at[0] == STDLIB_TO_STRING;
}

// A string constant with the text `text`.
static bool pixels_writes(const struct plan *plan, const struct bytecode_instruction_list *body, size_t at,
                          const char *text) {
    return pixels_is(body, at, OPCODE_STR)
           && slice_is(plan_str(plan, (struct str_id){(uint32_t)body->at[at].args.at[0]}), text);
}

// pixels.rs:15-37
struct pixels_option pixels_new(const struct plan *plan, struct u8_list code,
                                struct core_eval_step_list steps) {
    struct bytecode_instruction_list body = {};
    struct bytecode_instruction_bytecode_decode_error_result_list rows = bytecode_instructions(code);
    EACH (row, rows) {
        if (!row->ok)
            return (struct pixels_option){};
        PUSH(&body, row->value);
    }
    if (body.count != steps.count || steps.count < 5)
        return (struct pixels_option){};
    size_t y = steps.count - 5;
    bool ends = pixels_numeral(&body, y) && pixels_is(&body, y + 1, OPCODE_CONCAT)
                && pixels_writes(plan, &body, y + 2, "px") && pixels_is(&body, y + 3, OPCODE_CONCAT);
    if (y < 2)
        return (struct pixels_option){};
    // The last `px ` before the `px` of the end, searched from the nearest step back.
    size_t x = 0;
    bool found = false;
    for (size_t at = y - 2; at-- > 0;) {
        if (pixels_numeral(&body, at) && pixels_writes(plan, &body, at + 1, "px ")
            && pixels_is(&body, at + 2, OPCODE_CONCAT)) {
            x = at;
            found = true;
            break;
        }
    }
    if (!ends || !found)
        return (struct pixels_option){};
    struct core_eval_step_list out = COPY(steps);
    out.at[x].run = pixels_keep_x;
    out.at[y].run = pixels_keep_y;
    return (struct pixels_option){true, {out}};
}

// pixels.rs:41-63
struct f64_x2_option pixels_run(const struct pixels *self, struct core_eval_scratch *scratch,
                                const struct plan *plan, struct core_eval_scope *scope) {
    struct fuel fuel = {};
    struct core_eval_frame frame = core_eval_frame_new(self->value, plan, scope, &fuel);
    frame.stack = TAKE(&scratch->stack);
    frame.locals = TAKE(&scratch->locals);
    struct plan_value y = {};
    struct trap error = {};
    bool y_ok = core_eval_execute(&frame, &y, &error);
    struct plan_value *popped = POP(&frame.stack);
    struct plan_value x = popped ? *popped : (struct plan_value){};
    bool has_x = popped != nullptr;
    frame.stack.count = 0;
    frame.locals.count = 0;
    scratch->stack = frame.stack;
    scratch->locals = frame.locals;
    if (has_x && x.kind == PLAN_VALUE_NUMBER && y_ok && y.kind == PLAN_VALUE_NUMBER)
        return (struct f64_x2_option){true, {{x.number, y.number}}};
    return (struct f64_x2_option){};
}

// pixels.rs:67-77
bool pixels_keep(struct core_eval_frame *f, const struct core_eval_step *s, size_t held, size_t skip,
                 struct trap *error) {
    size_t own = f->stack.count > f->stack_base ? f->stack.count - f->stack_base : 0;
    bool whole = own == held && f->callbacks.count == f->callback_base;
    struct plan_value *top = LAST(f->stack);
    // Both signs of zero are written `0`.
    if (!(whole && top && top->kind == PLAN_VALUE_NUMBER && fabs(top->number) <= (double)FLT_MAX)) {
        *error = core_eval_step_mismatch(s, OPCODE_CALL);
        return false;
    }
    top->number += 0.;
    f->next += skip;
    return true;
}

// pixels.rs:79-81
static bool pixels_keep_x(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return pixels_keep(f, s, 1, 2, error);
}

// pixels.rs:83-85
static bool pixels_keep_y(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return pixels_keep(f, s, 2, 3, error);
}
