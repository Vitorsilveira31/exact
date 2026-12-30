// markdown/src/offsets.rs
#include "markdown.h"

// offsets.rs:42-47
size_t offsets_to8(const struct offsets *self, uint32_t unit) {
    if (!self->table.some)
        return unit < self->bytes ? unit : self->bytes;
    // The first byte whose unit count is not below `unit`: the table is sorted.
    const struct u32_list *table = &self->table.value;
    uint32_t lo = 0, hi = table->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (table->at[mid] < unit)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < self->bytes ? lo : self->bytes;
}

// offsets.rs:53-56
struct size_range offsets_range8(const struct offsets *self, struct range range) {
    size_t start = offsets_to8(self, range.start);
    size_t end = offsets_to8(self, range.end);
    return (struct size_range){start, end > start ? end : start};
}
