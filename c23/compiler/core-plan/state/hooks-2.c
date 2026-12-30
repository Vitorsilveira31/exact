// engine/core-plan/src/state/hooks.rs
#include "../core-plan.h"

// hooks.rs:22-37
struct u32_slot_id_pair_list hooks_preorder(const struct reader_projection *reader,
                                            struct slot_id_list roots) {
    struct u32_slot_id_pair_list out = {};
    struct u32_slot_id_pair_list stack = {};
    for (uint32_t i = roots.count; i > 0; i--)
        PUSH(&stack, ((struct u32_slot_id_pair){0, roots.at[i - 1]}));
    while (stack.count) {
        struct u32_slot_id_pair top = *POP(&stack);
        uint32_t depth = top.first;
        struct slot_id slot = top.second;
        struct child_order order = reader_projection_child_order(reader, slot);
        for (uint32_t i = child_order_len(&order); i > 0; i--) {
            struct slot_id_option child = child_order_get(&order, i - 1);
            if (child.some)
                PUSH(&stack, ((struct u32_slot_id_pair){depth + 1, child.value}));
        }
        PUSH(&out, ((struct u32_slot_id_pair){depth, slot}));
    }
    return out;
}

// hooks.rs:55-57
struct root_settings *boot_admitted_root_settings(const struct boot_admitted *self) {
    return self->settings;
}

// hooks.rs:478-492
struct u32_instances_context_plan_value_ref_pair_option state_session_mounted_context(
    struct state_session *self, struct slot_id slot) {
    const struct u32_instances_context_plan_value_pair *occurrence = state_session_occurrence(self, slot);
    uint32_t id = 0;
    const struct instances_context_plan_value *ctx = nullptr;
    if (occurrence) {
        id = occurrence->first;
        ctx = &occurrence->second;
    } else {
        struct u32_option node = mounted_sites_node(&self->mounted, slot);
        if (!node.some)
            node = core_session_declaration(&self->core, slot);
        if (!node.some)
            return (struct u32_instances_context_plan_value_ref_pair_option){};
        id = node.value;
    }
    if (id == VIEW)
        return (struct u32_instances_context_plan_value_ref_pair_option){};
    return (struct u32_instances_context_plan_value_ref_pair_option){true, {id, ctx}};
}

// hooks.rs:494-510
struct plan_value_option state_session_evaluate_mounted(struct state_session *self,
                                                        const struct instances_context_plan_value *ctx,
                                                        struct plan_code expr) {
    const struct plan *p = self->plan;
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return computed_scalar_value(p, expr);
    struct core_eval_step_list steps = {};
    struct slice error = {};
    if (!steps_lower(plan_code_at(p, expr), &steps, &error))
        return (struct plan_value_option){};
    struct image image = image_new(0, state, (struct size_plan_value_map){});
    if (ctx)
        image.context = instances_context_plan_value_clone(ctx);
    struct core_eval_scope scope = image_as_core_eval_scope(0, &image);
    struct plan_value out = {};
    struct trap trap = {};
    if (!core_eval_run(steps, p, &scope, &out, &trap))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, out};
}

// hooks.rs:523-555
struct slot_id_slice_slice_list_plan_value_list_tuple_list state_session_evaluate_canvas_surfaces(
    struct state_session *self, struct slot_id_list roots, struct slice_set drawers) {
    struct slot_id_slice_slice_list_plan_value_list_tuple_list out = {};
    const struct plan *p = self->plan;
    if (!p->surfaces.count || !drawers.count)
        return out;
    struct reader_projection reader = core_session_reader(&self->core);
    struct u32_slot_id_pair_list order = hooks_preorder(&reader, roots);
    EACH (entry, order) {
        struct u32_instances_context_plan_value_ref_pair_option mounted =
            state_session_mounted_context(self, entry->second);
        if (!mounted.some)
            continue;
        struct nodes_row row = plan_node(p, mounted.value.first);
        if (row.node_type != GENERATED_NODE_TYPE_CANVAS || !row.surface.some)
            continue;
        const struct surfaces_row *surface = plan_surface(p, row.surface.value);
        struct slice name = plan_str(p, surface->name);
        if (!slice_set_has(drawers, name))
            continue;
        struct slice_list names = {};
        struct plan_value_list values = {};
        bool complete = true;
        struct u32_list args = surface_args_range_iter(surface->args);
        EACH (arg_id, args) {
            const struct surface_args_row *arg = plan_surface_arg(p, *arg_id);
            PUSH(&names, plan_str(p, arg->name));
            struct plan_value_option value =
                state_session_evaluate_mounted(self, mounted.value.second, arg->expr);
            if (!value.some) {
                complete = false;
                break;
            }
            PUSH(&values, value.value);
        }
        if (complete)
            PUSH(&out, ((struct slot_id_slice_slice_list_plan_value_list_tuple){entry->second, name, names,
                                                                                values}));
    }
    return out;
}
