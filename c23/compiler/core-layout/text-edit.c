// engine/core-layout/src/text_edit.rs
#include "core-layout.h"

// The end of the first `at` bytes of `text`, moved back to a character boundary.
static uint32_t text_floor_boundary(struct slice text, uint32_t at) {
    if (at >= text.length)
        return text.length;
    while (at && ((unsigned char)text.at[at] & 0xC0) == 0x80)
        at--;
    return at;
}

// Appends `part` to the text, which has memory for all of its bytes.
static void text_copy_append(struct text_copy *self, struct slice part) {
    memcpy((char *)self->value.at + self->value.length, part.at, part.length);
    self->value.length += part.length;
}

// text_edit.rs:29-35
struct slice driver_text_deref(const struct driver_text *self) {
    switch (self->kind) {
    case DRIVER_TEXT_EMPTY:
        return (struct slice){};
    case DRIVER_TEXT_PLAIN:
        return self->plain;
    case DRIVER_TEXT_SUMMARIZED:
        return self->summarized->value;
    }
    UNREACHABLE("driver text kind");
}

// text_edit.rs:45-51
struct driver_text driver_text_from_owned(struct slice value) {
    if (!value.length)
        return (struct driver_text){.kind = DRIVER_TEXT_EMPTY};
    return (struct driver_text){.kind = DRIVER_TEXT_PLAIN, .plain = value};
}

// text_edit.rs:53-64
bool driver_text_summarize(const struct driver_text *self, struct layout_checkpoints *slices,
                           struct driver_text_option *out, struct core_fault *error) {
    if (self->kind != DRIVER_TEXT_PLAIN) {
        *out = (struct driver_text_option){};
        return true;
    }
    struct slice value = self->plain;
    struct text_copy copy = {};
    TRY(text_copy_new(value.length, true, &copy, error));
    for (;;) {
        layout_checkpoints_charge(slices);
        if (text_copy_advance(&copy, value)) {
            *out = (struct driver_text_option){true, text_copy_finish(copy)};
            return true;
        }
    }
}

// text_edit.rs:81-101
struct measurement_core_fault_result_option driver_text_measure(const struct driver_text *self,
                                                                const struct text_source *source,
                                                                struct measure_font font, int32_t width) {
    if (self->kind != DRIVER_TEXT_SUMMARIZED)
        return (struct measurement_core_fault_result_option){};
    const struct text_data *data = self->summarized;
    if (!data->lengths.count || !text_source_uses_default_grid(source))
        return (struct measurement_core_fault_result_option){};
    struct measurement measured = {};
    struct core_fault fault = {};
    bool ok =
        layout_seam_monospace_summarized(data->lengths, data->collapsed, font, width, &measured, &fault);
    struct measurement_core_fault_result result = {.ok = ok};
    if (ok)
        result.value = measured;
    else
        result.error = fault;
    return (struct measurement_core_fault_result_option){true, result};
}

// text_edit.rs:139-149
void histogram_push(struct histogram *self, struct slice part) {
    collapsed_push(&self->collapsed, part);
    struct slice rest = part;
    struct slice line = {}, tail = {};
    while (slice_split_once(rest, TEXT("\n"), &line, &tail)) {
        self->line_length += slice_characters(line);
        *size_size_map_entry(&self->pending, self->line_length, nullptr) += 1;
        self->line_length = 0;
        rest = tail;
    }
    self->line_length += slice_characters(rest);
}

// text_edit.rs:151-154
void histogram_finish_input(struct histogram *self) {
    *size_size_map_entry(&self->pending, self->line_length, nullptr) += 1;
    self->lengths = (struct size_size_pair_list){};
}

// text_edit.rs:156-164
bool histogram_compact(struct histogram *self) {
    for (int i = 0; i < 128; i++) {
        struct size_size_map_entry *first = FIRST(self->pending);
        if (!first)
            break;
        PUSH(&self->lengths, ((struct size_size_pair){first->key, first->value}));
        REMOVE(&self->pending, 0, 1);
    }
    return self->pending.count == 0;
}

// text_edit.rs:168-175
bool text_copy_new(size_t len, bool grid, struct text_copy *out, struct core_fault *error) {
    // Allocation cannot refuse here: the bytes of the text are reserved in one go.
    (void)error;
    *out = (struct text_copy){.value = {allocate(len), 0}, .histogram = {grid, {}}};
    return true;
}

