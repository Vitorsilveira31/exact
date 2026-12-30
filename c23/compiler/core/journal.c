// engine/core/src/journal.rs
#include "core.h"

// The pages of a journal's paged list: the first page holds FIRST entries, every later page PAGE.
enum { JOURNAL_PAGE_FIRST = 4, JOURNAL_PAGE = 16 };

static size_t journal_paged_u32_layout_row_pair_before_last(size_t pages);

static bool journal_out_of_bounds(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
    return false;
}

static uint32_t journal_page_size(size_t pages) {
    return pages == 1 ? JOURNAL_PAGE_FIRST : JOURNAL_PAGE;
}

// journal.rs:26-29
bool core_slot_pages_meta_restore(struct core_slot_pages_meta *self, uint32_t slot, struct meta old,
                                  struct core_fault *error) {
    struct meta *at = core_slot_pages_meta_get_mut(self, slot);
    if (!at)
        return journal_out_of_bounds(error);
    *at = old;
    return true;
}

// journal.rs:26-29
bool core_slot_pages_touch_stamp_restore(struct core_slot_pages_touch_stamp *self, uint32_t slot,
                                         struct touch_stamp old, struct core_fault *error) {
    struct touch_stamp *at = core_slot_pages_touch_stamp_get_mut(self, slot);
    if (!at)
        return journal_out_of_bounds(error);
    *at = old;
    return true;
}

// journal.rs:26-29
bool core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_restore(
    struct core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option *self, uint32_t slot,
    struct u32_scene_delta_text_properties_properties_pair_pair_option old, struct core_fault *error) {
    struct u32_scene_delta_text_properties_properties_pair_pair_option *at =
        core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_get_mut(self, slot);
    if (!at)
        return journal_out_of_bounds(error);
    *at = old;
    return true;
}

// journal.rs:86-88
struct journal_paged_u32_layout_row_pair journal_paged_u32_layout_row_pair_default(void) {
    return (struct journal_paged_u32_layout_row_pair){};
}

// journal.rs:93-98
static size_t journal_paged_u32_layout_row_pair_before_last(size_t pages) {
    return pages <= 1 ? 0 : JOURNAL_PAGE_FIRST + (pages - 2) * JOURNAL_PAGE;
}

// journal.rs:99-103
struct u32_layout_row_pair_list_list journal_paged_u32_layout_row_pair_pages(
    const struct journal_paged_u32_layout_row_pair *self) {
    if (!self->pages)
        return (struct u32_layout_row_pair_list_list){};
    // A slice of the pages: pushing to it would write into the journal's own directory.
    struct u32_layout_row_pair_list_list pages = self->pages->at[0];
    pages.room = 0;
    return pages;
}

// journal.rs:104-109
size_t journal_paged_u32_layout_row_pair_len(const struct journal_paged_u32_layout_row_pair *self) {
    struct u32_layout_row_pair_list_list pages = journal_paged_u32_layout_row_pair_pages(self);
    struct u32_layout_row_pair_list *last = LAST(pages);
    return last ? journal_paged_u32_layout_row_pair_before_last(pages.count) + last->count : 0;
}

// journal.rs:110-126
bool journal_paged_u32_layout_row_pair_reserve_one(struct journal_paged_u32_layout_row_pair *self,
                                                   struct core_fault *error) {
    (void)error;
    if (!self->pages)
        self->pages = NEW(struct u32_layout_row_pair_list_list_x1);
    struct u32_layout_row_pair_list_list *pages = &self->pages->at[0];
    struct u32_layout_row_pair_list *last = LAST(*pages);
    if (!last || last->count == journal_page_size(pages->count)) {
        // The page is given its whole room now, so its entries never move when the directory grows.
        struct u32_layout_row_pair_list page = {};
        list_grow((void **)&page.at, &page.room, 0, journal_page_size(pages->count + 1), sizeof *page.at);
        PUSH(pages, page);
    }
    return true;
}

// journal.rs:128-131
void journal_paged_u32_layout_row_pair_push(struct journal_paged_u32_layout_row_pair *self,
                                            struct u32_layout_row_pair entry) {
    struct u32_layout_row_pair_list *page = LAST(self->pages->at[0]);
    PUSH(page, entry);
}

