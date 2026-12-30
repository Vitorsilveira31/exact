// engine/core/src/layout_seam/button.rs
#include "../core.h"

#if EXACT_BUTTON_METRICS
// button.rs:43-54
struct button_metrics *button_metrics_with_symbols(
    uint64_t generation, struct f32_x3 (*measure)(void *context, struct button_request),
    void *measure_context, struct f32_f32_pair_option (*symbol)(void *context, struct slice),
    void *symbol_context) {
    return BOX((struct button_metrics){.symbol = symbol,
                                       .symbol_context = symbol_context,
                                       .generation = generation,
                                       .measure = measure,
                                       .measure_context = measure_context});
}

// button.rs:56-58
struct f32_f32_pair_option button_metrics_symbol_size(struct button_metrics *self, struct slice source) {
    struct slice name;
    if (!slice_strip_prefix(source, TEXT("symbol:"), &name))
        return (struct f32_f32_pair_option){};
    return self->symbol(self->symbol_context, name);
}

// button.rs:60-88
bool button_metrics_button_receipt(struct button_metrics *self, struct button_request request,
                                   struct measurement *out, struct core_fault *error) {
    struct button_key key = {.configuration = request.configuration,
                             .symbol = request.symbol,
                             .width = request.width,
                             .title = request.title};
    struct measurement *hit = button_key_measurement_map_get(self->cache, key);
    if (hit) {
        *out = *hit;
        return true;
    }
    struct f32_x3 measured = self->measure(self->measure_context, request);
    struct measurement receipt = {};
    TRY(points_point_units(measured.at[0], &receipt.width, error));
    TRY(points_point_units(measured.at[1], &receipt.height, error));
    TRY(points_point_units(measured.at[2], &receipt.baseline, error));
    if (receipt.baseline > receipt.height) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    // Keep transient labels from retaining an unbounded history of a live list.
    if (key.title.length <= 4096) {
        if (self->cache.count >= 256)
            self->cache.count = 0;
        button_key_measurement_map_put(&self->cache, key, receipt);
    }
    *out = receipt;
    return true;
}
#endif
