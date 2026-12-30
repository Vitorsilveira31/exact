// engine/core/src/layout_seam/dials.rs
#include "../core.h"

static bool layout_seam_mark_dial(struct layout_seam *self, uint32_t slot, bool paint, uint8_t reads,
                                  struct txn_journal *j, struct core_fault *error);
static struct dials_marks *layout_seam_dial_marks(struct layout_seam *self, bool paint);
static struct slot_id_list layout_seam_dial_readers(struct layout_seam *self, bool paint, uint8_t changed);

// dials.rs:13-15
uint8_t dials_dial_set(uint8_t dial) {
    return (uint8_t)(1u << (dial < 7 ? dial : 7));
}

// dials.rs:22-29
uint8_t dials_marks_of(const struct dials_marks *self, uint32_t slot) {
    uint32_t page = slot / 64;
    if (page >= self->value.count)
        return 0;
    const struct u64_x8 *words = &self->value.at[page];
    uint8_t set = 0;
    for (uint32_t dial = 0; dial < 8; dial++)
        if ((words->at[dial] >> (slot % 64)) & 1)
            set |= (uint8_t)(1u << dial);
    return set;
}

// dials.rs:30-37
void dials_marks_toggle(struct dials_marks *self, uint32_t slot, uint8_t dials) {
    uint32_t page = slot / 64;
    if (page >= self->value.count)
        return;
    struct u64_x8 *words = &self->value.at[page];
    for (uint32_t dial = 0; dial < 8; dial++)
        words->at[dial] ^= (uint64_t)((dials >> dial) & 1) << (slot % 64);
}

// dials.rs:50-56
bool layout_seam_sync_dial(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                           struct core_fault *error) {
    if (self->modes->modes.dialled.count == 0)
        return true;
    const struct layout_row *row;
    TRY(layout_seam_row(self, id, &row, error));
    uint8_t reads = modes_own_dialled(&self->modes->modes, layout_seam_shared_get(&row->style)->ink);
    return layout_seam_mark_dial(self, id.slot, false, reads, j, error);
}

// dials.rs:57-76
static bool layout_seam_mark_dial(struct layout_seam *self, uint32_t slot, bool paint, uint8_t reads,
                                  struct txn_journal *j, struct core_fault *error) {
    uint32_t page = slot / 64;
    struct dials_marks *marks = layout_seam_dial_marks(self, paint);
    if (reads != 0 && marks->value.count <= page) {
        // The pages grow by empty words up to this one; the arena does not refuse them.
        struct u64_x8 empty = {};
        while (marks->value.count <= page)
            PUSH(&marks->value, empty);
    }
    uint8_t changed = (uint8_t)(dials_marks_of(layout_seam_dial_marks(self, paint), slot) ^ reads);
    if (changed != 0) {
        TRY(txn_journal_before_dial(j, slot, paint, changed, error));
        layout_seam_toggle_dial(self, slot, paint, changed);
    }
    return true;
}

// dials.rs:77-83
static struct dials_marks *layout_seam_dial_marks(struct layout_seam *self, bool paint) {
    struct dials_readers *readers = &self->modes->readers;
    return paint ? &readers->paints : &readers->inks;
}

// dials.rs:85-87
void layout_seam_toggle_dial(struct layout_seam *self, uint32_t slot, bool paint, uint8_t dials) {
    dials_marks_toggle(layout_seam_dial_marks(self, paint), slot, dials);
}

// dials.rs:88-91
bool layout_seam_forget_dial(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                             struct core_fault *error) {
    TRY(layout_seam_mark_dial(self, id.slot, false, 0, j, error));
    return layout_seam_mark_dial(self, id.slot, true, 0, j, error);
}

// dials.rs:92-112
static struct slot_id_list layout_seam_dial_readers(struct layout_seam *self, bool paint, uint8_t changed) {
    struct slot_id_list readers = {};
    struct dials_marks *marks = layout_seam_dial_marks(self, paint);
    struct u64_x8_list pages = TAKE(&marks->value);
    EACH (words, pages) {
        uint32_t page = (uint32_t)(words - pages.at);
        uint64_t marked = 0;
        for (uint32_t dial = 0; dial < 8; dial++)
            if ((changed >> dial) & 1)
                marked |= words->at[dial];
        while (marked != 0) {
            uint32_t slot = page * 64 + (uint32_t)__builtin_ctzll(marked);
            marked &= marked - 1;
            struct u32_layout_row_pair_option_option entry =
                core_slot_pages_u32_layout_row_pair_option_get(&self->rows.rows, slot);
            if (entry.some && entry.value.some) {
                struct slot_id reader = {slot, entry.value.value.first};
                PUSH(&readers, reader);
            }
        }
    }
    marks->value = pages;
    return readers;
}

