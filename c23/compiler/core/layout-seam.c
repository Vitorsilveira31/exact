// engine/core/src/layout_seam.rs
#include "core.h"

static const struct slice FIELD_SAMPLES_1[] = {TEXT("00000000000000000000"),
                                               TEXT("00000000000000000000\n00000000000000000000")};
const struct slice_list FIELD_SAMPLES = {(void *)FIELD_SAMPLES_1, 2, 0};

static void layout_seam_reset_turn(struct layout_seam *self);
static void layout_seam_count_rollback(struct layout_seam *self, uint64_t _n);
static void layout_seam_count_restyle(struct layout_seam *self);
static void layout_seam_record_flush_stats(struct layout_seam *self, struct driver_stats _stats);

// layout_seam.rs:85-87
struct constraints constraints_new(int32_t width, int32_t height) {
    return (struct constraints){width, height};
}

// layout_seam.rs:90-95
static struct i32_option constraints_length(float points) {
    double rounded = (double)points * 64. + 0.5;
    if (!(rounded >= 1. && rounded < (double)INT32_MAX + 1.))
        return (struct i32_option){};
    return (struct i32_option){true, (int32_t)rounded};
}

// layout_seam.rs:89-97
struct constraints_option constraints_from_points(float width, float height) {
    struct i32_option w = constraints_length(width);
    if (!w.some)
        return (struct constraints_option){};
    struct i32_option h = constraints_length(height);
    if (!h.some)
        return (struct constraints_option){};
    return (struct constraints_option){true, constraints_new(w.value, h.value)};
}

// layout_seam.rs:98-103
bool constraints_validate(struct constraints self, struct constraints *out, struct core_fault *error) {
    if (self.width < 0 || self.height < 0) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    *out = self;
    return true;
}

// layout_seam.rs:134-136
float font_size_points(struct font_size self) {
    return bits_float(self.point_bits);
}

// layout_seam.rs:137-139
struct f32_option font_size_leading(struct font_size self) {
    if (self.leading_bits == UINT32_MAX)
        return (struct f32_option){};
    return (struct f32_option){true, bits_float(self.leading_bits)};
}

// layout_seam.rs:142-148
struct font_size font_size_resized(struct font_size self, int32_t units, struct font_start start) {
    float points = (float)units / 64.f;
    self.units = units;
    self.point_bits = float_bits(points);
    struct f32_option leading = font_start_line_height(start, points);
    self.leading_bits = leading.some ? float_bits(leading.value) : UINT32_MAX;
    return self;
}

// layout_seam.rs:149-151
bool font_size_field(struct font_size self) {
    return (self.flags & 1) != 0;
}

// layout_seam.rs:152-155
struct font_size font_size_with_markdown(struct font_size self, bool enabled) {
    self.flags = (uint8_t)((self.flags & ~64) | (enabled << 6));
    return self;
}

// layout_seam.rs:156-158
bool font_size_is_markdown(struct font_size self) {
    return (self.flags & 64) != 0;
}

// layout_seam.rs:165-167
bool font_size_is_bare_field(struct font_size self) {
    return (self.flags & 128) != 0;
}

// layout_seam.rs:168-170
uint8_t font_size_white_space(struct font_size self) {
    return (uint8_t)((self.flags >> 1) & 0x7);
}

// layout_seam.rs:171-173
uint8_t font_size_text_overflow(struct font_size self) {
    return (uint8_t)((self.flags >> 4) & 0x1);
}

// layout_seam.rs:230-237
bool grid_layout_seam_monospace_receipt(const struct grid_layout_seam_monospace *self, struct slice text,
                                        struct measure_font size, int32_t width,
                                        struct measurement_f32_x3_option_pair *out,
                                        struct core_fault *error) {
    struct measurement measured;
    if (!layout_seam_monospace_measure(&self->value, text, size, width, &measured, error))
        return false;
    *out = (struct measurement_f32_x3_option_pair){measured, {}};
    return true;
}

// layout_seam.rs:238-246
bool grid_layout_seam_monospace_field_receipt(const struct grid_layout_seam_monospace *self, bool multiline,
                                              struct measure_font size, int32_t width,
                                              struct measurement_f32_x3_option_pair *out,
                                              struct core_fault *error) {
    struct slice sample = FIELD_SAMPLES.at[multiline];
    struct measurement measured;
    if (!layout_seam_monospace_measure(&self->value, sample, size, width, &measured, error))
        return false;
    *out = (struct measurement_f32_x3_option_pair){measured, {}};
    return true;
}

