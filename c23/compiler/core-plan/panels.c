// engine/core-plan/src/panels.rs
#include "core-plan.h"

// panels.rs:11-15
bool panels_binds(const struct plan *p, uint32_t n, struct slice name) {
    struct nodes_row node = plan_node(p, n);
    for (uint32_t id = node.bindings.start; id < node.bindings.start + node.bindings.len; id++) {
        struct bindings_row b = plan_binding(p, id);
        if (b.kind != BINDING_KIND_PROP)
            continue;
        struct slice_option label = catalog_name(CATALOG_PROPS, b.id);
        if (label.some && slice_equal(label.value, name))
            return true;
    }
    return false;
}

// The tab panel test of `deferred`: a node whose role is `tabpanel`, under a navigation root
// that binds the back action.
static bool panels_is_tab_panel(const struct plan *p, uint32_t n) {
    struct nodes_row node = plan_node(p, n);
    struct str_id_option role = sites_literal_prop(p, &node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    if (!role.some || !slice_is(plan_str(p, role.value), "tabpanel"))
        return false;
    struct u32_option at = sites_enclosing(p, n);
    while (at.some) {
        if (panels_binds(p, at.value, TEXT("navigationKey")))
            return panels_binds(p, at.value, TEXT("navigationBack"));
        at = sites_enclosing(p, at.value);
    }
    return false;
}

// panels.rs:20-36
size_t panels_deferred(const struct plan *p) {
    size_t count = 0;
    for (uint32_t n = 0; n < p->nodes.count; n++)
        count += panels_is_tab_panel(p, n);
    return count;
}

// panels.rs:51-57
uint32_t panels_tabs(const struct plan *p) {
    EACH (route, p->routes)
        if (route->tab)
            return TABS;
    return 0;
}
