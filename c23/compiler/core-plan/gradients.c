// engine/core-plan/src/gradients.rs
#include "core-plan.h"

// gradients.rs:31-41
struct linear_fill linear_fill_linear(struct u32_x2 axis, bool corner, struct u32_x2_list_x2 ramps) {
    return (struct linear_fill){.axis = axis, .corner = corner, .ramps = ramps};
}

// gradients.rs:45-53
struct linear_fill_option linear_fill_radial(struct radial shape, struct u32_x2_list_x2 ramps) {
    struct linear_fill fill = linear_fill_linear((struct u32_x2){}, false, ramps);
    fill.radial = (struct radial_option){true, shape};
    return (struct linear_fill_option){true, fill};
}

// gradients.rs:57-62
struct linear_fill_option linear_fill_below(struct linear_fill self, struct linear_fill_list above) {
    self.above = above;
    return (struct linear_fill_option){true, self};
}

// gradients.rs:66-71
struct radial_option linear_fill_shape(const struct linear_fill *self) {
    return self->radial;
}

// gradients.rs:75-80
struct linear_fill_list linear_fill_above(const struct linear_fill *self) {
    return self->above;
}

// gradients.rs:84-90
struct linear_fill *linear_fill_layer_mut(struct linear_fill *self, size_t index) {
    if (index > 0)
        return index - 1 < self->above.count ? &self->above.at[index - 1] : nullptr;
    return self;
}

// gradients.rs:93-95
bool linear_fill_layered(const struct linear_fill *self) {
    return linear_fill_shape(self).some || linear_fill_above(self).count > 0;
}

// The state of the closure of `gradients_paints_layers`: what it reads and what it sets.
struct paints_layers_capture {
    const struct plan *p;
    struct bindings_row b;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
    bool layered;
};

static bool paints_layers_add(void *context, struct plan_value v) {
    struct paints_layers_capture *c = context;
    struct computed_declaration_option declared = c->parse(c->p, c->b, &v);
    bool any = false;
    if (declared.some) {
        struct computed_declaration_list modes = computed_declaration_in_modes(&declared.value);
        EACH (d, modes) {
            if (d->kind == COMPUTED_DECLARATION_GRADIENT && d->gradient && linear_fill_layered(d->gradient)) {
                any = true;
                break;
            }
        }
    }
    c->layered |= any;
    return true;
}

// gradients.rs:100-109
bool gradients_paints_layers(const struct plan *p, struct bindings_row b,
                             struct computed_declaration_option (*parse)(const struct plan *,
                                                                         struct bindings_row,
                                                                         const struct plan_value *)) {
    struct paints_layers_capture capture = {p, b, parse, false};
    domain_values(LINKS_GUARD_CALLS, p, b, (struct u32_option){}, true, false, paints_layers_add, &capture);
    return capture.layered;
}
