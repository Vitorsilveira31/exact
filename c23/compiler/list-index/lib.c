// engine/list-index/src/lib.rs
#include "list-index.h"

// The survivor of a replaced key nearest to `old`, looked up in the new key positions.
struct replace_survivor_context {
    const struct size_index *index;
    size_t old_len;
    const struct slice_size_map *positions;
};

static bool replace_key_survives(const struct replace_survivor_context *c, size_t i) {
    struct slice_option key = size_index_key(c->index, i);
    return key.some && slice_size_map_has(*c->positions, key.value);
}

static struct size_option replace_survivor(void *context, size_t old) {
    const struct replace_survivor_context *c = context;
    for (size_t i = old; i < c->old_len; i++)
        if (replace_key_survives(c, i))
            return (struct size_option){true, i};
    for (size_t i = old; i > 0;) {
        i--;
        if (replace_key_survives(c, i))
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

static bool compact_oversized(size_t cap, size_t len) {
    return (cap > 64 && len * 4 < cap) || (len == 0 && cap > 16);
}

static double padding_value(double value) {
    double valid;
    enum index_error ignored;
    return list_index_valid_height(value, &valid, &ignored) ? valid : 0.;
}

// lib.rs:91-99
struct membership membership_new(struct list_index_row_list rows, struct slice_size_map positions) {
    return (struct membership){.prefix = {}, .rows = rows, .suffix = {}, .positions = positions, .origin = 0};
}

// lib.rs:101-110
const struct list_index_row *membership_get(const struct membership *self, size_t i) {
    size_t p = self->prefix.count;
    if (i < p)
        return &self->prefix.at[p - 1 - i];
    if (i < p + self->rows.count)
        return &self->rows.at[i - p];
    size_t at = i - p - self->rows.count;
    return at < self->suffix.count ? &self->suffix.at[at] : nullptr;
}

// lib.rs:112-121
uint64_t *membership_generation_mut(struct membership *self, size_t i) {
    size_t p = self->prefix.count;
    if (i < p)
        return &self->prefix.at[p - 1 - i].generation;
    if (i < p + self->rows.count)
        return &self->rows.at[i - p].generation;
    size_t at = i - p - self->rows.count;
    if (at >= self->suffix.count)
        UNREACHABLE("index out of bounds");
    return &self->suffix.at[at].generation;
}

// lib.rs:171-182
bool size_index_new(double estimated_height, struct size_index *out, enum index_error *error) {
    double estimate;
    if (!list_index_valid_height(estimated_height, &estimate, error))
        return false;
    struct sum_tree tree;
    if (!sum_tree_empty(0, 0, &tree, error))
        return false;
    *out = (struct size_index){
        .members = membership_new((struct list_index_row_list){}, (struct slice_size_map){}),
        .tree = tree,
        .estimate = estimate,
        .epoch = (uint64_t)LIST_INDEX_RETAINED + 1,
        .next_generation = 0,
        .padding = {},
        .journal = nullptr,
    };
    return true;
}

// lib.rs:186-292
bool size_index_replace_key_strs(struct size_index *self, struct slice_list keys, struct anchor *anchor,
                                 struct replace_summary *out, enum index_error *error) {
    size_t old_len = size_index_len(self), new_len = keys.count;
    if (old_len == new_len) {
        bool same = true;
        for (size_t i = 0; same && i < new_len; i++) {
            struct slice_option key = size_index_key(self, i);
            same = key.some && slice_equal(key.value, keys.at[i]);
        }
        if (same) {
            struct size_size_pair_list measured = {};
            for (size_t i = 0; i < new_len; i++)
                if (sum_tree_leaf(&self->tree, i).epoch > LIST_INDEX_RETAINED)
                    PUSH(&measured, {i, i});
            *out = (struct replace_summary){new_len, measured, false};
            return true;
        }
    }
    struct slice_size_map positions = {};
    struct list_index_row_list rows = {};
    struct sum_tree tree;
    if (!sum_tree_empty(new_len, self->tree.epoch_base, &tree, error))
        return false;
    tree.head = (tree.base - new_len) / 2;
    tree.len = new_len;
    uint64_t generation = self->next_generation;
    size_t survived = 0;
    struct size_size_pair_list survived_measured = {};
    // The first two surviving positions in the new list let `List::replace` detect a prepended page
    // in O(1) instead of scanning all old rows.
    struct size_option first_survivor = {}, second_survivor = {};
    struct size_option old0_pos = {}, old1_pos = {};
    for (size_t i = 0; i < new_len; i++) {
        struct slice key = keys.at[i];
        struct size_option old = {};
        if (old_len > 0)
            old = size_index_position(self, key);
        struct list_index_row row;
        struct row_height size;
        if (old.some) {
            size_t at = old.value;
            survived++;
            if (!first_survivor.some)
                first_survivor = (struct size_option){true, i};
            if (survived == 2)
                second_survivor = (struct size_option){true, i};
            if (at == 0)
                old0_pos = (struct size_option){true, i};
            else if (at == 1)
                old1_pos = (struct size_option){true, i};
            size = sum_tree_leaf(&self->tree, at);
            if (size.epoch > LIST_INDEX_RETAINED)
                PUSH(&survived_measured, {at, i});
            row = *membership_get(&self->members, at);
        } else {
            uint64_t next;
            if (!list_index_next_generation(generation, &next, error))
                return false;
            generation = next;
            row = (struct list_index_row){key, generation};
            size = size_index_estimate(self);
        }
        if (slice_size_map_has(positions, row.key)) {
            *error = INDEX_ERROR_DUPLICATE_KEY;
            return false;
        }
        slice_size_map_put(&positions, row.key, i);
        PUSH(&rows, row);
        size_t slot = tree.base + tree.head + i;
        tree.sums.at[slot] = size.height;
        tree.measured.at[slot] = size.epoch;
        if (size.height == 0.)
            tree.zeros++;
    }
    sum_tree_rebuild(&tree);
    if (!isfinite(sum_tree_total(&tree))) {
        *error = INDEX_ERROR_EXTENT_OVERFLOW;
        return false;
    }
    bool start_paged = false;
    if (survived > 0 && old0_pos.some) {
        size_t first = old0_pos.value;
        if (first == 0 && old_len == 1)
            start_paged = new_len > 1;
        else if (first == 0)
            start_paged = old1_pos.some && old1_pos.value > 1 && second_survivor.some
                          && second_survivor.value == old1_pos.value;
        else
            start_paged = first_survivor.some && first_survivor.value == first;
    }
    if (anchor && survived > 0) {
        struct replace_survivor_context context = {self, old_len, &positions};
        size_index_retarget_anchor(self, anchor, replace_survivor, &context);
    }
    struct membership old = REPLACE(&self->members, membership_new(rows, positions));
    struct sum_tree old_tree = REPLACE(&self->tree, tree);
    struct journal *journal = list_index_active_journal(&self->journal);
    if (journal) {
        struct list_index_undo undo = {.kind = LIST_INDEX_UNDO_MEMBERSHIP,
                                       .membership = BOX((struct membership_sum_tree_pair){old, old_tree})};
        PUSH(&journal->undo, undo);
    }
    self->next_generation = generation;
    *out = (struct replace_summary){survived, survived_measured, start_paged};
    return true;
}

// lib.rs:294-312
bool size_index_compact_after_trim(struct size_index *self, enum index_error *error) {
    // The ends and the positions give memory back only: their capacity is read nowhere else.
    if (compact_oversized(self->tree.base, self->tree.len))
        return sum_tree_resize(&self->tree, self->tree.len, list_index_active_journal(&self->journal), error);
    return true;
}

// lib.rs:315-317
bool size_index_push_back(struct size_index *self, struct slice key, enum index_error *error) {
    return size_index_push(self, key, false, error);
}

// lib.rs:320-322
bool size_index_push_front(struct size_index *self, struct slice key, enum index_error *error) {
    return size_index_push(self, key, true, error);
}

// lib.rs:324-329
struct row_height size_index_estimate(const struct size_index *self) {
    return (struct row_height){self->estimate, 0};
}

// lib.rs:331-339
bool size_index_push(struct size_index *self, struct slice key, bool front, enum index_error *error) {
    if (slice_size_map_has(self->members.positions, key)) {
        *error = INDEX_ERROR_DUPLICATE_KEY;
        return false;
    }
    uint64_t generation;
    if (!list_index_next_generation(self->next_generation, &generation, error))
        return false;
    if (!size_index_insert(self, (struct list_index_row){key, generation}, size_index_estimate(self), front,
                           error))
        return false;
    self->next_generation = generation;
    return true;
}

// lib.rs:341-359
bool size_index_insert(struct size_index *self, struct list_index_row row, struct row_height size, bool front,
                       enum index_error *error) {
    size_t len = size_index_len(self);
    if (!sum_tree_push(&self->tree, size, front, list_index_active_journal(&self->journal), error))
        return false;
    struct membership *m = &self->members;
    if (front) {
        m->origin--;
        slice_size_map_put(&m->positions, row.key, m->origin);
        PUSH(&m->prefix, row);
    } else {
        slice_size_map_put(&m->positions, row.key, m->origin + len);
        PUSH(&m->suffix, row);
    }
    struct journal *journal = list_index_active_journal(&self->journal);
    if (journal)
        PUSH(&journal->undo, ((struct list_index_undo){.kind = LIST_INDEX_UNDO_PUSH, .push = front}));
    return true;
}

// lib.rs:362-377
void size_index_pop(struct size_index *self, bool front) {
    struct membership *m = &self->members;
    struct list_index_row_list *end = front ? &m->prefix : &m->suffix;
    struct list_index_row *popped_row = POP(end);
    if (!popped_row)
        return;
    struct list_index_row popped = *popped_row;
    if (front)
        m->origin++;
    slice_size_map_remove(&m->positions, popped.key, nullptr);
    struct journal *journal = list_index_active_journal(&self->journal);
    if (journal) {
        size_t at = front ? 0 : self->tree.len - 1;
        PUSH(&journal->undo, ((struct list_index_undo){
                                 .kind = LIST_INDEX_UNDO_POP,
                                 .pop = {front, popped, sum_tree_leaf(&self->tree, at)},
                             }));
    }
    sum_tree_pop(&self->tree, front);
}

// lib.rs:380-382
size_t size_index_len(const struct size_index *self) {
    return self->tree.len;
}

// lib.rs:384-386
struct slice_option size_index_key(const struct size_index *self, size_t index) {
    const struct list_index_row *row = membership_get(&self->members, index);
    return row ? (struct slice_option){true, row->key} : (struct slice_option){};
}

// lib.rs:389-391
struct slice_option size_index_held_key(const struct size_index *self, size_t index) {
    return size_index_key(self, index);
}

// lib.rs:394-401
struct size_option size_index_position(const struct size_index *self, struct slice key) {
    const size_t *p = slice_size_map_get(self->members.positions, key);
    return p ? (struct size_option){true, *p - self->members.origin} : (struct size_option){};
}

// lib.rs:404-406
struct f64_option size_index_height(const struct size_index *self, size_t index) {
    if (index >= size_index_len(self))
        return (struct f64_option){};
    return (struct f64_option){true, sum_tree_leaf(&self->tree, index).height};
}

// lib.rs:409-416
bool size_index_restore_estimate(struct size_index *self, struct slice key, enum index_error *error) {
    struct size_option i = size_index_position(self, key);
    if (i.some) {
        size_index_note_row(self, i.value, sum_tree_leaf(&self->tree, i.value));
        if (!sum_tree_set(&self->tree, i.value, self->estimate, error))
            return false;
        sum_tree_set_epoch(&self->tree, i.value, 0);
    }
    return true;
}

// lib.rs:419-425
struct f64_option size_index_stale_height(const struct size_index *self, size_t index) {
    if (index >= size_index_len(self))
        return (struct f64_option){};
    struct row_height row = sum_tree_leaf(&self->tree, index);
    bool stale = row.epoch != 0 && row.epoch != sum_tree_pack_epoch(&self->tree, self->epoch);
    return stale ? (struct f64_option){true, row.height} : (struct f64_option){};
}

// lib.rs:428-430
struct f64_option size_index_prefix(const struct size_index *self, size_t end) {
    return end <= size_index_len(self) ? (struct f64_option){true, sum_tree_prefix(&self->tree, end)}
                                       : (struct f64_option){};
}

// lib.rs:432-434
double size_index_total_height(const struct size_index *self) {
    return sum_tree_total(&self->tree);
}

// lib.rs:437-439
double size_index_scroll_extent(const struct size_index *self) {
    return size_index_total_height(self) + size_index_trailing(self);
}

// lib.rs:441-443
void size_index_set_padding(struct size_index *self, double leading, double trailing) {
    self->padding.at[0] = padding_value(leading);
    self->padding.at[1] = padding_value(trailing);
}

// lib.rs:445-447
double size_index_leading(const struct size_index *self) {
    return self->padding.at[0];
}

// lib.rs:449-451
double size_index_trailing(const struct size_index *self) {
    return self->padding.at[1];
}

// lib.rs:455-458
bool size_index_row_at(const struct size_index *self, double offset, struct size_option *out,
                       enum index_error *error) {
    if (!list_index_valid_geometry(offset, error))
        return false;
    *out = sum_tree_find(&self->tree, offset, false);
    return true;
}
