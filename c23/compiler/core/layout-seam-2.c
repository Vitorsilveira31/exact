// engine/core/src/layout_seam.rs
#include "core.h"

#include <string.h>

static bool layout_seam_apply_delta(struct paged_column_layout_row *rows, struct txn_journal *j,
                                    struct layout_delta delta, struct core_fault *error);

static bool slot_in_list(struct slot_id_list list, struct slot_id id) {
    EACH (item, list) {
        if (slot_id_equal(*item, id))
            return true;
    }
    return false;
}

// The predicate of `scan_style(|h| h.memo == Some(mount_key))`.
static bool memo_is_key(void *context, struct kept_style *h) {
    const struct layout_seam_mount_key *key = context;
    return h->memo.some && layout_seam_mount_key_equal(h->memo.value, *key);
}

// layout_seam.rs:748-886
bool layout_seam_mount(struct layout_seam *self, struct slot_id id, struct unstyled new,
                       struct slice text_str, struct slot_id_option peer, struct txn_journal *j,
                       struct layout_driver *driver, struct core_fault *error) {
    struct slot_id_option parent = new.parent;
    enum layout_kind kind = new.kind;
    struct constraints space = new.space;
    struct style_site site = new.site;
    struct inline_style inline_ = new.inline_;
    struct scene_delta_text text = new.text;
    struct selector_state state = {};
    struct slot_id_option prev = {};
    struct layout_seam_shared_option ready = {};
    if (parent.some) {
        const struct layout_row *parent_row;
        TRY(layout_seam_row(self, parent.value, &parent_row, error));
        if (!layout_kind_accepts_child(parent_row->kind, kind)) {
            *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
            return false;
        }
        prev = compact_slot_get(parent_row->last);
        bool ignored;
        TRY(style_site_last(&site, &state, true, &ignored, error));
        // The previous sibling may still have the last-child style the new box needs.
        if (!inline_style_is_empty(&inline_) && peer.some)
            ready = layout_seam_peer_style(self, peer.value, parent, kind, &site, &state, &inline_);
        if (prev.some) {
            struct layout_row *row;
            TRY(layout_seam_edit(self, prev.value, j, &row, error));
            row->next = (struct slot_id_option){true, id};
            bool changed;
            TRY(style_site_last(&row->site, &row->state, false, &changed, error));
            if (changed)
                TRY(layout_seam_restyle(self, prev.value, j, driver, error));
        }
        struct layout_row *parent_edit;
        TRY(layout_seam_edit(self, parent.value, j, &parent_edit, error));
        if (compact_slot_is_none(parent_edit->first))
            parent_edit->first = compact_slot_some(id);
        parent_edit->last = compact_slot_some(id);
    }
    // The mount key describes a box before any inline declarations.
    size_t parent_style = 0;
    if (parent.some) {
        const struct layout_row *found = paged_column_layout_row_get(&self->rows, parent.value);
        if (found)
            parent_style = layout_seam_shared_ptr_key(&found->style);
    }
    struct layout_seam_mount_key mount_key = {
        .site = style_site_ptr_key(&site),
        .parent_style = parent_style,
        .kind = kind,
        .is_last = parent.some,
    };
    struct layout_seam_shared_option memo_hit = {};
    if (self->has_mount_memo && inline_style_is_empty(&inline_))
        memo_hit = layout_seam_scan_style(self, memo_is_key, &mount_key);
    if (!memo_hit.some)
        memo_hit = ready;
    struct layout_seam_shared style;
    bool named;
    uint16_t inherits;
    if (memo_hit.some) {
        style = memo_hit.value;
        const struct computed_style *hit = layout_seam_shared_get(&style);
        if (self->insets)
            TRY(insets_mark(self->insets, id, NULL, hit, j, error));
        named = hit->named;
        inherits = hit->inherits;
    } else {
        const struct computed_style *parent_style_value =
            parent.some ? layout_seam_style(self, parent.value) : NULL;
        struct computed_style computed = {};
        TRY(style_site_compute(&site, &state, &inline_, parent_style_value, layout_seam_column(self), kind,
                               self->body, &self->token_work, self->insets, self->border_grid, &computed,
                               error));
        TRY(modes_resolve(&self->modes->modes, &computed, parent_style_value, error));
        struct layout_seam_mount_key_option cacheable = {inline_style_is_empty(&inline_), mount_key};
        named = computed.named;
        inherits = computed.inherits;
        if (self->insets)
            TRY(insets_mark(self->insets, id, NULL, &computed, j, error));
        TRY(layout_seam_shared(self, computed, cacheable, NULL, j, &style, error));
    }
    struct constraints_option root_space = {!parent.some, space};
    if (driver) {
        const struct computed_style *current = layout_seam_shared_get(&style);
        bool done = false;
        while (!done)
            TRY(driver->mount(driver->self, id, parent, kind, current, text_str, root_space, &done, error));
    }
    TRY(layout_seam_log(self, id, j, error));
    TRY(layout_seam_depends(self, id, false, named, j, error));
    struct layout_row row = {
#if EXACT_MARKDOWN_RUNS
        .markdown = false,
#endif
#if EXACT_INLINE_ATOMS
        .atoms = NULL,
#endif
        .formatted_time = false,
        .reads_body = false,
        .dial = 0,
        .kind = kind,
        .text = text,
        .site = site,
        .state = state,
        .style = style,
        .inline_ = inline_,
        .parent = parent,
        .first = COMPACT_SLOT_NONE,
        .last = COMPACT_SLOT_NONE,
        .prev = prev,
        .next = {},
        .subscribers = {},
        .inherit_prev = COMPACT_SLOT_NONE,
        .inherit_next = COMPACT_SLOT_NONE,
        .space = space,
#if EXACT_TYPOGRAPHY
        .content_baseline = 0,
#endif
        .shrunk = 0,
        .rect = {},
        .baseline = 0,
        .interior = NULL,
        .room = {},
        .participates = false,
    };
    TRY(paged_column_layout_row_insert(&self->rows, id, row, error));
    TRY(layout_seam_subscribe(self, id, 0, inherits, j, error));
    TRY(layout_seam_sync_dial(self, id, j, error));
    TRY(layout_seam_sync_paragraph_runs(self, id, parent, j, driver, error));
    self->needs_flush = true;
    return true;
}

