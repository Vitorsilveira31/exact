// engine/core-link/src/paint_values.rs
#ifndef COMPILER_SELECTION_ACTIVE_H
#define COMPILER_SELECTION_ACTIVE_H
#include "queries.h"

static inline bool active_text(struct slice text) {
    struct slice word = slice_trim(text);
    return word.length && !slice_equal_ignore_case(word, TEXT("none"))
           && !slice_equal_ignore_case(word, TEXT("unset"))
           && !slice_equal_ignore_case(word, TEXT("initial"));
}

// An open expression can start producing a nonempty value after launch.
static inline bool active_binding(const struct plan *plan, struct bindings_row binding,
                                  enum generated_style_id style) {
    if (!bindings_row_is_style(binding, style) || paint_values_literal_none(plan, binding))
        return false;
    struct plan_value_option value = computed_literal_value(plan, binding);
    if (!value.some)
        return true;
    struct slice_option text = plan_value_as_str(&value.value);
    return text.some && active_text(text.value);
}

static inline bool has_active_style(const struct plan *plan, enum generated_style_id style) {
    EACH (binding, plan->bindings)
        if (active_binding(plan, *binding, style))
            return true;
    return false;
}
#endif
