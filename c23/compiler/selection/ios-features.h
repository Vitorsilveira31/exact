// Shared selectors for the UIKit build.
#ifndef COMPILER_SELECTION_IOS_FEATURES_H
#define COMPILER_SELECTION_IOS_FEATURES_H
#include "ios-links.h"
#include "../scene/scene.h"

struct ios_scan {
    struct json scene;
    bool marked_input, text_insets, native_fields, native_props, paint, disabled, timeline;
    bool markdown_labels, text_style, transforms, system_spacing, material_container;
    bool view_regions, view_style, key_canvas, key_box, has_lists, scroll_metrics;
    bool inset_reads, field_markup, role_accessibility, hint_roles, effects;
};

static inline bool ios_listens(const struct plan *p, enum event_kind event) {
    EACH (handler, p->handlers)
        if (handler->event == event)
            return true;
    return false;
}

static inline bool ios_prop(const struct plan *p, enum generated_prop_id id) {
    return core_plan_binds_property(p, id);
}

static inline struct bindings_row_option ios_last_prop(const struct plan *p, const struct nodes_row *node,
                                                       enum generated_prop_id id) {
    for (uint32_t i = node->bindings.len; i > 0; --i) {
        struct bindings_row binding = plan_binding(p, node->bindings.start + i - 1);
        if (bindings_row_is_prop(binding, id))
            return (struct bindings_row_option){true, binding};
    }
    return (struct bindings_row_option){};
}

static inline bool ios_has_prop(const struct plan *p, const struct nodes_row *node, enum generated_prop_id id) {
    return ios_last_prop(p, node, id).some;
}

static inline bool ios_binds_style(const struct plan *p, enum generated_style_id id) {
    EACH (binding, p->bindings)
        if (bindings_row_is_style(*binding, id))
            return true;
    return false;
}

static inline bool ios_node_style(const struct plan *p, const struct nodes_row *node, enum generated_style_id id) {
    EACH (binding, sites_node_bindings(p, node))
        if (bindings_row_is_style(*binding, id))
            return true;
    return false;
}

static inline struct slice_option ios_literal(const struct plan *p, const struct nodes_row *node,
                                              enum generated_prop_id id) {
    struct bindings_row_option binding = ios_last_prop(p, node, id);
    return binding.some ? native_tables_literal_string(p, binding.value.expr) : (struct slice_option){};
}

struct scene_kind_option ios_native_kind(const struct plan *p, const struct nodes_row *node);
void ios_feature_colours(struct ios_links *h);
void ios_feature_controls(struct ios_links *h, struct ios_scan *scan);
void ios_feature_style(struct ios_links *h, struct ios_scan *scan);
void ios_feature_routes(struct ios_links *h, struct ios_scan *scan);
#endif