// layout_seam.rs:887-890
const struct scene_delta_text *layout_seam_current_text(const struct layout_seam *self, struct slot_id id) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row || !layout_kind_is_text(row->kind))
        return NULL;
    return &row->text;
}

struct set_text_call {
    struct slot_id id;
    struct layout_driver *driver;
};

// The closure of `text.with_str(|s| { while !d.set_text(id, s)? {} Ok(()) })`.
static bool set_text_part(void *context, struct slice s, struct core_fault *error) {
    struct set_text_call *call = context;
    bool done = false;
    while (!done)
        TRY(call->driver->set_text(call->driver->self, call->id, s, &done, error));
    return true;
}

// layout_seam.rs:891-915
bool layout_seam_set_text(struct layout_seam *self, struct slot_id id, const struct scene_delta_text *text,
                          struct txn_journal *j, struct layout_driver *driver, struct core_fault *error) {
    struct layout_row *row = paged_column_layout_row_get_mut(&self->rows, id);
    if (!row || !layout_kind_is_text(row->kind) || scene_delta_text_equal(&row->text, text))
        return true;
    TRY(txn_journal_before_layout_text(j, id, &row->text, error));
    row->text = scene_delta_text_clone(text);
    if (driver) {
        struct set_text_call call = {id, driver};
        TRY(scene_delta_text_with_str_unit_core_fault_result(text, set_text_part, &call, error));
    }
    TRY(layout_seam_sync_paragraph_runs(self, id, (struct slot_id_option){}, j, driver, error));
    self->needs_flush = true;
    return true;
}

// layout_seam.rs:916-928
bool layout_seam_last(struct layout_seam *self, struct slot_id id, bool on, struct txn_journal *j,
                      struct layout_driver *driver, struct core_fault *error) {
    struct layout_row *row;
    TRY(layout_seam_edit(self, id, j, &row, error));
    bool changed;
    TRY(style_site_last(&row->site, &row->state, on, &changed, error));
    if (changed)
        TRY(layout_seam_restyle(self, id, j, driver, error));
    return true;
}

// layout_seam.rs:930-963
bool layout_seam_set_body(struct layout_seam *self, struct slot_id_list roots, struct body_font body,
                          struct txn_journal *j, struct layout_driver *driver, struct core_fault *error) {
    if (body_font_equal(body, self->body))
        return true;
    TRY(txn_journal_before_body(j, self->body, error));
    self->body = body;
    if (driver) {
        bool changed;
        TRY(driver->set_root_font(driver->self, body, &changed, error));
        self->needs_flush |= changed;
    }
    layout_seam_clear_mount_memo(self);
    EACH (root, roots) {
        TRY(layout_seam_restyle(self, *root, j, driver, error));
    }
    if (self->insets) {
        struct slot_id_list readers = {};
        TRY(insets_root_font_readers(self->insets, &readers, error));
        EACH (reader, readers) {
            if (!slot_in_list(roots, *reader))
                TRY(layout_seam_restyle(self, *reader, j, driver, error));
        }
    }
    // The marked boxes are the link's to visit: a session without it has none.
    if (self->named)
        TRY(named_held_restyle(self->named, self, roots, j, driver, error));
    return true;
}

