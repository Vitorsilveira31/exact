// engine/core-plan/src/shadows.rs
#include "core-plan.h"

static void shadows_shadow_layers(const struct shadow_list *list, struct paint_inputs *out);
static void shadows_text_shadow(const struct shadow_list *list, struct paint_inputs *out);

// shadows.rs:26-28
bool shadow_list_equal(const struct shadow_list *self, const struct shadow_list *other) {
    return core_plan_shadows_shadow_layer_list_equal(self->layers, other->layers);
}

// shadows.rs:32-37
struct shadow_list shadow_list_new(struct core_plan_shadows_shadow_layer_list layers) {
    return (struct shadow_list){layers, shadows_shadow_layers};
}

// shadows.rs:38-43
struct shadow_list shadow_list_text(struct core_plan_shadows_shadow_layer_list layers) {
    return (struct shadow_list){layers, shadows_text_shadow};
}

// shadows.rs:45-47
struct core_plan_shadows_shadow_layer_list *shadow_list_layers_mut(struct shadow_list *self) {
    return &self->layers;
}

// shadows.rs:52-58
static void shadows_shadow_layers(const struct shadow_list *list, struct paint_inputs *out) {
    struct core_plan_shadows_shadow_layer *first = FIRST(list->layers);
    if (first && first->drop)
        out->drop_shadows = list->layers;
    else
        out->shadows = list->layers;
}

// shadows.rs:41
static void shadows_text_shadow(const struct shadow_list *list, struct paint_inputs *out) {
    out->text_shadow = FIRST(list->layers);
}