// journal.rs:132-138
struct u32_layout_row_pair_option journal_paged_u32_layout_row_pair_pop(
    struct journal_paged_u32_layout_row_pair *self) {
    if (!self->pages)
        return (struct u32_layout_row_pair_option){};
    struct u32_layout_row_pair_list_list *pages = &self->pages->at[0];
    if (pages->count > 1 && LAST(*pages)->count == 0)
        pages->count--;
    struct u32_layout_row_pair_list *page = LAST(*pages);
    if (!page)
        return (struct u32_layout_row_pair_option){};
    struct u32_layout_row_pair *entry = POP(page);
    return entry ? (struct u32_layout_row_pair_option){true, *entry} : (struct u32_layout_row_pair_option){};
}

// journal.rs:142-151
void journal_paged_u32_layout_row_pair_truncate(struct journal_paged_u32_layout_row_pair *self, size_t len) {
    if (!self->pages)
        return;
    struct u32_layout_row_pair_list_list *pages = &self->pages->at[0];
    size_t kept_after_first = len > JOURNAL_PAGE_FIRST ? len - JOURNAL_PAGE_FIRST : 0;
    size_t pages_kept = 1 + (kept_after_first + JOURNAL_PAGE - 1) / JOURNAL_PAGE;
    if (pages_kept < pages->count)
        pages->count = (uint32_t)pages_kept;
    size_t before = journal_paged_u32_layout_row_pair_before_last(pages->count);
    struct u32_layout_row_pair_list *last = LAST(*pages);
    if (last) {
        size_t kept = len > before ? len - before : 0;
        if (kept < last->count)
            last->count = (uint32_t)kept;
    }
}

// journal.rs:152-158
void journal_paged_u32_layout_row_pair_shrink_idle(struct journal_paged_u32_layout_row_pair *self) {
    (void)self;
}

// journal.rs:161-163
void txn_journal_begin(struct txn_journal *self, struct dedup_stamp turn) {
    self->stamp = (struct touch_stamp){turn, 0};
}

// journal.rs:164-166
struct touch_stamp txn_journal_stamp(const struct txn_journal *self) {
    return self->stamp;
}

// journal.rs:167-178
bool txn_journal_before_cell(struct txn_journal *self, struct demand_cell_id id, struct cell_state old,
                             struct touch_stamp previous, struct core_fault *error) {
    TRY(txn_journal_reserve_one(self, error));
    PUSH(&self->cells, old);
    txn_journal_record(self, (struct journal_undo){JOURNAL_UNDO_DEMAND, .demand = {id, previous}});
    return true;
}

// journal.rs:179-181
bool txn_journal_reserve_one(struct txn_journal *self, struct core_fault *error) {
    (void)self;
    (void)error;
    return true;
}

// journal.rs:182-184
void txn_journal_record(struct txn_journal *self, struct journal_undo undo) {
    PUSH(&self->records, undo);
}

// journal.rs:185-192
bool txn_journal_before_heads(struct txn_journal *self, struct heads old, struct core_fault *error) {
    if (!touch_stamp_equal(self->head_mark, self->stamp)) {
        TRY(txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_HEADS, .heads = {old, self->head_mark}},
                             error));
        self->head_mark = self->stamp;
    }
    return true;
}

// journal.rs:195-200
// A caller can inspect a refused turn before replay. Its partially edited
// order is no longer readable; the retained collection is.
const struct keyed_collections *txn_journal_original_keyed(const struct txn_journal *self) {
    EACH (undo, self->records)
        if (undo->kind == JOURNAL_UNDO_KEYED)
            return &undo->keyed.first;
    return nullptr;
}

// journal.rs:201-208
bool txn_journal_before_keyed(struct txn_journal *self, const struct keyed_collections *old,
                              struct core_fault *error) {
    if (!touch_stamp_equal(self->keyed_mark, self->stamp)) {
        TRY(txn_journal_push(self,
                             (struct journal_undo){JOURNAL_UNDO_KEYED,
                                                   .keyed = {keyed_collections_clone(old), self->keyed_mark}},
                             error));
        self->keyed_mark = self->stamp;
    }
    return true;
}