// layout_seam.rs:247-254
bool grid_layout_seam_monospace_unwrapped(const struct grid_layout_seam_monospace *self, struct slice text,
                                          struct measure_font size, int32_t available,
                                          struct measurement_f32_x3_option_pair *out,
                                          struct core_fault *error) {
    struct measurement measured;
    if (!layout_seam_monospace_measure(&self->value, text, size, available, &measured, error))
        return false;
    *out = (struct measurement_f32_x3_option_pair){measured, {}};
    return true;
}

// layout_seam.rs:255-257
bool grid_layout_seam_monospace_min_content(const struct grid_layout_seam_monospace *self, struct slice text,
                                            struct measure_font size, struct measurement *out,
                                            struct core_fault *error) {
    return layout_seam_monospace_measure(&self->value, text, size, 0, out, error);
}

// layout_seam.rs:258-260
bool grid_layout_seam_monospace_point_geometry(const struct grid_layout_seam_monospace *self) {
    (void)self;
    return false;
}

// layout_seam.rs:268-268
const struct grid_layout_seam_monospace MONOSPACE = {};

// layout_seam.rs:271-288
bool layout_seam_monospace_measure(const struct layout_seam_monospace *self, struct slice text,
                                   struct measure_font font, int32_t width, struct measurement *out,
                                   struct core_fault *error) {
    (void)self;
    struct grid_lines grid = grid_lines_new(font, width);
    if (grid.nowrap) {
        struct collapsed collapsed = {};
        collapsed_push(&collapsed, text);
        if (!grid_lines_line(&grid, collapsed_length(collapsed), 1, error))
            return false;
    } else {
        struct slice_list lines = slice_split(text, TEXT("\n"));
        EACH (line, lines) {
            if (!grid_lines_line(&grid, slice_characters(*line), 1, error))
                return false;
        }
    }
    return grid_lines_finish(grid, out, error);
}

// layout_seam.rs:294-309
bool layout_seam_monospace_summarized(struct size_size_pair_list lengths, size_t collapsed,
                                      struct measure_font font, int32_t width, struct measurement *out,
                                      struct core_fault *error) {
    struct grid_lines grid = grid_lines_new(font, width);
    if (grid.nowrap) {
        if (!grid_lines_line(&grid, collapsed, 1, error))
            return false;
    } else {
        EACH (pair, lengths) {
            if (!grid_lines_line(&grid, pair->first, pair->second, error))
                return false;
        }
    }
    return grid_lines_finish(grid, out, error);
}

// layout_seam.rs:311-313
bool layout_seam_mul(int32_t a, int32_t b, int32_t *out, struct core_fault *error) {
    int32_t product;
    if (__builtin_mul_overflow(a, b, &product)) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = product;
    return true;
}

// layout_seam.rs:338-340
struct border_paint layout_seam_read_border(const struct computed_style *style) {
    return computed_style_border_paint(style);
}

// layout_seam.rs:349-351
const struct computed_style *layout_seam_shared_get(const struct layout_seam_shared *self) {
    return stored_style_get(self->value);
}

// layout_seam.rs:353-355
size_t layout_seam_shared_ptr_key(const struct layout_seam_shared *self) {
    return (size_t)layout_seam_shared_get(self);
}

// layout_seam.rs:372-374
bool layout_seam_shared_equal(const struct layout_seam_shared *self, const struct layout_seam_shared *other) {
    return self->value == other->value
           || computed_style_equal(layout_seam_shared_get(self), layout_seam_shared_get(other));
}

// layout_seam.rs:461-463
const struct modes *shown_modes_deref(const struct shown_modes *self) {
    return &self->modes;
}

// layout_seam.rs:508-510
void layout_seam_reclaim_pool(const struct layout_seam *self) {
    (void)self;
}

// layout_seam.rs:512-520
void layout_seam_clear_mount_memo(struct layout_seam *self) {
    if (!self->has_mount_memo)
        return;
    EACH (kept, self->styles) {
        kept->memo = (struct layout_seam_mount_key_option){};
    }
    self->has_mount_memo = false;
}

// layout_seam.rs:521-524
static void layout_seam_reset_turn(struct layout_seam *self) {
    layout_seam_clear_mount_memo(self);
    self->needs_flush = false;
}

// layout_seam.rs:525-535
void layout_seam_begin(struct layout_seam *self, struct layout_driver *driver) {
    layout_seam_reset_turn(self);
    if (driver)
        driver->begin(driver->self);
}

