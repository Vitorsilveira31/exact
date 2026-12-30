// engine/list-index/src/sum_tree.rs
#include "list-index.h"

static void sum_tree_collect_positive(const struct sum_tree *self, size_t node, struct size_range span,
                                      struct size_range band, struct size_range_list *ranges);
static bool sum_tree_set_raw(struct sum_tree *self, size_t raw, double height, bool track_zeros,
                             enum index_error *error);

// The minimum of two packed epochs.
static uint32_t sum_tree_min_u32(uint32_t a, uint32_t b) {
    return b < a ? b : a;
}

// True when `bottom` is at or past `offset` (inclusive) or strictly past it.
static bool sum_tree_contains(double bottom, double offset, bool inclusive) {
    return inclusive ? bottom >= offset : bottom > offset;
}

// sum_tree.rs:18-22
uint32_t sum_tree_pack_epoch(const struct sum_tree *self, uint64_t epoch) {
    uint64_t delta = epoch > self->epoch_base ? epoch - self->epoch_base : 0;
    return (uint32_t)(delta < UINT32_MAX - 1 ? delta : UINT32_MAX - 1);
}

// sum_tree.rs:24-47
uint64_t sum_tree_min_epoch(const struct sum_tree *self, struct size_range range) {
    size_t left = range.start + self->head + self->base, right = range.end + self->head + self->base;
    uint32_t epoch = UINT32_MAX;
    while (left < right) {
        if (left & 1) {
            epoch = sum_tree_min_u32(epoch, self->measured.at[left]);
            left++;
        }
        if (right & 1) {
            right--;
            epoch = sum_tree_min_u32(epoch, self->measured.at[right]);
        }
        left /= 2;
        right /= 2;
    }
    if (epoch == 0)
        return 0;
    if (epoch == UINT32_MAX)
        return UINT64_MAX;
    return self->epoch_base + epoch;
}

// sum_tree.rs:48-50
void sum_tree_set_epoch(struct sum_tree *self, size_t index, uint64_t epoch) {
    sum_tree_set_epoch_raw(self, self->head + index, sum_tree_pack_epoch(self, epoch));
}

// sum_tree.rs:51-61
void sum_tree_set_epoch_raw(struct sum_tree *self, size_t raw, uint32_t epoch) {
    size_t node = self->base + raw;
    while (self->measured.at[node] != epoch) {
        self->measured.at[node] = epoch;
        if (node == 1)
            break;
        node /= 2;
        epoch = sum_tree_min_u32(self->measured.at[node * 2], self->measured.at[node * 2 + 1]);
    }
}

// sum_tree.rs:62-74
void sum_tree_rebase(struct sum_tree *self, uint64_t base, struct journal *journal) {
    if (journal) {
        struct list_index_undo undo = {.kind = LIST_INDEX_UNDO_TREE, .tree = BOX(sum_tree_clone(self))};
        PUSH(&journal->undo, undo);
    }
    self->epoch_base = base;
    size_t leaves_end = self->base + self->head + self->len;
    for (size_t i = self->base + self->head; i < leaves_end; i++)
        self->measured.at[i] = sum_tree_min_u32(self->measured.at[i], LIST_INDEX_RETAINED);
    for (size_t node = self->base; node-- > 1;)
        self->measured.at[node] =
            sum_tree_min_u32(self->measured.at[node * 2], self->measured.at[node * 2 + 1]);
}

// sum_tree.rs:75-81
bool sum_tree_capacity(size_t len, size_t *out, enum index_error *error) {
    size_t base = 1;
    for (size_t want = len > 1 ? len : 1; base < want; base *= 2) {
        if (base > SIZE_MAX / 2) {
            *error = INDEX_ERROR_CAPACITY_OVERFLOW;
            return false;
        }
    }
    if (base > SIZE_MAX / 2 || base * 2 > SIZE_MAX / 2 / sizeof(double)) {
        *error = INDEX_ERROR_CAPACITY_OVERFLOW;
        return false;
    }
    *out = base * 2;
    return true;
}