// journal.rs:210-218
bool txn_journal_binding_removed(struct txn_journal *self, uint64_t key, struct demand_cell_id_list entry,
                                 struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_BINDING, .binding = {key, entry}},
                            error);
}

// journal.rs:219-227
bool txn_journal_first(struct core_slot_pages_touch_stamp *marks, uint32_t slot, struct touch_stamp stamp,
                       struct touch_stamp **out, struct core_fault *error) {
    TRY(core_slot_pages_touch_stamp_ensure(marks, slot, error));
    struct touch_stamp *mark = core_slot_pages_touch_stamp_get_mut(marks, slot);
    if (!mark)
        return journal_out_of_bounds(error);
    *out = touch_stamp_equal(*mark, stamp) ? nullptr : mark;
    return true;
}

// journal.rs:228-235
bool txn_journal_before_meta(struct txn_journal *self, uint32_t slot, struct meta old,
                             struct core_fault *error) {
    struct touch_stamp *mark = nullptr;
    TRY(txn_journal_first(&self->meta_marks, slot, self->stamp, &mark, error));
    if (mark) {
        txn_journal_record(self, (struct journal_undo){JOURNAL_UNDO_META, .meta = {slot, old, *mark}});
        *mark = self->stamp;
    }
    return true;
}

// journal.rs:249-253
bool txn_journal_push(struct txn_journal *self, struct journal_undo undo, struct core_fault *error) {
    TRY(txn_journal_reserve_one(self, error));
    txn_journal_record(self, undo);
    return true;
}

// journal.rs:254-256
bool txn_journal_before_body(struct txn_journal *self, struct body_font old, struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_BODY, .body = old}, error);
}

// journal.rs:257-259
bool txn_journal_before_insets(struct txn_journal *self, struct i32_x4 values, struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_INSETS, .insets = values}, error);
}

// journal.rs:260-264
bool txn_journal_before_layout_env(struct txn_journal *self, struct env_layout_env env,
                                   struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_LAYOUT_ENV, .layout_env = BOX(env)},
                            error);
}

// journal.rs:265-267
bool txn_journal_before_font_viewport(struct txn_journal *self, struct f32_x2 old, struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_FONT_VIEWPORT, .font_viewport = old},
                            error);
}

// journal.rs:269-271
bool txn_journal_before_modes(struct txn_journal *self, struct modes old, struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_MODES, .modes = BOX(old)}, error);
}

// journal.rs:274-281
bool txn_journal_before_dial(struct txn_journal *self, uint32_t slot, bool paint, uint8_t dials,
                             struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_DIAL, .dial = {slot, paint, dials}},
                            error);
}

// journal.rs:282-289
bool txn_journal_before_inset_reader(struct txn_journal *self, struct slot_id id, uint8_t before,
                                     uint8_t after, struct core_fault *error) {
    return txn_journal_push(
        self, (struct journal_undo){JOURNAL_UNDO_INSET_READER, .inset_reader = {id, before, after}}, error);
}

// journal.rs:291-293
bool txn_journal_before_named(struct txn_journal *self, uint32_t slot, struct core_fault *error) {
    return txn_journal_push(self, (struct journal_undo){JOURNAL_UNDO_NAMED, .named = slot}, error);
}

// journal.rs:294-298
bool txn_journal_node_touched(const struct txn_journal *self, uint32_t slot) {
    struct touch_stamp_option mark = core_slot_pages_touch_stamp_get(&self->node_marks, slot);
    return mark.some && dedup_stamp_equal(mark.value.turn, self->stamp.turn);
}

