// engine/core-eval/src/callback.rs
#include "core-eval.h"

// The keys of a membership test, in a sorted set. Only equality is used, so the order is any order.
static int callback_key_order(const void *a, const void *b) {
    return callback_key_compare(a, b);
}
SET(callback_seen, struct callback_key, callback_key_order);

// The resume functions that a callback stores: a map and a filter, each with its own flag.
static bool callback_resume_map(struct core_eval_frame *f, size_t pc, struct trap *error) {
    return callback_resume(false, f, pc, error);
}
static bool callback_resume_filter(struct core_eval_frame *f, size_t pc, struct trap *error) {
    return callback_resume(true, f, pc, error);
}

// callback.rs:20-24
bool callback_bind(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value value;
    TRY(core_eval_frame_pop(f, s->pc, &value, error));
    PUSH(&f->locals, value);
    return true;
}

// callback.rs:25-33
bool callback_local(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint16_t i = (uint16_t)s->operand;
    size_t at = f->locals_base + i;
    if (at >= f->locals.count) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {s->pc, i}};
        return false;
    }
    PUSH(&f->stack, plan_value_clone(&f->locals.at[at]));
    return true;
}

// callback.rs:34-45
bool callback_drop_local(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    const struct callback_callback *active = core_eval_frame_active_callback(f);
    if (active && f->locals.count <= active->locals + 2) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    if (f->locals.count <= f->locals_base) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {s->pc}};
        return false;
    }
    f->locals.count--;
    return true;
}

// callback.rs:46-48
bool callback_map(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return callback_enter(false, f, s, error);
}

// callback.rs:50-52
bool callback_filter(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return callback_enter(true, f, s, error);
}

// callback.rs:54-60
bool callback_step(size_t *steps, size_t pc, struct trap *error) {
    *steps += 1;
    if (*steps > MAX_LISTS) {
        *error = (struct trap){.kind = TRAP_ITERATION_LIMIT, .iteration_limit = {pc}};
        return false;
    }
    return true;
}

// callback.rs:70-76
// SameValueZero merges both signs of zero and all NaN payloads.
struct callback_key_option callback_key(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return (struct callback_key_option){
            true,
            {.kind = CALLBACK_KEY_NUMBER,
             .number = value->number == 0 ? 0 : action_held_bits(value->number)}};
    case PLAN_VALUE_BOOL:
        return (struct callback_key_option){true, {.kind = CALLBACK_KEY_BOOL, .bool_ = value->bool_}};
    default: {
        struct slice_option text = plan_value_as_str(value);
        if (!text.some)
            return (struct callback_key_option){};
        return (struct callback_key_option){true, {.kind = CALLBACK_KEY_TEXT, .text = text.value}};
    }
    }
}

// callback.rs:78-132
bool callback_membership_count(struct core_eval_frame *f, const struct core_eval_step *s,
                               struct trap *error) {
    size_t end = s->operand;
    if (end < f->next || end > f->steps.count || end - f->next != 3) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    const struct core_eval_step *load = &f->steps.at[f->next];
    const struct core_eval_step *local = load + 1;
    const struct core_eval_step *includes = load + 2;
    // The local can be the index or a capture, and includes can search text.
    // A length outside the enclosing callback counts its caller's result.
    bool list_slot = load->operand < f->plan->slots.count
                     && plan_type(f->plan, f->plan->slots.at[load->operand].ty)->kind == TYPE_KIND_LIST;
    const struct plan_value *top = LAST(f->stack);
    if (!list_slot || end >= f->callback_end || f->locals_base + local->operand != f->locals.count
        || !(top && top->kind == PLAN_VALUE_LIST && top->list.count))
        return callback_filter(f, s, error);

    struct plan_value popped;
    TRY(core_eval_frame_pop(f, s->pc, &popped, error));
    if (popped.kind != PLAN_VALUE_LIST) {
        *error = core_eval_step_mismatch(s, OPCODE_FILTER);
        return false;
    }
    struct plan_value_list items = popped.list;
    TRY(op_load_slot(f, load, error));
    TRY(core_eval_frame_pop(f, load->pc, &popped, error));
    if (popped.kind != PLAN_VALUE_LIST) {
        *error = core_eval_step_mismatch(includes, OPCODE_CALL);
        return false;
    }
    struct plan_value_list selection = popped.list;

    size_t remaining = 0;
    struct callback_seen seen = {};
    size_t count = 0;
    struct bounds_size size = bounds_size_container();
    EACH (item, items) {
        TRY(callback_step(&f->fuel->lists, s->pc, error));
        struct callback_key_option id_option = callback_key(item);
        if (!id_option.some)
            continue;
        struct callback_key id = id_option.value;
        // Extend the index only on a miss. A match near the front must still succeed when scanning
        // the whole selection would trap.
        bool found = callback_seen_has(seen, id);
        while (!found) {
            if (remaining >= selection.count)
                break;
            const struct plan_value *candidate = &selection.at[remaining++];
            TRY(callback_step(&f->fuel->lists, includes->pc, error));
            struct callback_key_option candidate_key = callback_key(candidate);
            if (candidate_key.some) {
                found = callback_key_equal(&candidate_key.value, &id);
                callback_seen_add(&seen, candidate_key.value);
            }
        }
        if (found) {
            TRY(bounds_size_add_value(&size, item, s->pc, error));
            count++;
        }
    }
    f->next = end + 1;
    struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = (double)count};
    PUSH(&f->stack, number);
    return true;
}