// dials.rs:117-119
void core_session_link_dial_paint(struct core_session *self,
                                  struct u32_u8_pair_option (*paint)(void *context, uint32_t,
                                                                     struct u32_option),
                                  void *context) {
    self->layout.modes->readers.link = paint;
    self->layout.modes->readers.link_context = context;
}

// dials.rs:123-133
bool core_turn_dial_paint(struct core_turn *self, struct slot_id id, struct u32_option declaration,
                          struct core_fault *error) {
    struct dials_readers *readers = &self->session->layout.modes->readers;
    if (!readers->link)
        return true;
    struct u32_u8_pair_option picked = readers->link(readers->link_context, id.slot, declaration);
    uint8_t reads = picked.some ? picked.value.second : 0;
    return core_turn_set_dial_paint(self, id, reads, error);
}

// dials.rs:135-141
struct set_dial_paint_args {
    struct slot_id id;
    uint8_t reads;
};

static bool core_turn_set_dial_paint_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct set_dial_paint_args *args = context;
    const struct layout_row *row;
    TRY(layout_seam_row(&s->layout, args->id, &row, error));
    return layout_seam_mark_dial(&s->layout, args->id.slot, true, args->reads, &s->scratch.journal, error);
}

bool core_turn_set_dial_paint(struct core_turn *self, struct slot_id id, uint8_t reads,
                              struct core_fault *error) {
    struct set_dial_paint_args args = {id, reads};
    return core_turn_stage_unit(self, core_turn_set_dial_paint_stage, &args, error);
}

// dials.rs:145-179
struct set_dials_args {
    struct modes modes;
    uint8_t changed;
    bool (*inks)(void *context, uint16_t);
    void *inks_context;
    bool (*paints)(void *context, uint32_t, const struct properties_properties *, uint8_t);
    void *paints_context;
};

static bool core_turn_set_dials_stage(void *context, struct core_session *s, struct core_fault *error) {
    struct set_dials_args *args = context;
    struct txn_journal *journal = &s->scratch.journal;
    struct layout_seam *layout = &s->layout;
    struct modes old = REPLACE(&layout->modes->modes, args->modes);
    TRY(txn_journal_before_modes(journal, old, error));
    layout_seam_clear_mount_memo(layout);
    struct slot_id_list inked = layout_seam_dial_readers(layout, false, args->changed);
    EACH (id, inked) {
        const struct layout_row *row;
        TRY(layout_seam_row(layout, *id, &row, error));
        if (args->inks(args->inks_context, layout_seam_shared_get(&row->style)->ink))
            TRY(layout_seam_restyle(layout, *id, journal, s->layout_links.driver, error));
    }
    struct slot_id_list painted = layout_seam_dial_readers(layout, true, args->changed);
    EACH (id, painted) {
        const struct layout_row *row;
        TRY(layout_seam_row(layout, *id, &row, error));
        uint8_t mode = layout_seam_shared_get(&row->style)->mode;
        struct slot_id_option parent = {};
        TRY(layout_seam_parent(layout, *id, &parent, error));
        struct u32_option declared = {};
        if (parent.some) {
            const struct keyed_collection *collection = keyed_collections_get(&s->keyed, parent.value);
            const struct keyed_row *keyed = collection ? keyed_collection_row(collection, *id) : nullptr;
            if (keyed)
                declared = keyed_row_declaration(keyed);
        }
        struct u32_u8_pair_option picked = {};
        if (layout->modes->readers.link)
            picked = layout->modes->readers.link(layout->modes->readers.link_context, id->slot, declared);
        if (!picked.some)
            continue;
        uint32_t declaration = picked.value.first;
        // A row that the turn mounts or writes to is published for that.
        const struct scene_delta_text_properties_properties_pair *node =
            paged_column_scene_delta_text_properties_properties_pair_get(&s->nodes, *id);
        if (node && args->paints(args->paints_context, declaration, &node->second, mode)) {
            struct layout_row *edited;
            TRY(layout_seam_edit(layout, *id, journal, &edited, error));
            edited->dial = edited->dial == 1 ? 2 : 1;
        }
    }
    return true;
}

bool core_turn_set_dials(struct core_turn *self, struct modes modes, uint8_t changed,
                         bool (*inks)(void *context, uint16_t), void *inks_context,
                         bool (*paints)(void *context, uint32_t, const struct properties_properties *,
                                        uint8_t),
                         void *paints_context, struct core_fault *error) {
    struct set_dials_args args = {modes, changed, inks, inks_context, paints, paints_context};
    return core_turn_stage_unit(self, core_turn_set_dials_stage, &args, error);
}
