// session/verify/src/lib.rs and walk.rs: symmetry inputs.
#include "symmetry_inputs.h"

static bool symmetry_input_contains(struct slice text, const char *needle) {
    uint32_t length = 0;
    while (needle[length])
        length++;
    return slice_contains(text, (struct slice){needle, length});
}

static bool symmetry_input_id_entity(const struct type_expr *type, struct slice *entity) {
    if (type->kind == TYPE_EXPR_ID) {
        *entity = type->id.entity;
        return true;
    }
    if (type->kind == TYPE_EXPR_OPTION && type->option.item)
        return symmetry_input_id_entity(type->option.item, entity);
    return false;
}

static void symmetry_input_id_slot(struct verify_symmetry_id_slot_list *slots,
                                   struct slice name, struct slice entity) {
    EACH (item, *slots)
        if (slice_equal(item->slot, name)) {
            item->entity = entity;
            return;
        }
    PUSH(slots, ((struct verify_symmetry_id_slot){name, entity}));
}

static bool symmetry_input_has_id_slot(const struct verify_symmetry_inputs *inputs,
                                       struct slice name, struct slice *entity) {
    EACH (item, inputs->id_slots)
        if (slice_equal(item->slot, name)) {
            *entity = item->entity;
            return true;
        }
    return false;
}

static struct slice symmetry_input_short_slot(struct slice name) {
    uint32_t last_dot = NONE;
    for (uint32_t i = 0; i < name.length; i++)
        if (name.at[i] == '.')
            last_dot = i;
    return last_dot == NONE ? name : slice_range(name, last_dot + 1, name.length);
}

struct verify_symmetry_inputs verify_symmetry_inputs_make(const struct ast_file *file,
                                                          const struct plan *plan) {
    bool reaches_store_collection = false;
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        reaches_store_collection |= symmetry_input_contains(name, "collection")
                                    || symmetry_input_contains(name, "Collection");
    }
    bool world_equivariant = !queries_has_app_sources(plan);
    struct verify_symmetry_inputs inputs = {
        .report = verify_symmetry_analyze_file(file, world_equivariant,
                                               reaches_store_collection),
    };
    EACH (component, file->components)
        EACH (state, component->states)
            if (state->expr.kind == EXPR_TYPED) {
                struct slice entity = {};
                if (symmetry_input_id_entity(&state->expr.typed.type, &entity))
                    symmetry_input_id_slot(&inputs.id_slots, state->name, entity);
            }
    return inputs;
}

bool verify_symmetry_observed_write_value(const struct verify_symmetry_inputs *inputs,
                                          struct verify_symmetry_observed_write write,
                                          struct verify_orbit_value *out) {
    struct slice entity = {};
    struct slice short_name = symmetry_input_short_slot(write.slot);
    bool is_id = symmetry_input_has_id_slot(inputs, short_name, &entity)
                 || symmetry_input_has_id_slot(inputs, write.slot, &entity);
    if (is_id) {
        *out = (struct verify_orbit_value){
            .kind = VERIFY_ORBIT_ID, .entity = entity, .spelling = write.value};
    } else {
        *out = (struct verify_orbit_value){
            .kind = VERIFY_ORBIT_PLAIN,
            .plain = {.kind = PLAN_VALUE_STR, .str = write.value},
        };
    }
    return true;
}

static int symmetry_input_write_order(const void *left, const void *right) {
    const struct verify_symmetry_observed_write *a = left, *b = right;
    return slice_order(&a->slot, &b->slot);
}

struct verify_orbit_state verify_symmetry_orbit_state_from_writes(
    const struct verify_symmetry_inputs *inputs,
    struct verify_symmetry_observed_write_list writes) {
    struct verify_symmetry_observed_write *ordered =
        allocate(writes.count * sizeof *ordered);
    if (writes.count)
        memcpy(ordered, writes.at, writes.count * sizeof *ordered);
    for (uint32_t i = 1; i < writes.count; i++) {
        struct verify_symmetry_observed_write item = ordered[i];
        uint32_t j = i;
        while (j && symmetry_input_write_order(&ordered[j - 1], &item) > 0) {
            ordered[j] = ordered[j - 1];
            j--;
        }
        ordered[j] = item;
    }
    struct verify_orbit_value *slots = allocate(writes.count * sizeof *slots);
    for (uint32_t i = 0; i < writes.count; i++)
        verify_symmetry_observed_write_value(inputs, ordered[i], &slots[i]);
    return (struct verify_orbit_state){
        .slots = {.at = slots, .count = writes.count},
        .url_params = {},
        .requests = {},
        .world_events = {},
    };
}
