// web/src/control/facts.rs and focus.rs
#include "inert.h"

// A component body or a slot may be mounted under an inert ancestor at a call site.
static bool under_inert(const struct plan *plan, const struct nodes_row *node) {
    struct u32_option parent = node->parent, arm = node->arm;
    while (parent.some || arm.some) {
        if (parent.some) {
            node = &plan->nodes.at[parent.value];
            EACH (binding, sites_node_bindings(plan, node))
                if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_INERT))
                    return true;
            parent = node->parent;
            arm = node->arm;
        } else {
            uint32_t id = plan_arm(plan, arm.value)->region;
            if (plan_is_component_region(plan, id))
                return true;
            const struct regions_row *region = plan_region(plan, id);
            parent = region->parent;
            arm = region->arm;
        }
    }
    return false;
}

void web_inert_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    EACH (binding, plan->bindings) {
        context->authored_inert |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_INERT);
        context->keyed_panes |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_NAVIGATION_KEY);
    }
    if (!context->authored_inert)
        return;
    EACH (node, plan->nodes) {
        struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (tag.some && slice_is(tag.value, "dialog") && under_inert(plan, node)) {
            context->modal_inert = true;
            break;
        }
    }
}

bool web_inert_modal(const struct web_projection *context) {
    return context->modal_inert;
}

struct slice web_inert_covered(const struct web_projection *context) {
    if (context->split)
        return TEXT(":is([data-route-pane=\"\"],[data-route-top=\"false\"])[inert]");
    if (context->route_history && context->keyed_panes)
        return TEXT("[data-route-pane=\"\"][inert]");
    return TEXT("");
}

// A modal escapes its ancestors' inert state, except that a covered route
// still refuses input in every dialog it owns.
struct slice web_inert_blocks(const struct web_projection *context, struct slice node) {
    if (!web_inert_modal(context))
        return format("{}.closest('[inert]')", node);
    struct slice nearest = format("{}.closest('[inert],dialog:modal')?.matches('[inert]')", node);
    struct slice covered = web_inert_covered(context);
    return covered.length ? format("({}||{}.closest('{}'))", nearest, node, covered) : nearest;
}