// layout_seam.rs:967-989
bool layout_seam_set_modes(struct layout_seam *self, struct modes modes, struct txn_journal *j,
                           struct layout_driver *driver, struct core_fault *error) {
    if (modes_equal(&modes, &self->modes->modes))
        return true;
    bool roots_only = value_style_value_list_equal(modes.inks, self->modes->modes.inks)
                      && modes.bits == self->modes->modes.bits;
    struct modes old = REPLACE(&self->modes->modes, modes);
    TRY(txn_journal_before_modes(j, old, error));
    layout_seam_clear_mount_memo(self);
    struct slot_id_list boxes = {};
    EACH (pair, paged_column_layout_row_iter(&self->rows)) {
        if (!roots_only || !pair->second->parent.some)
            PUSH(&boxes, pair->first);
    }
    EACH (id, boxes) {
        TRY(layout_seam_restyle(self, *id, j, driver, error));
        TRY(layout_seam_sync_dial(self, *id, j, error));
    }
    return true;
}

// layout_seam.rs:991-993
struct font_column layout_seam_column(const struct layout_seam *self) {
    return font_column_held(self->column, self->named);
}

// layout_seam.rs:996-1002
void layout_seam_link(struct layout_seam *self, struct font_column column, const struct named_named *styles) {
    self->column = (uint8_t)font_column_index(column);
    layout_seam_clear_mount_memo(self);
    if (styles && !self->named)
        self->named = styles->hold(styles);
}

// layout_seam.rs:1004-1006
const struct named_named *layout_seam_names(const struct layout_seam *self) {
    return self->named ? named_held_link(self->named) : NULL;
}

// layout_seam.rs:1024-1036
bool layout_seam_depends(struct layout_seam *self, struct slot_id id, bool was, bool is,
                         struct txn_journal *j, struct core_fault *error) {
    if (was == is)
        return true;
    if (!self->named) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    return named_held_mark(self->named, id.slot, is, j, error);
}

// layout_seam.rs:1039-1043
void layout_seam_mark_named(struct layout_seam *self, uint32_t slot) {
    if (self->named)
        named_held_toggle(self->named, slot);
}

// layout_seam.rs:1044-1051
bool layout_seam_restyle(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                         struct layout_driver *driver, struct core_fault *error) {
    return layout_seam_restyle_from(self, id, (struct layout_seam_shared_option){}, j, driver, error);
}

// layout_seam.rs:1052-1138
bool layout_seam_restyle_from(struct layout_seam *self, struct slot_id id,
                              struct layout_seam_shared_option ready, struct txn_journal *j,
                              struct layout_driver *driver, struct core_fault *error) {
    layout_seam_clear_mount_memo(self);
    struct slot_id_option next = {true, id};
    struct slot_id_list todo = {};
    for (;;) {
        struct slot_id current;
        if (next.some) {
            current = next.value;
            next = (struct slot_id_option){};
        } else {
            struct slot_id *popped = POP(&todo);
            if (!popped)
                break;
            current = *popped;
        }
        const struct layout_row *row;
        TRY(layout_seam_row(self, current, &row, error));
        bool reads_body = row->reads_body;
        if (reads_body)
            TRY(layout_seam_log(self, current, j, error));
        struct layout_seam_shared_option shared = TAKE(&ready);
        TRY(layout_seam_row(self, current, &row, error));
        const struct computed_style *borrowed = shared.some ? layout_seam_shared_get(&shared.value) : NULL;
        struct computed_style fresh = {};
        const struct computed_style *new_style = borrowed;
        if (!borrowed) {
            const struct computed_style *parent_style =
                row->parent.some ? layout_seam_style(self, row->parent.value) : NULL;
            TRY(style_site_compute(&row->site, &row->state, &row->inline_, parent_style,
                                   layout_seam_column(self), row->kind, self->body, &self->token_work,
                                   self->insets, self->border_grid, &fresh, error));
            TRY(modes_resolve(&self->modes->modes, &fresh, parent_style, error));
            new_style = &fresh;
        }
        const struct computed_style *old = layout_seam_shared_get(&row->style);
        if (computed_style_equal(new_style, old))
            continue;
        bool relayout = !computed_style_layout_equal(new_style, old);
        uint16_t changes = computed_style_inherited_changes(new_style, old);
        uint16_t was_inherits = old->inherits;
        bool was_named = old->named;
        if (changes != 0)
            TRY(layout_seam_enqueue_readers(self, &row->subscribers, changes, &todo, error));
        if (self->insets) {
            const struct layout_row *current_row = paged_column_layout_row_get(&self->rows, current);
            if (!current_row) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
                return false;
            }
            TRY(insets_mark(self->insets, current, layout_seam_shared_get(&current_row->style), new_style, j,
                            error));
        }
        TRY(layout_seam_subscribe(self, current, was_inherits, new_style->inherits, j, error));
        if (!reads_body)
            TRY(layout_seam_depends(self, current, was_named, new_style->named, j, error));
        struct computed_style *retained = NULL;
        if (driver && relayout)
            TRY(driver->set_and_retain_style(driver->self, current, new_style, &retained, error));
        struct layout_seam_shared next_style;
        if (shared.some)
            next_style = shared.value;
        else
            TRY(layout_seam_shared(self, fresh, (struct layout_seam_mount_key_option){}, retained, j,
                                   &next_style, error));
        struct layout_row *edited;
        TRY(layout_seam_edit(self, current, j, &edited, error));
        edited->style = next_style;
        TRY(layout_seam_sync_dial(self, current, j, error));
        const struct layout_row *now;
        TRY(layout_seam_row(self, current, &now, error));
        // The share by which its runs shrink depends on the paragraph's own size too.
        if (relayout && now->shrunk != 0)
            TRY(layout_seam_touch_runs(&self->rows, j, current, error));
        self->needs_flush |= relayout;
        TRY(layout_seam_sync_paragraph_runs(self, current, (struct slot_id_option){}, j, driver, error));
    }
    return true;
}

