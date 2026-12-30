// engine/core-plan/src/code/domain/keywords.rs
#include "../../core-plan.h"

// keywords.rs:4-12
bool keywords_escapes(struct u64_opcode_u64_triple_list steps, uint64_t end) {
    EACH (step, steps) {
        bool jump = step->second == OPCODE_JUMP || step->second == OPCODE_JUMP_IF_FALSE
                    || step->second == OPCODE_JUMP_IF_NONE || step->second == OPCODE_FILTER
                    || step->second == OPCODE_MAP;
        if (step->second == OPCODE_RETURN || (jump && step->third > end))
            return true;
    }
    return false;
}

// keywords.rs:15-25
// A jump past the match could supply an unlisted result.
struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option keywords_arms(
    struct u64_opcode_u64_triple_list steps, uint64_t ret) {
    if (steps.count < 8)
        return (
            struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option){};
    uint32_t tail = steps.count - 8;
    const struct u64_opcode_u64_triple *t = steps.at + tail;
    if (t[0].second != OPCODE_JUMP_IF_NONE || t[1].second != OPCODE_UNWRAP || t[2].second != OPCODE_BIND_LOCAL
        || t[4].second != OPCODE_DROP_LOCAL || t[5].second != OPCODE_JUMP || t[6].second != OPCODE_POP)
        return (
            struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option){};
    uint64_t decision = t[0].first, other = t[0].third, end = t[5].third, none = t[6].first;
    struct u64_opcode_u64_triple_list guard = SUBLIST(steps, 0, tail);
    if (other != none || end != ret || keywords_escapes(guard, decision))
        return (
            struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option){};
    return (struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option){
        true, {guard, t[3], t[7]}};
}

// keywords.rs:27-36
struct u64_opcode_u64_triple_list_plan_value_x2_pair_option keywords_matched(
    const struct plan *p, struct u64_opcode_u64_triple_list steps, uint64_t ret) {
    struct u64_opcode_u64_triple_list_u64_opcode_u64_triple_u64_opcode_u64_triple_triple_option found =
        keywords_arms(steps, ret);
    if (!found.some)
        return (struct u64_opcode_u64_triple_list_plan_value_x2_pair_option){};
    auto arms = found.value;
    if (arms.second.second != OPCODE_STR || arms.third.second != OPCODE_STR)
        return (struct u64_opcode_u64_triple_list_plan_value_x2_pair_option){};
    struct plan_value_option yes = domain_literal(p, OPCODE_STR, arms.second.third);
    if (!yes.some)
        return (struct u64_opcode_u64_triple_list_plan_value_x2_pair_option){};
    struct plan_value_option no = domain_literal(p, OPCODE_STR, arms.third.third);
    if (!no.some)
        return (struct u64_opcode_u64_triple_list_plan_value_x2_pair_option){};
    return (struct u64_opcode_u64_triple_list_plan_value_x2_pair_option){
        true, {arms.first, {{yes.value, no.value}}}};
}

// keywords.rs:38-58
bool keywords_stores(const struct plan *p, struct bindings_row b, uint32_t slot, struct u8_list code,
                     bool (*add)(void *context, struct plan_value), void *context) {
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(code);
    if (!decoded.some)
        return false;
    struct u64_opcode_u64_triple_list steps = decoded.value.first;
    struct plan_value_list values = {};
    // A jump past an earlier assignment could enter this store with an unknown value.
    uint32_t start = 0;
    for (uint32_t i = 0; i < steps.count; i++) {
        if (steps.at[i].second != OPCODE_STORE_SLOT)
            continue;
        struct u64_opcode_u64_triple_list rhs = SUBLIST(steps, start, i);
        const struct u64_opcode_u64_triple *store = &steps.at[i];
        start = i + 1;
        if (store->third == slot) {
            struct u64_size_pair_set seen = {};
            if (!domain_branch(0, p, b, rhs, store->first, &values, &seen, 0))
                return false;
        } else if (keywords_escapes(rhs, store->first)) {
            return false;
        }
    }
    EACH (value, values)
        if (!add(context, *value))
            return false;
    return true;
}
