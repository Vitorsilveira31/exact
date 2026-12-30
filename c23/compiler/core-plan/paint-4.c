// engine/core-plan/src/paint.rs
#include "core-plan.h"

// paint.rs:132-151
struct colour_scope_option paint_inputs_colour_scope(const struct paint_inputs *self) {
    struct bool_option dark = {};
    if (self->color_scheme.some && (self->color_scheme.value == 1 || self->color_scheme.value == 2))
        dark = (struct bool_option){true, self->color_scheme.value == 2};
    struct scope_color accent = self->accent_color.some ? self->accent_color.value
                                                        : (struct scope_color){.kind = SCOPE_COLOR_INHERIT};
    struct scope_color caret =
        self->caret_color.some ? self->caret_color.value : (struct scope_color){.kind = SCOPE_COLOR_INHERIT};
    bool scoped = dark.some || accent.kind != SCOPE_COLOR_INHERIT || caret.kind != SCOPE_COLOR_INHERIT;
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    scoped = scoped || self->font_smoothing != 0;
#endif
    if (!scoped)
        return (struct colour_scope_option){};
    struct colour_scope scope = {.dark = dark, .accent = accent, .caret = caret};
#if !EXACT_CORE_PRODUCT || EXACT_FONT_SMOOTHING || EXACT_CORE_DYNAMIC
    scope.smoothing = self->font_smoothing;
#endif
    return (struct colour_scope_option){true, scope};
}

// The loader builds with or without IMAGES. Both selections walk the same paint rows.
bool paint_reads_body_cold_true_true_1275102720(struct paint_rows *rows, const struct plan *p, uint32_t id,
                                                struct u16_bool_u32_u32_tuple_bool_option_map *cold) {
    return paint_reads_body_cold(rows, p, id, cold);
}

struct bound_style *paint_bind_1275102720_true_true(const struct plan *p, struct bindings_row b,
                                                    typeof(((struct paint_rows *)0)->parse) parse,
                                                    struct computed_mounted_option mounted) {
    return paint_bind(true, p, b, parse, mounted);
}

uint64_t paint_prepare_node_true_true_1275102720(struct paint_rows *rows, const struct plan *p,
                                                 struct paint_cache *cache, uint32_t i) {
    return paint_prepare_node(rows, p, cache, i);
}

struct paint_rows_option paint_prepare_true_true_1275102720(const struct plan *p,
                                                            typeof(((struct paint_rows *)0)->parse) parse,
                                                            typeof(((struct metric_reader *)0)->call) metric,
                                                            struct metrics_column_option column) {
    return paint_prepare(p, parse, metric, column);
}