// layout_seam.rs:536-541
void layout_seam_commit(struct layout_seam *self, struct layout_driver *driver) {
    layout_seam_reset_turn(self);
    if (driver) {
        while (!driver->commit(driver->self)) {
        }
    }
}

// layout_seam.rs:550-555
static void layout_seam_count_rollback(struct layout_seam *self, uint64_t _n) {
    (void)self;
    (void)_n;
}

// layout_seam.rs:556-566
void layout_seam_rollback(struct layout_seam *self, struct layout_driver *driver) {
    layout_seam_reset_turn(self);
    if (!driver)
        return;
    struct u64_option replayed = {};
    while (!replayed.some)
        replayed = driver->rollback(driver->self);
    layout_seam_count_rollback(self, replayed.value);
}

// layout_seam.rs:579-587
bool layout_seam_rollback_row(struct layout_seam *self, uint32_t slot, struct u32_layout_row_pair_option old,
                              struct core_fault *error) {
    struct u32_layout_row_pair_option *place =
        core_slot_pages_u32_layout_row_pair_option_get_mut(&self->rows.rows, slot);
    if (!place) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    *place = old;
    layout_seam_count_rollback(self, 1);
    return true;
}

// layout_seam.rs:588-592
bool layout_seam_rollback_page(struct layout_seam *self, uint32_t slot, struct core_fault *error) {
    if (!core_slot_pages_u32_layout_row_pair_option_discard_page(&self->rows.rows, slot, error))
        return false;
    layout_seam_count_rollback(self, 1);
    return true;
}

// layout_seam.rs:602-604
bool layout_seam_parent(const struct layout_seam *self, struct slot_id id, struct slot_id_option *out, struct core_fault *error) {
    const struct layout_row *row;
    if (!layout_seam_row(self, id, &row, error))
        return false;
    *out = row->parent;
    return true;
}

// layout_seam.rs:605-618
struct layout_output_extended_option_pair_option layout_seam_output_and_extended(const struct layout_seam *self, struct slot_id id, struct border_paint (*borders)(const struct computed_style *)) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row)
        return (struct layout_output_extended_option_pair_option){};
    const struct computed_style *style = layout_seam_shared_get(&row->style);
    struct layout_output output = layout_seam_row_output(self, row, style);
    struct extended_option extended = layout_row_extended_with_style(row, style, borders, self->body);
    return (struct layout_output_extended_option_pair_option){true, {output, extended}};
}

// layout_seam.rs:619-624
struct layout_output_option layout_seam_output(const struct layout_seam *self, struct slot_id id) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row)
        return (struct layout_output_option){};
    return (struct layout_output_option){
        true, layout_seam_row_output(self, row, layout_seam_shared_get(&row->style))};
}

// layout_seam.rs:625-631
struct extended_option layout_seam_extended_with(const struct layout_seam *self, struct slot_id id, struct border_paint (*borders)(const struct computed_style *)) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row)
        return (struct extended_option){};
    return layout_row_extended(row, borders, self->body);
}

// layout_seam.rs:632-634
const struct computed_style *layout_seam_style(const struct layout_seam *self, struct slot_id id) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    return row ? layout_seam_shared_get(&row->style) : nullptr;
}

// layout_seam.rs:636-649
struct layout_seam_shared_option layout_seam_scan_style(struct layout_seam *self,
                                                        bool (*pred)(void *context, struct kept_style *),
                                                        void *context) {
    size_t len = self->styles.count, at = self->last;
    for (size_t n = 0; n < len; n++) {
        if (at >= len)
            at = 0;
        if (pred(context, &self->styles.at[at])) {
            self->last = (uint8_t)at;
            return (struct layout_seam_shared_option){true, {SHARE(self->styles.at[at].style.value)}};
        }
        at++;
    }
    return (struct layout_seam_shared_option){};
}

// The probe that `layout_seam_shared` gives `layout_seam_scan_style`: a kept style with the same
// hash and value takes the new mount key.
struct shared_probe {
    const struct computed_style *style;
    uint64_t hash;
    struct layout_seam_mount_key_option memo;
};

static bool shared_probe_held(void *context, struct kept_style *held) {
    struct shared_probe *probe = context;
    if (held->hash != probe->hash
        || !computed_style_equal(layout_seam_shared_get(&held->style), probe->style))
        return false;
    if (probe->memo.some)
        held->memo = probe->memo;
    return true;
}

