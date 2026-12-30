// plan/analysis/src/page.rs
#include "plan-analysis.h"

// The first instruction of a test, and what the test answers on the host.
struct page_answer {
    bool some;
    size_t start;
    bool value;
};

// The field that `name` reads from the `exactPage` resource that `page` loads.
static struct slice_option page_field_name(const struct plan *plan, const struct bytecode_instruction *page,
                                           const struct bytecode_instruction *name) {
    if (page->op != OPCODE_LOAD_RESOURCE || name->op != OPCODE_FIELD)
        return (struct slice_option){};
    const struct resources_row *row = &plan->resources.at[page->args.at[0]];
    if (!slice_equal(plan_str(plan, row->source), PAGE_SOURCE))
        return (struct slice_option){};
    const struct types_row *type = plan_type(plan, row->ty);
    if (name->args.at[0] >= type->fields.len)
        return (struct slice_option){};
    uint32_t id = type->fields.start + (uint32_t)name->args.at[0];
    return (struct slice_option){true, plan_str(plan, plan_field(plan, id)->name)};
}

// Whether the field that `name` reads from `page` is one the host does not have.
static bool page_never(const struct plan *plan, struct slice host, const struct bytecode_instruction *page,
                       const struct bytecode_instruction *name) {
    struct slice_option field = page_field_name(plan, page, name);
    if (!field.some)
        return false;
    if (slice_is(field.value, "canSharePictures"))
        return !slice_in(host, "ios", "macos");
    if (slice_is(field.value, "canShareFiles"))
        return !slice_is(host, "web");
    return false;
}

// The first instruction of the test, and what it answers on `host`.
static struct page_answer page_test_answer(const struct plan *plan, struct slice host,
                                           const struct bytecode_instruction *test, size_t count) {
    if (count >= 2 && page_never(plan, host, &test[count - 2], &test[count - 1]))
        return (struct page_answer){true, test[count - 2].pc, false};
    if (count >= 3 && test[count - 1].op == OPCODE_NOT
        && page_never(plan, host, &test[count - 3], &test[count - 2]))
        return (struct page_answer){true, test[count - 3].pc, true};
    if (count >= 4 && (test[count - 1].op == OPCODE_EQ || test[count - 1].op == OPCODE_NE)) {
        const struct bytecode_instruction *a = &test[count - 4], *b = &test[count - 3];
        const struct bytecode_instruction *c = &test[count - 2], *same = &test[count - 1];
        const struct bytecode_instruction *named = a->op == OPCODE_STR ? a : c;
        const struct bytecode_instruction *page = a->op == OPCODE_STR ? b : a;
        const struct bytecode_instruction *name = a->op == OPCODE_STR ? c : b;
        bool here = named->op == OPCODE_STR
                    && slice_equal(plan_str(plan, (struct str_id){(uint32_t)named->args.at[0]}), host);
        struct slice_option field = page_field_name(plan, page, name);
        if (named->op == OPCODE_STR && field.some && slice_is(field.value, "platform"))
            return (struct page_answer){true, a->pc, here == (same->op == OPCODE_EQ)};
    }
    return (struct page_answer){};
}

// page.rs:7-72
bool page_skips_command(const struct plan *plan, struct bytecode_instruction_list ops, size_t at,
                        struct slice host) {
    const struct bytecode_instruction *op = &ops.at[at];
    bool skipped = false;
    if (op->op == OPCODE_COMMAND) {
        struct slice name = plan_str(plan, (struct str_id){(uint32_t)op->args.at[0]});
        skipped = slice_is(name, "share") || slice_list_has(SOUND_COMMANDS, name);
    } else if (op->op == OPCODE_SEND) {
        skipped = slice_equal(plan_str(plan, (struct str_id){(uint32_t)op->args.at[1]}), SHARE_SEND);
    }
    if (!skipped)
        return false;
    uint64_t pc = op->pc;
    for (size_t test = 0; test < at; test++) {
        const struct bytecode_instruction *branch = &ops.at[test];
        if (branch->op != OPCODE_JUMP_IF_FALSE)
            continue;
        struct page_answer answer = page_test_answer(plan, host, ops.at, test);
        if (!answer.some)
            continue;
        // A jump into the test brings the value of another expression, as in `a ? b : test`.
        bool joined = false;
        for (size_t i = 0; i < test; i++) {
            const struct bytecode_instruction *jump = &ops.at[i];
            bool is_jump = jump->op == OPCODE_JUMP || jump->op == OPCODE_JUMP_IF_FALSE
                           || jump->op == OPCODE_JUMP_IF_NONE;
            joined |= is_jump && jump->args.at[0] >= answer.start + 1 && jump->args.at[0] <= branch->pc;
        }
        if (joined)
            continue;
        uint64_t otherwise = branch->args.at[0];
        bool hit;
        if (answer.value) {
            hit = false;
            for (size_t i = 0; i + 1 < at && !hit; i++)
                hit =
                    ops.at[i].op == OPCODE_JUMP && ops.at[i + 1].pc == otherwise && pc < ops.at[i].args.at[0];
        } else {
            hit = pc < otherwise;
        }
        if (hit)
            return true;
    }
    return false;
}
