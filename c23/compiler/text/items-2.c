// text/engine/src/items.rs
#include "text.h"

// items.rs:718-724
struct atomic_cell *items_flow_atomic(const struct items_flow *self, size_t i) {
    uint32_t key = (uint32_t)i;
    uint32_t low = 0, high = self->atomics.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t found = self->atomics.at[middle].first;
        if (found == key)
            return &self->atomics.at[middle].second;
        if (found < key)
            low = middle + 1;
        else
            high = middle;
    }
    return nullptr;
}
