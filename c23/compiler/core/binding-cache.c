// plan/build/rows.rs, for the checked properties of `core-plan/regions.c`.
#include "core.h"

size_t rows_cache_slots(size_t count);

// rows.rs:225-228
struct binding_cache_properties_field_option_slice_result
binding_cache_properties_field_option_slice_result_new(size_t count) {
    const uint32_t slots = (uint32_t)rows_cache_slots(count);
    return (struct binding_cache_properties_field_option_slice_result){
        {allocate(slots * sizeof(struct bindings_row_properties_field_option_slice_result_pair_option)),
         slots, slots}};
}

// rows.rs:236-247
// A refusal is kept like an answer.
bool binding_cache_properties_field_option_slice_result_get_or_insert_with(
    struct binding_cache_properties_field_option_slice_result *self, struct bindings_row row,
    bool (*make)(void *context, struct properties_field_option *out, struct slice *error), void *context,
    struct properties_field_option *out, struct slice *error) {
    if (self->value.count == 0)
        return make(context, out, error);
    struct bindings_row_properties_field_option_slice_result_pair_option *slot =
        &self->value.at[rows_bindings_bucket(row, self->value.count)];
    if (!slot->some || !bindings_row_equal(slot->value.first, row)) {
        struct properties_field_option_slice_result made = {};
        struct properties_field_option value = {};
        struct slice refusal = {};
        made.ok = make(context, &value, &refusal);
        if (made.ok)
            made.value = value;
        else
            made.error = refusal;
        *slot = (struct bindings_row_properties_field_option_slice_result_pair_option){true, {row, made}};
    }
    const struct properties_field_option_slice_result *kept = &slot->value.second;
    if (kept->ok)
        *out = kept->value;
    else
        *error = kept->error;
    return kept->ok;
}
