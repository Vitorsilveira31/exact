// engine/core-plan/src/style_selection.rs
#include "core-plan.h"

// style_selection.rs:387-391
bool style_selection_suppress_focus_ring(const struct plan *p, const struct nodes_row *node) {
    if (!support_unread_style(UINT32_MAX, GENERATED_STYLE_ID_OUTLINE_STYLE))
        return false;
    bool outline = false;
    EACH (b, sites_node_bindings(p, node)) {
        if (style_selection_outline_binding(*b) && style_selection_literal_none(p, *b)) {
            outline = true;
            break;
        }
    }
    return outline && !(node->node_type == GENERATED_NODE_TYPE_TEXT && style_selection_passive(p, node));
}