// layout_seam.rs:1139-1186
static bool layout_seam_apply_delta(struct paged_column_layout_row *rows, struct txn_journal *j,
                                    struct layout_delta delta, struct core_fault *error) {
    const struct layout_row *cur = paged_column_layout_row_get(rows, delta.id);
    if (!cur)
        return true;
    // A text's first line is published beside its box: a baseline that moves
    // inside a box whose own baseline is held at its height is a change.
#if EXACT_TYPOGRAPHY
    bool first_line = cur->content_baseline == float_bits(points(delta.first_line));
#else
    bool first_line = true;
#endif
    first_line = first_line && cur->shrunk == delta.shrunk;
    struct layout_interior_option cur_interior =
        cur->interior ? (struct layout_interior_option){true, cur->interior->at[0]}
                      : (struct layout_interior_option){};
    if (layout_seam_rect_equal(cur->rect, delta.rect) && cur->baseline == delta.baseline
        && cur->participates == delta.participates
        && layout_interior_option_equal(cur_interior, delta.interior) && first_line)
        return true;
    struct layout_interior_x1 *new_interior = NULL;
    if (!cur->interior && delta.interior.some)
        TRY(slot_try_box_layout_interior(delta.interior.value, &new_interior, error));
    TRY(txn_journal_before_layout(j, delta.id, rows, error));
    struct layout_row *r = paged_column_layout_row_get_mut(rows, delta.id);
    if (!r) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    r->rect = delta.rect;
    r->baseline = delta.baseline;
    r->participates = delta.participates;
    if (new_interior)
        r->interior = new_interior;
    else if (delta.interior.some)
        r->interior->at[0] = delta.interior.value;
    else
        r->interior = NULL;
#if EXACT_TYPOGRAPHY
    r->content_baseline = float_bits(points(delta.first_line));
#endif
    int32_t previous_shrunk = r->shrunk;
    r->shrunk = delta.shrunk;
    if (previous_shrunk != delta.shrunk)
        TRY(layout_seam_touch_runs(rows, j, delta.id, error));
    return true;
}

struct flush_sink {
    struct paged_column_layout_row *rows;
    struct txn_journal *j;
};

// The closure of `|d| Self::apply_delta(rows, j, d)`. `flush_sync` passes its context after the callback.
static bool flush_apply_delta(void *context, struct layout_delta delta, struct core_fault *error) {
    struct flush_sink *sink = context;
    return layout_seam_apply_delta(sink->rows, sink->j, delta, error);
}

// layout_seam.rs:1201-1214
bool layout_seam_flush(struct layout_seam *self, struct txn_journal *j, struct layout_links *links,
                       struct core_fault *error) {
    if (!self->needs_flush)
        return true;
    if (!links->driver) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct flush_sink sink = {&self->rows, j};
    struct driver_stats stats = {};
    TRY(links->driver->flush_sync(links->driver->self, &links->text, flush_apply_delta, &sink, &stats,
                                  error));
    // The stats only feed the counters of a debug build, which is off: recording them clears the flag.
    self->needs_flush = false;
    return true;
}
