// plan/src/lib.rs (LLP 1121 stage 4)
#include "../base/flags.h"
#if EXACT_ENGINE_DEVELOPMENT
#include "design.h"

struct design_replacement {
    struct plan *live;
    const struct plan *next;
    bool *values;
    struct str_id_option *assigned;
};

static void replace_value(struct design_replacement *edit, struct str_id *id, struct str_id source) {
    struct str_id_option *assigned = &edit->assigned[source.value];
    struct slice text = plan_str(edit->next, source);
    if (edit->values[id->value]) {
        // Only the first token to use this private slot can overwrite it.
        edit->values[id->value] = false;
        edit->live->strings.at[id->value] = text;
    } else if (assigned->some) {
        *id = assigned->value;
    } else if (slice_compare(plan_str(edit->live, *id), text)) {
        id->value = edit->live->strings.count;
        PUSH(&edit->live->strings, text);
    }
    *assigned = (struct str_id_option){true, *id};
}

static bool same_indices(const struct plan *self, const struct plan *next, const bool *values) {
    if (!u8_list_equal(self->code, next->code))
        return false;
    for (uint32_t i = 0; i < self->strings.count; ++i)
        if (!values[i] && (i >= next->strings.count || slice_compare(self->strings.at[i], next->strings.at[i])))
            return false;
    return true;
}

struct plan *plan_with_design(const struct plan *self, struct plan *next) {
    bool *values;
    struct u8_list structure = plan_structure_parts(self, &values);
    if (!u8_list_equal(structure, plan_structure_parts(next, nullptr)))
        return nullptr;
    if (same_indices(self, next, values))
        return next;
    struct plan *live = BOX(plan_clone(self));
    struct design_replacement edit = {live, next, values, allocate(next->strings.count * sizeof(struct str_id_option))};
    for (uint32_t i = 0; i < live->theme.count; ++i)
        replace_value(&edit, &live->theme.at[i].value, next->theme.at[i].value);
    for (uint32_t i = 0; i < live->theme_slices.count; ++i)
        replace_value(&edit, &live->theme_slices.at[i].value, next->theme_slices.at[i].value);
    return live;
}
#endif
