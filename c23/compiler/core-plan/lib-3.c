// engine/core-plan/src/lib.rs
#include "core-plan.h"

// lib.rs:675-677
bool core_plan_field_decorations(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_DECORATIONS);
}

// Whether a text or a field supplies faces for its atoms, which need a reader on the host.
// lib.rs:680-682
bool core_plan_atom_faces(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_ATOM_FACES);
}

// Whether a press on a pill runs an action.
// lib.rs:685-691
bool core_plan_atom_press(const struct plan *plan) {
    if (!core_plan_atom_faces(plan))
        return false;
    EACH (h, plan->handlers)
        if (h->event == EVENT_KIND_ATOMPRESS)
            return true;
    return false;
}

// Whether a field supplies them, which draws and edits its atoms as pills.
// lib.rs:694-699
bool core_plan_field_atoms(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
            EACH (b, sites_node_bindings(plan, node))
                if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ATOM_FACES))
                    return true;
    return false;
}
