// engine/core-data/src/mutations/due.rs
#include "../core-data.h"

// The slot of the tree at `index`. An index past the end panics as Rust's indexing does.
static struct u64_due_pair_option *tree_slot(struct due_deadlines *self, size_t index) {
    if (index >= self->tree.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->tree.count, index));
    return &self->tree.at[index];
}

// due.rs:14-18
struct due_deadlines due_deadlines_new(size_t rows) {
    uint32_t count = rows * 2;
    struct u64_due_pair_option *at = allocate(count * sizeof *at);
    return (struct due_deadlines){.tree = {at, count, count}};
}

// due.rs:20-38
bool due_deadlines_grow(struct due_deadlines *self, size_t index) {
    size_t n = self->tree.count / 2;
    if (n == 0 || index < n)
        return true;
    struct due_deadlines next = due_deadlines_new(n * 2);
    for (size_t i = 0; i < self->tree.count - n; i++) {
        struct u64_due_pair_option key = self->tree.at[n + i];
        if (key.some)
            due_deadlines_set(&next, i, key);
    }
    *self = next;
    return true;
}

// due.rs:40-42
struct u64_due_pair_option due_deadlines_first(const struct due_deadlines *self) {
    if (self->tree.count > 1)
        return self->tree.at[1];
    return (struct u64_due_pair_option){};
}

// due.rs:44-60
void due_deadlines_set(struct due_deadlines *self, size_t index, struct u64_due_pair_option key) {
    size_t at = self->tree.count / 2 + index;
    *tree_slot(self, at) = key;
    while (at > 1) {
        at /= 2;
        struct u64_due_pair_option a = *tree_slot(self, at * 2);
        struct u64_due_pair_option b = *tree_slot(self, at * 2 + 1);
        // The smaller of two keys, or the one that is present.
        struct u64_due_pair_option first = a.some ? a : b;
        if (a.some && b.some && u64_due_pair_compare(a.value, b.value) > 0)
            first = b;
        struct u64_due_pair_option *slot = tree_slot(self, at);
        if (u64_due_pair_option_equal(*slot, first))
            break;
        *slot = first;
    }
}
