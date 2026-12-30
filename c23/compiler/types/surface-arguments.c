// contract/types/src/surface_arguments.rs
#include "types.h"

// surface_arguments.rs:10-21
void sink_sink_surface_arguments(struct sink_sink *self, uint32_t instance, struct syntax_span span,
                                 struct types_ty_list args) {
    if (!self->surfaces.some)
        return;
    bool fresh;
    struct types_ty_list_option *previous = u32_syntax_span_pair_types_ty_list_option_map_entry(
        &self->surfaces.value, (struct u32_syntax_span_pair){instance, span}, &fresh);
    if (fresh)
        *previous = (struct types_ty_list_option){true, args};
    else if (!previous->some || !types_ty_list_equal(previous->value, args))
        previous->some = false;
}

// surface_arguments.rs:26-28
struct types_ty_list_option component_types_surface_arguments(const struct component_types *self,
                                                              uint32_t instance, struct syntax_span span) {
    struct types_ty_list_option *found = u32_syntax_span_pair_types_ty_list_option_map_get(
        self->surfaces, (struct u32_syntax_span_pair){instance, span});
    return found ? *found : (struct types_ty_list_option){};
}
