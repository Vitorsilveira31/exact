// plan/src/schema.rs
#include "plan.h"

// Whether every edge of type `i` (its element and its fields) points to an earlier type.
static bool type_edges_precede(const struct plan *self, uint32_t i) {
    const struct types_row *row = &self->types.at[i];
    if (row->elem.some && row->elem.value >= i)
        return false;
    for (uint32_t k = 0; k < row->fields.len; k++)
        if (plan_field(self, row->fields.start + k)->ty >= i)
            return false;
    return true;
}

// schema.rs:21-68
bool plan_validate_acyclic_types(const struct plan *self, struct plan_error *error) {
    // When every edge points backwards, wire order already proves acyclicity.
    bool backwards = true;
    for (uint32_t i = 0; i < self->types.count && backwards; i++)
        backwards = type_edges_precede(self, i);
    if (backwards)
        return true;
    // 0 unvisited, 1 on the path, 2 done; an explicit stack of (type, next edge).
    uint8_t *state = allocate(self->types.count);
    struct size_size_pair_list stack = {};
    for (uint32_t start = 0; start < self->types.count; start++) {
        if (state[start] != 0)
            continue;
        PUSH(&stack, {start, 0});
        state[start] = 1;
        while (stack.count) {
            size_t top = stack.count - 1;
            uint32_t ty = stack.at[top].first;
            size_t edge = stack.at[top].second;
            const struct types_row *row = &self->types.at[ty];
            size_t edges = (row->elem.some ? 1 : 0) + row->fields.len;
            if (edge == edges) {
                state[ty] = 2;
                POP(&stack);
                continue;
            }
            size_t elem_edge = row->elem.some ? 1 : 0;
            uint32_t next = row->elem.some && edge == 0
                                ? row->elem.value
                                : plan_field(self, row->fields.start + edge - elem_edge)->ty;
            stack.at[top].second++;
            if (state[next] == 0) {
                state[next] = 1;
                PUSH(&stack, {next, 0});
            } else if (state[next] == 1) {
                *error = (struct plan_error){.kind = PLAN_ERROR_TYPE_CYCLE, .type_cycle = {next}};
                return false;
            }
        }
    }
    return true;
}
