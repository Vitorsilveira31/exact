// plan/src/answers.rs
#include "plan.h"

static bool plan_answers_calls(const struct plan *self, size_t index);
static bool plan_arguments_meet(const struct plan *self, const struct resources_row *a,
                                const struct resources_row *b);

// answers.rs:15-31
struct size_list plan_answer_peers(const struct plan *self, size_t index) {
    struct size_list out = {};
    const struct resources_row *row = &self->resources.at[index];
    bool shares = plan_answers_calls(self, index);
    if (!shares)
        return out;
    for (size_t i = 0; i < self->resources.count; i++) {
        const struct resources_row *other = &self->resources.at[i];
        if (i != index && other->source.value == row->source.value
            && slice_option_equal(plan_instance(self, other), plan_instance(self, row))
            && u32_option_equal(plan_answer_type(self, other), plan_answer_type(self, row))
            && plan_answers_calls(self, i) && plan_arguments_meet(self, row, other))
            PUSH(&out, i);
    }
    return out;
}

// answers.rs:35-42
// Whether the resource asks a function once for each list of arguments. Samples, streams and page
// chains do not.
static bool plan_answers_calls(const struct plan *self, size_t index) {
    const struct resources_row *row = &self->resources.at[index];
    struct slice source = plan_str(self, row->source);
    if (row->args.len == 0 || sources_host_owned_source(source))
        return false;
    const struct modules_row *module = plan_module_named(self, source);
    if (module && module->live)
        return false;
    return plan_pagination(self, (uint32_t)index) == nullptr;
}

// answers.rs:45-51
// Two arguments written as different literals never have one value.
static bool plan_arguments_meet(const struct plan *self, const struct resources_row *a,
                                const struct resources_row *b) {
    if (a->args.len != b->args.len)
        return false;
    for (uint32_t i = 0; i < a->args.len; i++) {
        struct u8_list left = plan_code_at(self, plan_arg(self, a->args.start + i)->expr);
        struct u8_list right = plan_code_at(self, plan_arg(self, b->args.start + i)->expr);
        if (!u8_list_equal(left, right) && unsettled_is_own_literal(left) && unsettled_is_own_literal(right))
            return false;
    }
    return true;
}

// answers.rs:53-59
struct u32_option plan_answer_type(const struct plan *self, const struct resources_row *row) {
    if (row->each.len == 0)
        return (struct u32_option){true, row->ty};
    return plan_type(self, row->ty)->elem;
}

// answers.rs:62-64
struct slice_option plan_instance(const struct plan *self, const struct resources_row *row) {
    struct slice after;
    if (!slice_split_once(plan_str(self, row->name), TEXT("#"), nullptr, &after))
        return (struct slice_option){};
    return (struct slice_option){true, after};
}