// sum_tree.rs:83-94
bool sum_tree_empty(size_t len, uint64_t epoch_base, struct sum_tree *out, enum index_error *error) {
    size_t capacity;
    TRY(sum_tree_capacity(len, &capacity, error));
    uint32_t *measured = allocate(capacity * sizeof *measured);
    for (size_t i = 0; i < capacity; i++)
        measured[i] = UINT32_MAX;
    *out = (struct sum_tree){
        .sums = {allocate(capacity * sizeof(double)), (uint32_t)capacity, (uint32_t)capacity},
        .measured = {measured, (uint32_t)capacity, (uint32_t)capacity},
        .epoch_base = epoch_base,
        .base = capacity / 2,
    };
    return true;
}

// sum_tree.rs:98-104
struct row_height sum_tree_leaf(const struct sum_tree *self, size_t index) {
    size_t slot = self->base + self->head + index;
    return (struct row_height){self->sums.at[slot], self->measured.at[slot]};
}

// sum_tree.rs:106-125
bool sum_tree_resize(struct sum_tree *self, size_t capacity, struct journal *journal,
                     enum index_error *error) {
    struct sum_tree next;
    TRY(sum_tree_empty(capacity, self->epoch_base, &next, error));
    next.len = self->len;
    next.zeros = self->zeros;
    next.head = (next.base - self->len) / 2;
    size_t from = self->base + self->head, to = next.base + next.head;
    memcpy(next.sums.at + to, self->sums.at + from, self->len * sizeof *next.sums.at);
    memcpy(next.measured.at + to, self->measured.at + from, self->len * sizeof *next.measured.at);
    sum_tree_rebuild(&next);
    if (!isfinite(sum_tree_total(&next))) {
        *error = INDEX_ERROR_EXTENT_OVERFLOW;
        return false;
    }
    struct sum_tree old = REPLACE(self, next);
    if (journal) {
        struct list_index_undo undo = {.kind = LIST_INDEX_UNDO_TREE, .tree = BOX(old)};
        PUSH(&journal->undo, undo);
    }
    return true;
}

// sum_tree.rs:127-149
bool sum_tree_push(struct sum_tree *self, struct row_height row, bool front, struct journal *journal,
                   enum index_error *error) {
    if ((front && self->head == 0) || (!front && self->head + self->len == self->base))
        TRY(sum_tree_resize(self, self->len + 2, journal, error));
    size_t raw = front ? self->head - 1 : self->head + self->len;
    TRY(sum_tree_set_raw(self, raw, row.height, false, error));
    sum_tree_set_epoch_raw(self, raw, row.epoch);
    self->zeros += row.height == 0.0 ? 1 : 0;
    if (front)
        self->head = raw;
    self->len++;
    return true;
}

// sum_tree.rs:151-165
void sum_tree_pop(struct sum_tree *self, bool front) {
    self->len--;
    size_t raw;
    if (front) {
        self->head++;
        raw = self->head - 1;
    } else {
        raw = self->head + self->len;
    }
    bool was_zero = self->sums.at[self->base + raw] == 0.0;
    if (!was_zero) {
        enum index_error error;
        if (!sum_tree_set_raw(self, raw, 0.0, false, &error))
            UNREACHABLE("zero fits");
    }
    sum_tree_set_epoch_raw(self, raw, UINT32_MAX);
    self->zeros -= was_zero ? 1 : 0;
}

// sum_tree.rs:167-172
void sum_tree_rebuild(struct sum_tree *self) {
    for (size_t node = self->base; node-- > 1;) {
        self->sums.at[node] = self->sums.at[node * 2] + self->sums.at[node * 2 + 1];
        self->measured.at[node] =
            sum_tree_min_u32(self->measured.at[node * 2], self->measured.at[node * 2 + 1]);
    }
}

// sum_tree.rs:174-176
double sum_tree_total(const struct sum_tree *self) {
    return self->sums.at[1];
}

// sum_tree.rs:180-200
struct size_range_list sum_tree_positive_ranges(const struct sum_tree *self, struct size_range band,
                                                size_t extra) {
    (void)extra;
    struct size_range_list ranges = {};
    if (band.start >= band.end)
        return ranges;
    if (self->zeros == 0) {
        PUSH(&ranges, band);
        return ranges;
    }
    struct size_range raw = {band.start + self->head, band.end + self->head};
    sum_tree_collect_positive(self, 1, (struct size_range){0, self->base}, raw, &ranges);
    EACH (r, ranges) {
        r->start -= self->head;
        r->end -= self->head;
    }
    return ranges;
}

