// engine/list-index/src/lib.rs
#include "list-index.h"

static void size_index_merge_segments(struct size_range_list *segments);
static bool size_index_clamp_offset(const struct size_index *self, double offset, double viewport,
                                    double *out, enum index_error *error);

// lib.rs:460-465
struct measurement_token_option size_index_measurement_token_at(const struct size_index *self, size_t index) {
    const struct list_index_row *row = membership_get(&self->members, index);
    if (!row)
        return (struct measurement_token_option){};
    return (struct measurement_token_option){true, {self->epoch, row->generation}};
}

// lib.rs:468-470
bool size_index_range_measured(const struct size_index *self, struct size_range range) {
    return range.start < range.end && sum_tree_min_epoch(&self->tree, range) >= self->epoch;
}

// lib.rs:473-477
bool size_index_bands_measured(const struct size_index *self, struct size_range_x4 bands) {
    for (size_t i = 0; i < 4; i++) {
        struct size_range band = bands.at[i];
        if (band.start >= band.end)
            continue;
        if (!size_index_range_measured(self, band))
            return false;
    }
    return true;
}

// lib.rs:481-490
bool size_index_invalidate_all(struct size_index *self, enum index_error *error) {
    uint64_t epoch;
    if (!list_index_next_generation(self->epoch, &epoch, error))
        return false;
    self->epoch = epoch;
    if (self->epoch - self->tree.epoch_base >= UINT32_MAX)
        sum_tree_rebase(&self->tree, self->epoch - LIST_INDEX_RETAINED - 1,
                        list_index_active_journal(&self->journal));
    return true;
}

// lib.rs:493-506
bool size_index_invalidate_row(struct size_index *self, struct slice key, struct measurement_token *out,
                               enum index_error *error) {
    struct size_option found = size_index_position(self, key);
    if (!found.some) {
        *error = INDEX_ERROR_UNKNOWN_KEY;
        return false;
    }
    size_t i = found.value;
    uint64_t generation;
    if (!list_index_next_generation(self->next_generation, &generation, error))
        return false;
    self->next_generation = generation;
    struct row_height row = sum_tree_leaf(&self->tree, i);
    size_index_note_row(self, i, row);
    *membership_generation_mut(&self->members, i) = generation;
    sum_tree_set_epoch_raw(&self->tree, self->tree.head + i,
                           row.epoch < LIST_INDEX_RETAINED ? row.epoch : LIST_INDEX_RETAINED);
    *out = (struct measurement_token){self->epoch, generation};
    return true;
}

// lib.rs:509-530
bool size_index_set_measured_height_at(struct size_index *self, size_t i, struct measurement_token token,
                                       double height, bool *out, enum index_error *error) {
    double valid;
    if (!list_index_valid_height(height, &valid, error))
        return false;
    height = valid;
    struct measurement_token_option now = size_index_measurement_token_at(self, i);
    if (!now.some || !measurement_token_equal(now.value, token)) {
        *out = false;
        return true;
    }
    struct row_height previous = sum_tree_leaf(&self->tree, i);
    bool same = double_bits(previous.height) == double_bits(height);
    if (same && previous.epoch == sum_tree_pack_epoch(&self->tree, self->epoch)) {
        *out = true;
        return true;
    }
    size_index_note_row(self, i, previous);
    if (!same && !sum_tree_set(&self->tree, i, height, error))
        return false;
    sum_tree_set_epoch(&self->tree, i, self->epoch);
    *out = true;
    return true;
}

// lib.rs:534-546
bool size_index_window_band(const struct size_index *self, double offset, double viewport, struct f64_x2 lead,
                            struct size_range *out, enum index_error *error) {
    double clamped;
    if (!size_index_clamp_offset(self, offset, viewport, &clamped, error))
        return false;
    double total = size_index_total_height(self);
    double end = fmin(clamped + viewport, total);
    *out = size_index_band(self, fmax(clamped - lead.at[0], 0.0), fmin(end + lead.at[1], total));
    return true;
}

// lib.rs:550-566
bool size_index_window_led(const struct size_index *self, double offset, double viewport, struct f64_x2 lead,
                           struct slice_option_x2 pins, struct list_index_window *out,
                           enum index_error *error) {
    struct size_range overscan;
    if (!size_index_window_band(self, offset, viewport, lead, &overscan, error))
        return false;
    struct size_option pinned[2];
    size_t extra = 0;
    for (uint32_t k = 0; k < 2; k++) {
        pinned[k] = pins.at[k].some ? size_index_position(self, pins.at[k].value) : (struct size_option){};
        extra += pinned[k].some ? 1 : 0;
    }
    struct size_range_list segments = sum_tree_positive_ranges(&self->tree, overscan, extra);
    if (extra != 0) {
        for (uint32_t k = 0; k < 2; k++)
            if (pinned[k].some)
                PUSH(&segments, {pinned[k].value, pinned[k].value + 1});
        size_index_merge_segments(&segments);
    }
    *out = (struct list_index_window){overscan, segments};
    return true;
}

