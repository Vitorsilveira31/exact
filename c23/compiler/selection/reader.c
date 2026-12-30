// engine/core-link/src/reader.rs
#include "queries.h"

bool select_frames(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_WEB_VIEW)
            return true;
    return false;
}

bool select_frame_tabs(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_WEB_VIEW)
            continue;
        // Computed settings need the same WebKit support as literal values.
        for (uint32_t i = 0; i < node->bindings.len; i++) {
            struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
            if (bindings_row_is_prop(binding, GENERATED_PROP_ID_PARTITION)
                || bindings_row_is_prop(binding, GENERATED_PROP_ID_MESSAGE_ORIGINS))
                return true;
        }
    }
    return false;
}
