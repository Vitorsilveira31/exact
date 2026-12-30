// plan/build/rows.rs
#include "../plan.h"

static uint32_t rotated(uint32_t x, uint32_t by) {
    return x << by | x >> (32 - by);
}

// rows.rs:89-94
size_t rows_bindings_bucket(struct bindings_row row, size_t len) {
    const uint32_t key = row.expr.offset ^ rotated(row.expr.len, 16) ^ rotated(row.id, 8);
    const uint32_t bits = 31 - (uint32_t)__builtin_clz((uint32_t)len);
    return key * 0x9e3779b9u >> (32 - bits);
}

// rows.rs:225-228
// The number of slots is a power of two, or zero, which bypasses the cache.
size_t rows_cache_slots(size_t count) {
    if (count == 0)
        return 0;
    if (count <= 2)
        return 2;
    if (count >= 4096)
        return 4096;
    return (size_t)1 << (32 - __builtin_clz((uint32_t)count - 1));
}

struct binding_cache_size binding_cache_size_new(size_t count) {
    const uint32_t slots = (uint32_t)rows_cache_slots(count);
    return (struct binding_cache_size){
        {allocate(slots * sizeof(struct bindings_row_size_pair_option)), slots, slots}};
}

// rows.rs:231-233
void binding_cache_size_clear(struct binding_cache_size *self) {
    for (uint32_t i = 0; i < self->value.count; i++)
        self->value.at[i].some = false;
}

// rows.rs:236-247
size_t binding_cache_size_get_or_insert_with(struct binding_cache_size *self, struct bindings_row row,
                                             size_t (*make)(void *context), void *context) {
    if (self->value.count == 0)
        return make(context);
    struct bindings_row_size_pair_option *slot =
        &self->value.at[rows_bindings_bucket(row, self->value.count)];
    if (!slot->some || !bindings_row_equal(slot->value.first, row))
        *slot = (struct bindings_row_size_pair_option){true, {row, make(context)}};
    return slot->value.second;
}