// text_edit.rs:177-193
bool text_copy_advance(struct text_copy *self, struct slice value) {
    uint32_t start = self->value.length;
    if (start == value.length) {
        if (!self->histogram.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        return histogram_compact(&self->histogram.value);
    }
    size_t reach = (size_t)start + BYTES_PER_EDIT;
    uint32_t end = text_floor_boundary(value, reach < value.length ? (uint32_t)reach : value.length);
    struct slice part = slice_range(value, start, end);
    text_copy_append(self, part);
    if (self->histogram.some) {
        histogram_push(&self->histogram.value, part);
        if (end == value.length)
            histogram_finish_input(&self->histogram.value);
        return false;
    }
    return end == value.length;
}

// text_edit.rs:195-204
struct driver_text text_copy_finish(struct text_copy self) {
    if (!self.histogram.some)
        return driver_text_from_owned(self.value);
    struct histogram h = self.histogram.value;
    struct text_data data = {self.value, h.lengths, collapsed_length(h.collapsed)};
    return (struct driver_text){.kind = DRIVER_TEXT_SUMMARIZED, .summarized = BOX(data)};
}

// text_edit.rs:208-283
bool text_edit_poll(struct text_edit_option *pending, struct slice _call, struct slot_id _slot,
                    struct slice value, const struct driver_text *previous, bool grid,
                    struct driver_text_option_option *out, struct core_fault *error) {
    (void)_call;
    (void)_slot;
    if (!pending->some && value.length <= BYTES_PER_EDIT) {
        if (previous && slice_equal(driver_text_deref(previous), value)) {
            *out = (struct driver_text_option_option){true};
            return true;
        }
        *out = (struct driver_text_option_option){true, {true, driver_text_from_owned(value)}};
        return true;
    }
    if (!pending->some)
        *pending = (struct text_edit_option){true};
    struct text_edit *edit = &pending->value;
    if (!edit->copy) {
        struct slice old = previous ? driver_text_deref(previous) : (struct slice){};
        bool compare = previous && old.length == value.length;
        if (compare) {
            uint32_t start = (uint32_t)edit->compared;
            size_t reach = (size_t)start + BYTES_PER_EDIT;
            uint32_t end = reach < value.length ? (uint32_t)reach : value.length;
            if (slice_equal(slice_range(value, start, end), slice_range(old, start, end))) {
                edit->compared = end;
                if (end == value.length) {
                    *pending = (struct text_edit_option){};
                    *out = (struct driver_text_option_option){true};
                } else {
                    *out = (struct driver_text_option_option){};
                }
                return true;
            }
        }
        struct text_copy made = {};
        if (!text_copy_new(value.length, grid, &made, error)) {
            *pending = (struct text_edit_option){};
            return false;
        }
        edit->copy = BOX(made);
        if (compare) {
            *out = (struct driver_text_option_option){};
            return true;
        }
    }
    if (text_copy_advance(edit->copy, value)) {
        struct text_copy *copy = edit->copy;
        *pending = (struct text_edit_option){};
        *out = (struct driver_text_option_option){true, {true, text_copy_finish(*copy)}};
        return true;
    }
    *out = (struct driver_text_option_option){};
    return true;
}

// text_edit.rs:285-291
void text_edit_retire(struct text_edit self, const struct fragment_arena *arena) {
    // Releasing the values only gives their memory back.
    (void)self;
    (void)arena;
}

// text_edit.rs:297-324
bool core_layout_driver_summarize_measured_text(struct core_layout_driver *self,
                                                struct layout_checkpoints *slices, struct core_fault *error) {
    if (!text_source_uses_default_grid(self->measurer))
        return true;
    uint32_t count = self->releafed.count;
    for (uint32_t index = 0; index < count; index++) {
        layout_checkpoints_charge(slices);
        struct slot_id id = self->releafed.at[index];
        struct node_meta *meta =
            layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
        if (!meta)
            continue;
        if (meta->is_caption || !core_layout_driver_keeps_line_lengths(self, meta->kind, meta->style))
            continue;
        struct driver_text_option text = {};
        TRY(driver_text_summarize(&meta->text, slices, &text, error));
        if (!text.some)
            continue;
        if (!meta->key.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        struct node_key key = meta->key.value;
        struct measure_leaf *leaf =
            core_layout_driver_make_leaf(self, id, meta->kind, meta->style, &text.value, meta->markdown);
        core_layout_driver_save_meta(self, id);
        layout_job_txn_set_leaf(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)), key,
                                leaf);
        meta =
            layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
        meta->text = text.value;
    }
    return true;
}