// layout_seam.rs:656-701
bool layout_seam_shared(struct layout_seam *self, struct computed_style style,
                        struct layout_seam_mount_key_option memo, struct computed_style *retained,
                        struct txn_journal *j, struct layout_seam_shared *out, struct core_fault *error) {
    uint64_t hash = session_style_hash(&style);
    struct shared_probe probe = {&style, hash, memo};
    struct layout_seam_shared_option hit = layout_seam_scan_style(self, shared_probe_held, &probe);
    if (hit.some) {
        self->has_mount_memo |= memo.some;
        *out = hit.value;
        return true;
    }
    if (!txn_journal_reserve_one(j, error))
        return false;
    struct stored_style stored;
    if (!stored_style_new(style, retained, &stored, error))
        return false;
    struct layout_seam_shared shared = {BOX(stored)};
    if (memo.some)
        self->has_mount_memo = true;
    struct kept_style entry = {.style = {SHARE(shared.value)}, .hash = hash, .memo = memo};
    uint8_t at;
    struct layout_seam_shared_option replaced = {};
    if (self->styles.count == LAYOUT_SEAM_KEPT) {
        at = self->oldest;
        self->oldest = (uint8_t)((at + 1) % LAYOUT_SEAM_KEPT);
        struct kept_style prev = REPLACE(&self->styles.at[at], entry);
        replaced = (struct layout_seam_shared_option){true, prev.style};
    } else {
        PUSH(&self->styles, entry);
        at = (uint8_t)(self->styles.count - 1);
    }
    txn_journal_record(
        j, (struct journal_undo){.kind = JOURNAL_UNDO_STYLE, .style = {.id = at, .value = replaced}});
    self->last = at;
    *out = shared;
    return true;
}

// layout_seam.rs:703-716
void layout_seam_rollback_style(struct layout_seam *self, uint8_t at,
                                struct layout_seam_shared_option replaced) {
    if (replaced.some && at < self->styles.count) {
        struct kept_style *place = &self->styles.at[at];
        *place = (struct kept_style){
            .style = replaced.value,
            .hash = session_style_hash(layout_seam_shared_get(&replaced.value)),
            .memo = {},
        };
        self->oldest = at;
    } else if (at < self->styles.count) {
        self->styles.count = at;
    }
    layout_seam_clear_mount_memo(self);
}

// layout_seam.rs:717-723
bool layout_seam_require_container(const struct layout_seam *self, struct slot_id id, struct core_fault *error) {
    const struct layout_row *row;
    if (!layout_seam_row(self, id, &row, error))
        return false;
    if (layout_kind_is_leaf(row->kind) && !layout_kind_holds_unlaid(row->kind)) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    return true;
}

// layout_seam.rs:724-727
bool layout_seam_is_progress(const struct layout_seam *self, struct slot_id id) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    return row && (row->kind == LAYOUT_KIND_PROGRESS || row->kind == LAYOUT_KIND_PROGRESS_BAR);
}

// layout_seam.rs:728-731
bool layout_seam_is_text_paragraph(const struct layout_seam *self, struct slot_id id) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    return row && (row->kind == LAYOUT_KIND_TEXT || row->kind == LAYOUT_KIND_ABSENT_TEXT);
}

// layout_seam.rs:732-734
bool layout_seam_row(const struct layout_seam *self, struct slot_id id, const struct layout_row **out, struct core_fault *error) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    *out = row;
    return true;
}

// layout_seam.rs:735-737
bool layout_seam_log(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                     struct core_fault *error) {
    return txn_journal_before_layout(j, id, &self->rows, error);
}

// layout_seam.rs:738-741
bool layout_seam_edit(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                      struct layout_row **out, struct core_fault *error) {
    if (!layout_seam_log(self, id, j, error))
        return false;
    struct layout_row *row = paged_column_layout_row_get_mut(&self->rows, id);
    if (!row) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    *out = row;
    return true;
}

// layout_seam.rs:742-747
static void layout_seam_count_restyle(struct layout_seam *self) {
    (void)self;
}

// layout_seam.rs:1008-1013
void layout_seam_count_named_read(struct layout_seam *self) {
    (void)self;
}

// layout_seam.rs:1015-1020
void layout_seam_count_named_root_check(struct layout_seam *self) {
    (void)self;
}

// layout_seam.rs:1187-1200
static void layout_seam_record_flush_stats(struct layout_seam *self, struct driver_stats _stats) {
    (void)_stats;
    self->needs_flush = false;
}
