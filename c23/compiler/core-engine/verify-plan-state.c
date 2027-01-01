// engine/core-plan/src/state/hooks.rs:1050-1136
#include "verify-plan-state.h"

static void verify_plan_state_u32(struct builder *out, uint32_t value) {
    for (uint32_t i = 0; i < 4; i++)
        put_byte(out, (char)(value >> (8 * i)));
}

static void verify_plan_state_u64(struct builder *out, uint64_t value) {
    for (uint32_t i = 0; i < 8; i++)
        put_byte(out, (char)(value >> (8 * i)));
}

static void verify_plan_state_blob(struct builder *out, struct u8_list bytes) {
    verify_plan_state_u64(out, bytes.count);
    for (uint32_t i = 0; i < bytes.count; i++)
        put_byte(out, (char)bytes.at[i]);
}

static bool verify_plan_state_fail(struct slice *error, const char *message) {
    if (error)
        *error = (struct slice){message, (uint32_t)strlen(message)};
    return false;
}

bool verify_plan_state_prefix(const struct core_engine_core_engine *engine, struct builder *out,
                              struct slice *error) {
    if (!engine || !out)
        return verify_plan_state_fail(error, "missing engine or output");
    if (!engine->plan)
        return verify_plan_state_fail(error, "engine has no plan");
    if (!engine->session.some) {
        union {
            double number;
            uint64_t bits;
        } now = {.number = 0.0};
        verify_plan_state_u64(out, now.bits);
        put_byte(out, 0);
        return true;
    }

    const struct state_session *session = &engine->session.value;
    struct state_state *state = mounted_state_as_ref(&session->state);
    if (!state)
        return verify_plan_state_fail(error, "engine session has no mounted state");
    const struct plan *plan = engine->plan;
    union {
        double number;
        uint64_t bits;
    } settled = {.number = state->settled_ms};
    union {
        double number;
        uint64_t bits;
    } now = {.number = session->now_ms};

    put(out, TEXT("EXC1"));
    verify_plan_state_u64(out, now.bits);
    put_byte(out, 1);
    verify_plan_state_u64(out, settled.bits);
    verify_plan_state_u64(out, plan->slots.count);
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        if (plan->router.some && plan->router.value == i)
            continue;
        struct u8_list bytes = plan_value_to_bytes(&state->graph.slots.at[i].value);
        verify_plan_state_u32(out, i);
        verify_plan_state_blob(out, bytes);
    }

    return true;
}

bool verify_plan_state_data(const struct core_engine_core_engine *engine, struct builder *out,
                            struct slice *error) {
    if (!engine || !out)
        return verify_plan_state_fail(error, "missing engine or output");
    if (!engine->session.some)
        return true;
    const struct state_session *session = &engine->session.value;
    struct state_state *state = mounted_state_as_ref(&session->state);
    if (!state)
        return verify_plan_state_fail(error, "engine session has no mounted state");
    struct book *data = state_session_data((struct state_session *)session);
    put_byte(out, data != nullptr);
    if (!data)
        return true;
    const struct plan *plan = engine->plan;
    verify_plan_state_u64(out, plan->resources.count);
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct plan_value *cell = state_state_resource_cell(state, i);
        if (!cell)
            return verify_plan_state_fail(error, "resource has no state cell");
        if (!plan_pagination(plan, i))
            verify_plan_state_blob(out, plan_value_to_bytes(cell));
        for (uint32_t part = RESOURCE_PART_PENDING; part <= RESOURCE_PART_CURRENT; part++) {
            size_t slot = data->cell(data->self, i, (enum resource_part)part);
            if (slot >= state->graph.slots.count)
                return verify_plan_state_fail(error, "resource status slot is out of range");
            put_byte(out, state->graph.slots.at[slot].value.kind == PLAN_VALUE_BOOL
                              && state->graph.slots.at[slot].value.bool_
                          ? 1
                          : 0);
        }
    }

    verify_plan_state_u64(out, plan->mutations.count);
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        size_t base = state->mutation_start + i * 2;
        if (base + 1 >= state->graph.slots.count)
            return verify_plan_state_fail(error, "mutation state slots are out of range");
        const struct plan_value *running = &state->graph.slots.at[base].value;
        const struct plan_value *result = &state->graph.slots.at[base + 1].value;
        put_byte(out, running->kind == PLAN_VALUE_BOOL && running->bool_ ? 1 : 0);
        put_byte(out, result->kind == PLAN_VALUE_OPTION && result->option ? 1 : 0);
    }

    struct u8_list ticket_bytes = {};
    if (data->canonical_encode)
        data->canonical_encode(data->self, false, &ticket_bytes);
    for (uint32_t i = 0; i < ticket_bytes.count; i++)
        put_byte(out, (char)ticket_bytes.at[i]);
    return true;
}