// journal.rs:302-313
// A text write also stages a node write. Only a later box change needs a
// full preimage and a layout visit. Record offsets fit in isize, so their
// complements never name a real savepoint.
bool txn_journal_before_layout_text(struct txn_journal *self, struct slot_id id,
                                    const struct scene_delta_text *text, struct core_fault *error) {
    struct touch_stamp *mark = nullptr;
    TRY(txn_journal_first(&self->layout_marks, id.slot, self->stamp, &mark, error));
    if (mark) {
        struct touch_stamp stamp = self->stamp;
        stamp.watermark = ~stamp.watermark;
        if (!touch_stamp_equal(*mark, stamp)) {
            txn_journal_record(
                self, (struct journal_undo){JOURNAL_UNDO_LAYOUT_TEXT,
                                            .layout_text = {id, *mark, scene_delta_text_clone(text)}});
            *mark = stamp;
        }
    }
    return true;
}

// journal.rs:314-343
bool txn_journal_before_layout(struct txn_journal *self, struct slot_id id,
                               struct paged_column_layout_row *rows, struct core_fault *error) {
    uint32_t slot = id.slot;
    struct touch_stamp *mark = nullptr;
    TRY(txn_journal_first(&self->layout_marks, slot, self->stamp, &mark, error));
    if (!mark)
        return true;
    if (!core_slot_pages_u32_layout_row_pair_option_get_mut(&rows->rows, slot)) {
        TRY(core_slot_pages_u32_layout_row_pair_option_ensure(&rows->rows, slot, error));
        txn_journal_record(self, (struct journal_undo){JOURNAL_UNDO_LAYOUT_PAGE, .layout_page = slot});
    }
    // Each list has its room reserved before an element is written into it.
    struct u32_layout_row_pair_option_option now =
        core_slot_pages_u32_layout_row_pair_option_get(&rows->rows, slot);
    bool stood = now.some && now.value.some;
    if (stood) {
        TRY(journal_paged_u32_layout_row_pair_reserve_one(&self->layout_preimages, error));
        struct layout_row copy;
        TRY(layout_row_try_copy(&now.value.value.second, &copy, error));
        journal_paged_u32_layout_row_pair_push(&self->layout_preimages,
                                               (struct u32_layout_row_pair){now.value.value.first, copy});
    }
    PUSH(&self->layout_rows, ((struct slot_id_bool_pair){id, stood}));
    txn_journal_record(self, (struct journal_undo){JOURNAL_UNDO_LAYOUT, .layout = {slot, *mark}});
    *mark = self->stamp;
    return true;
}

// journal.rs:344-346
size_t txn_journal_layout_rows_len(const struct txn_journal *self) {
    return self->layout_rows.count;
}

// journal.rs:347-349
struct slot_id txn_journal_layout_row_id(const struct txn_journal *self, size_t index) {
    if (index >= self->layout_rows.count)
        panic(format("index out of bounds: the len is {} but the index is {}",
                     (size_t)self->layout_rows.count, index));
    return self->layout_rows.at[index].first;
}

// journal.rs:350-352
size_t txn_journal_records_len(const struct txn_journal *self) {
    return self->records.count;
}

// journal.rs:356-377
bool txn_journal_before_node(struct txn_journal *self, uint32_t slot,
                             struct paged_column_scene_delta_text_properties_properties_pair *nodes,
                             bool *out, struct core_fault *error) {
    struct touch_stamp *mark = nullptr;
    TRY(txn_journal_first(&self->node_marks, slot, self->stamp, &mark, error));
    if (!mark) {
        *out = false;
        return true;
    }
    if (!core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_get_mut(&nodes->rows,
                                                                                             slot)) {
        TRY(core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_ensure(&nodes->rows,
                                                                                               slot, error));
        txn_journal_record(self, (struct journal_undo){JOURNAL_UNDO_NODE_PAGE, .node_page = slot});
    }
    struct u32_scene_delta_text_properties_properties_pair_pair_option_option now =
        core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_get(&nodes->rows, slot);
    struct u32_scene_delta_text_properties_properties_pair_pair_option old =
        now.some ? now.value : (struct u32_scene_delta_text_properties_properties_pair_pair_option){};
    txn_journal_record(
        self,
        (struct journal_undo){
            JOURNAL_UNDO_NODE,
            .node = {slot, u32_scene_delta_text_properties_properties_pair_pair_option_clone(old), *mark}});
    *mark = self->stamp;
    *out = true;
    return true;
}