// sum_tree.rs:202-225
static void sum_tree_collect_positive(const struct sum_tree *self, size_t node, struct size_range span,
                                      struct size_range band, struct size_range_list *ranges) {
    if (self->sums.at[node] == 0.0 || span.end <= band.start || span.start >= band.end)
        return;
    if (node >= self->base) {
        struct size_range *last = LAST(*ranges);
        if (last && last->end == span.start) {
            last->end = span.end;
            return;
        }
        PUSH(ranges, span);
        return;
    }
    size_t middle = span.start + (span.end - span.start) / 2;
    sum_tree_collect_positive(self, node * 2, (struct size_range){span.start, middle}, band, ranges);
    sum_tree_collect_positive(self, node * 2 + 1, (struct size_range){middle, span.end}, band, ranges);
}

// sum_tree.rs:227-229
bool sum_tree_set(struct sum_tree *self, size_t index, double height, enum index_error *error) {
    return sum_tree_set_raw(self, self->head + index, height, true, error);
}

// sum_tree.rs:231-255
static bool sum_tree_set_raw(struct sum_tree *self, size_t raw, double height, bool track_zeros,
                             enum index_error *error) {
    size_t node = self->base + raw;
    if (!(self->sums.at[1] + height < DBL_MAX * 0.5)) {
        // Check the new root before publishing any writes; overflow is atomic.
        size_t probe = node;
        double sum = height;
        while (probe > 1) {
            sum += self->sums.at[probe ^ 1];
            probe /= 2;
        }
        if (!isfinite(sum)) {
            *error = INDEX_ERROR_EXTENT_OVERFLOW;
            return false;
        }
    }
    if (track_zeros)
        self->zeros = self->zeros - (self->sums.at[node] == 0.0 ? 1 : 0) + (height == 0.0 ? 1 : 0);
    self->sums.at[node] = height;
    while (node > 1) {
        node /= 2;
        self->sums.at[node] = self->sums.at[node * 2] + self->sums.at[node * 2 + 1];
    }
    return true;
}

// sum_tree.rs:257-279
double sum_tree_prefix(const struct sum_tree *self, size_t end) {
    if (end == 0)
        return 0.0;
    if (end == self->len)
        return sum_tree_total(self);
    size_t node = 1, span = self->base, remaining = self->head + end;
    double before = 0.0, after = sum_tree_total(self);
    while (node < self->base) {
        span /= 2;
        double middle = sum_tree_split(self, node, before, after);
        node *= 2;
        if (remaining >= span) {
            before = middle;
            node++;
            remaining -= span;
        } else {
            after = middle;
        }
    }
    return before;
}

// sum_tree.rs:284-293
double sum_tree_split(const struct sum_tree *self, size_t node, double before, double after) {
    double left = self->sums.at[node * 2];
    if (left == 0.0)
        return before;
    if (self->sums.at[node * 2 + 1] == 0.0)
        return after;
    return fmin(before + left, after);
}

// sum_tree.rs:297-299
struct size_option sum_tree_find(const struct sum_tree *self, double offset, bool inclusive) {
    struct size_f64_pair_option found = sum_tree_find_with_prefix(self, offset, inclusive);
    return found.some ? (struct size_option){true, found.value.first} : (struct size_option){};
}

// sum_tree.rs:302-323
struct size_f64_pair_option sum_tree_find_with_prefix(const struct sum_tree *self, double offset,
                                                      bool inclusive) {
    if (self->len == 0 || sum_tree_total(self) == 0.0)
        return (struct size_f64_pair_option){};
    if (!sum_tree_contains(sum_tree_total(self), offset, inclusive))
        return (struct size_f64_pair_option){};
    size_t node = 1;
    double before = 0.0, after = sum_tree_total(self);
    while (node < self->base) {
        double bottom = sum_tree_split(self, node, before, after);
        node *= 2;
        if (sum_tree_contains(bottom, offset, inclusive)) {
            after = bottom;
        } else {
            before = bottom;
            node++;
        }
    }
    size_t leaf = node - self->base;
    if (leaf < self->head)
        return (struct size_f64_pair_option){};
    size_t index = leaf - self->head;
    if (index >= self->len)
        return (struct size_f64_pair_option){};
    return (struct size_f64_pair_option){true, {index, before}};
}
