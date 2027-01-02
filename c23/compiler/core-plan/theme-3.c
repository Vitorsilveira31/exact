// engine/core-plan/src/theme.rs
#include "core-plan.h"

enum : size_t { SEARCHED = 16 };

// theme.rs:335-354, with FULL = true
static struct plan_value_option theme_resolve_full(const struct plan *p, struct u32_list order,
                                                   struct properties_field field,
                                                   const struct plan_value *v) {
    bool number;
    switch (field.kind) {
    case PROPERTIES_FIELD_STYLE:
        if (field.style.id.value == STYLE_PROP_ID_FIELD_SIZING.value
            || field.style.id.value == STYLE_PROP_ID_LINE_HEIGHT.value)
            return (struct plan_value_option){};
        number = field.style.id.value == STYLE_PROP_ID_OPACITY.value
                 || field.style.id.value == STYLE_PROP_ID_FLEX_GROW.value;
        break;
    case PROPERTIES_FIELD_BORDER:
        number = false;
        break;
    case PROPERTIES_FIELD_HOST_STYLE:
        if (field.host_style == GENERATED_STYLE_ID_COLOR_SCHEME)
            return (struct plan_value_option){};
        number = theme_takes_number(field.host_style);
        break;
    default:
        return (struct plan_value_option){};
    }
    struct slice_option name = plan_value_as_str(v);
    if (!name.some)
        return (struct plan_value_option){};
    const struct theme_row *row = theme_find(p, order, name.value);
    if (!row)
        return (struct plan_value_option){};
    struct u8_slice_pair_option token = theme_read_token(p, row, true);
    if (!token.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, theme_value(token.value, number)};
}

struct plan_value theme_themed_full(const struct plan *p, struct u32_list order,
                                    struct properties_field field, struct plan_value v) {
    struct plan_value_option resolved = theme_resolve_full(p, order, field, &v);
    return resolved.some ? resolved.value : v;
}

// theme.rs:59-75, with FULL = true
struct session_theme session_theme_open_true(const struct plan *p) {
    struct u32_list order = {};
    if (p->theme.count >= SEARCHED) {
        for (uint32_t i = 0; i < p->theme.count; i++) {
            struct slice name = plan_str(p, p->theme.at[i].name);
            uint32_t lo = 0, hi = order.count;
            while (lo < hi) {
                uint32_t mid = lo + (hi - lo) / 2;
                if (slice_compare(plan_str(p, p->theme.at[order.at[mid]].name), name) <= 0)
                    lo = mid + 1;
                else
                    hi = mid;
            }
            INSERT(&order, lo, i);
        }
    }
    return (struct session_theme){.resolve = theme_resolve_full, .order = order, .accent = {}};
}

// theme.rs:267-269
struct slice_option theme_fixed_literal(const struct plan *p, struct slice name) {
    struct u8_slice_pair_option token = theme_token(p, name, false);
    if (!token.some)
        return (struct slice_option){};
    return (struct slice_option){true, token.value.second};
}