// lib.rs:570-572
bool size_index_host_band(const struct size_index *self, double offset, double viewport,
                          struct size_range *out, enum index_error *error) {
    return size_index_window_band(self, offset - size_index_leading(self), viewport,
                                  (struct f64_x2){.at = {viewport, viewport}}, out, error);
}

// lib.rs:577-587
struct size_range size_index_cover(const struct size_index *self, struct list_index_window *window,
                                   struct size_range band) {
    if (band.start < band.end && (band.start < window->overscan.start || band.end > window->overscan.end)) {
        struct size_range_list more = sum_tree_positive_ranges(&self->tree, band, 0);
        EXTEND(&window->segments, more);
        size_index_merge_segments(&window->segments);
        return band;
    }
    return (struct size_range){};
}

// lib.rs:589-598
static int size_index_range_by_start(void *context, const void *a, const void *b) {
    (void)context;
    const struct size_range *x = a, *y = b;
    return x->start < y->start ? -1 : x->start > y->start;
}

static void size_index_merge_segments(struct size_range_list *segments) {
    SORT_WITH(segments, size_index_range_by_start, nullptr);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < segments->count; i++) {
        struct size_range next = segments->at[i];
        if (kept && !(next.start > segments->at[kept - 1].end)) {
            struct size_range *last = &segments->at[kept - 1];
            last->end = last->end > next.end ? last->end : next.end;
            continue;
        }
        segments->at[kept++] = next;
    }
    segments->count = kept;
}

// lib.rs:607-635
bool size_index_capture_anchor(const struct size_index *self, double raw, double viewport, bool follow_end,
                               struct anchor *out, enum index_error *error) {
    double offset;
    if (!size_index_clamp_offset(self, raw, viewport, &offset, error))
        return false;
    // The end is judged where the port is, padding before the rows
    // included: a short list's end is in it (LLP 1010 §6.9).
    double max = size_index_max_offset(self, viewport);
    double at = fmax(fmin(raw, max), -size_index_leading(self));
    bool follows_end = follow_end && viewport > 0.0 && max - at < END_SLACK;
    // An end it follows wins: a short transcript is at both edges.
    struct size_option row = {};
    double prefix = 0.;
    if (offset > 0.0 || follows_end) {
        struct size_f64_pair_option found = sum_tree_find_with_prefix(&self->tree, offset, false);
        if (found.some) {
            row = (struct size_option){true, found.value.first};
            prefix = found.value.second;
        }
    }
    *out = (struct anchor){
        .row = row,
        .prefix = prefix,
        .within = fmax(offset - prefix, 0.),
        .follows_end = follows_end,
        .beyond = fmax(raw - max, 0.0),
        .raw = raw,
    };
    return true;
}

// lib.rs:638-652
void size_index_retarget_anchor(const struct size_index *self, struct anchor *anchor,
                                struct size_option (*survivor)(void *context, size_t), void *context) {
    if (!anchor->row.some || anchor->follows_end)
        return;
    size_t old = anchor->row.value;
    struct size_option next = survivor(context, old);
    if (next.some && next.value != old) {
        double prefix = sum_tree_prefix(&self->tree, next.value);
        anchor->within += anchor->prefix - prefix;
        anchor->prefix = prefix;
        anchor->row = (struct size_option){true, next.value};
    }
}

// lib.rs:656-676
bool size_index_restore_anchor(const struct size_index *self, const struct anchor *anchor, double viewport,
                               struct size_option (*resolve)(void *context, size_t), void *context,
                               struct f64_f64_pair *out, enum index_error *error) {
    if (!list_index_valid_geometry(viewport, error))
        return false;
    double max = size_index_max_offset(self, viewport);
    if (anchor->follows_end) {
        *out = (struct f64_f64_pair){max + anchor->beyond, 0.};
        return true;
    }
    if (!anchor->row.some && anchor->beyond > 0.0) {
        *out = (struct f64_f64_pair){anchor->raw, 0.};
        return true;
    }
    struct size_option row = anchor->row.some ? resolve(context, anchor->row.value) : (struct size_option){};
    if (!row.some) {
        double clamped;
        if (!size_index_clamp_offset(self, anchor->raw, viewport, &clamped, error))
            return false;
        *out = (struct f64_f64_pair){clamped, 0.};
        return true;
    }
    double prefix = sum_tree_prefix(&self->tree, row.value);
    double offset = fmin(fmax(prefix + anchor->within, -size_index_leading(self)), max) + anchor->beyond;
    *out = (struct f64_f64_pair){offset, prefix - anchor->prefix};
    return true;
}