// callback.rs:134-179
bool callback_enter(bool filter, struct core_eval_frame *f, const struct core_eval_step *s,
                    struct trap *error) {
    size_t end = s->operand;
    const struct callback_callback *active = core_eval_frame_active_callback(f);
    if (end < f->next || (active && end > active->end)) {
        *error = (struct trap){.kind = TRAP_BAD_JUMP, .bad_jump = {s->pc, core_eval_frame_wire(f, end)}};
        return false;
    }
    struct plan_value value;
    TRY(core_eval_frame_pop(f, s->pc, &value, error));
    if (value.kind != PLAN_VALUE_LIST) {
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH,
                               .type_mismatch = {s->pc, filter ? OPCODE_FILTER : OPCODE_MAP}};
        return false;
    }
    if (!value.list.count) {
        f->next = end;
        PUSH(&f->stack, value);
        return true;
    }
    TRY(callback_step(&f->fuel->lists, s->pc, error));
    size_t locals_base = f->locals.count;
    struct plan_value first = plan_value_clone(&value.list.at[0]);
    PUSH(&f->locals, first);
    struct plan_value zero = {.kind = PLAN_VALUE_NUMBER, .number = 0.0};
    PUSH(&f->locals, zero);
    struct callback_callback callback = {
        .start = f->next,
        .end = end,
        .locals = locals_base,
        .resume = filter ? callback_resume_filter : callback_resume_map,
        .caller_stack_base = f->stack_base,
        .pc = s->pc,
        .items = value,
        .size = bounds_size_container(),
        .index = 0,
        .all_kept = filter,
    };
    f->stack_base = f->stack.count;
    f->callback_end = end;
    PUSH(&f->callbacks, callback);
    return true;
}

// callback.rs:180-234
bool callback_resume(bool filter, struct core_eval_frame *f, size_t pc, struct trap *error) {
    struct callback_callback *c = LAST(f->callbacks);
    if (!c)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    if (f->stack.count != f->stack_base + 1 || f->locals.count != c->locals + 2) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    struct plan_value value = *POP(&f->stack);
    if (c->items.kind != PLAN_VALUE_LIST)
        UNREACHABLE("entered unreachable code");
    struct plan_value_list items = c->items.list;
    if (filter) {
        if (value.kind == PLAN_VALUE_BOOL && value.bool_) {
            struct bounds_size item_size;
            TRY(bounds_size(&items.at[c->index], c->pc, &item_size, error));
            TRY(bounds_size_add(&c->size, item_size, c->pc, error));
            if (!c->all_kept) {
                struct plan_value unit = {.kind = PLAN_VALUE_UNIT};
                PUSH(&c->out, REPLACE(&f->locals.at[c->locals], unit));
            }
        } else if (value.kind == PLAN_VALUE_BOOL) {
            bool was_all = c->all_kept;
            c->all_kept = false;
            if (was_all)
                for (size_t i = 0; i < c->index; i++)
                    PUSH(&c->out, plan_value_clone(&items.at[i]));
        } else {
            *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {c->pc, OPCODE_FILTER}};
            return false;
        }
    } else {
        struct bounds_size item_size;
        TRY(bounds_size(&value, c->pc, &item_size, error));
        TRY(bounds_size_add(&c->size, item_size, c->pc, error));
        PUSH(&c->out, value);
    }
    c->index++;
    if (c->index < items.count) {
        TRY(callback_step(&f->fuel->lists, c->pc, error));
        size_t i = c->index;
        f->locals.at[c->locals] = plan_value_clone(&items.at[i]);
        f->locals.at[c->locals + 1] = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)i};
        f->next = c->start;
        return true;
    }
    if (f->locals.count > c->locals)
        f->locals.count = (uint32_t)c->locals;
    bool kept_all = filter && c->all_kept;
    struct callback_callback done = *POP(&f->callbacks);
    f->stack_base = done.caller_stack_base;
    const struct callback_callback *outer = core_eval_frame_active_callback(f);
    f->callback_end = outer ? outer->end : SIZE_MAX;
    struct plan_value result =
        kept_all ? done.items : (struct plan_value){.kind = PLAN_VALUE_LIST, .list = done.out};
    PUSH(&f->stack, result);
    return true;
}