// lib.rs:678-685
struct size_range size_index_band(const struct size_index *self, double start, double end) {
    struct size_option found = sum_tree_find(&self->tree, start, false);
    size_t first = found.some ? found.value : size_index_len(self);
    if (start >= end)
        return (struct size_range){first, first};
    found = sum_tree_find(&self->tree, end, true);
    size_t last = found.some ? found.value + 1 : size_index_len(self);
    return (struct size_range){first, last};
}

// lib.rs:691-693
double size_index_max_offset(const struct size_index *self, double viewport) {
    return fmax(size_index_scroll_extent(self) - viewport, -size_index_leading(self));
}

// lib.rs:697-703
// A port in the padding before the first row (a negative offset, LLP 1010 §6.9) is at the rows'
// start.
static bool size_index_clamp_offset(const struct size_index *self, double offset, double viewport,
                                    double *out, enum index_error *error) {
    if (!list_index_valid_geometry(viewport, error))
        return false;
    if (!isfinite(offset)) {
        *error = INDEX_ERROR_INVALID_GEOMETRY;
        return false;
    }
    *out = fmax(fmin(offset, size_index_max_offset(self, viewport)), 0.0);
    return true;
}

// lib.rs:706-710
bool list_index_next_generation(uint64_t generation, uint64_t *out, enum index_error *error) {
    if (generation == UINT64_MAX) {
        *error = INDEX_ERROR_GENERATION_EXHAUSTED;
        return false;
    }
    *out = generation + 1;
    return true;
}

// lib.rs:712-715
bool list_index_valid_height(double value, double *out, enum index_error *error) {
    enum index_error geometry;
    if (!list_index_valid_geometry(value, &geometry)) {
        *error = INDEX_ERROR_INVALID_HEIGHT;
        return false;
    }
    *out = fmax(value, 0.);
    return true;
}

// lib.rs:717-721
bool list_index_valid_geometry(double value, enum index_error *error) {
    if (!(isfinite(value) && value >= 0.)) {
        *error = INDEX_ERROR_INVALID_GEOMETRY;
        return false;
    }
    return true;
}

// lib.rs:739-741
struct journal *list_index_active_journal(struct journal **journal) {
    struct journal *active = *journal;
    return active && active->scalars.some ? active : nullptr;
}

// lib.rs:745-750
void size_index_arm(struct size_index *self) {
    if (!self->journal)
        self->journal = NEW(struct journal);
    if (!self->journal->scalars.some)
        self->journal->scalars =
            (struct u64_u64_f64_x2_triple_option){true, {self->epoch, self->next_generation, self->padding}};
}

// lib.rs:753-759
void size_index_disarm(struct size_index *self) {
    if (self->journal) {
        self->journal->scalars = (struct u64_u64_f64_x2_triple_option){};
        self->journal->undo.count = 0;
    }
}

// lib.rs:762-788
void size_index_rollback(struct size_index *self) {
    struct journal *journal = self->journal;
    if (!journal)
        return;
    self->journal = nullptr;
    if (journal->scalars.some) {
        struct u64_u64_f64_x2_triple scalars = journal->scalars.value;
        journal->scalars = (struct u64_u64_f64_x2_triple_option){};
        EACH_BACK (undo, journal->undo) {
            switch (undo->kind) {
            case LIST_INDEX_UNDO_ROW: {
                enum index_error error;
                if (!sum_tree_set(&self->tree, undo->row.first, undo->row.second.height, &error))
                    UNREACHABLE("a recorded height fits");
                sum_tree_set_epoch_raw(&self->tree, self->tree.head + undo->row.first,
                                       undo->row.second.epoch);
                *membership_generation_mut(&self->members, undo->row.first) = undo->row.third;
                break;
            }
            case LIST_INDEX_UNDO_PUSH:
                size_index_pop(self, undo->push);
                break;
            case LIST_INDEX_UNDO_POP: {
                enum index_error error;
                if (!size_index_insert(self, undo->pop.second, undo->pop.third, undo->pop.first, &error))
                    UNREACHABLE("restored row fits");
                break;
            }
            case LIST_INDEX_UNDO_TREE:
                self->tree = *undo->tree;
                break;
            case LIST_INDEX_UNDO_MEMBERSHIP:
                self->members = undo->membership->first;
                self->tree = undo->membership->second;
                break;
            }
        }
        journal->undo.count = 0;
        self->epoch = scalars.first;
        self->next_generation = scalars.second;
        self->padding = scalars.third;
    }
    self->journal = journal;
}

// lib.rs:790-795
void size_index_note_row(struct size_index *self, size_t i, struct row_height size) {
    struct journal *journal = list_index_active_journal(&self->journal);
    if (!journal)
        return;
    const struct list_index_row *row = membership_get(&self->members, i);
    if (!row)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    struct list_index_undo undo = {.kind = LIST_INDEX_UNDO_ROW, .row = {i, size, row->generation}};
    PUSH(&journal->undo, undo);
}
