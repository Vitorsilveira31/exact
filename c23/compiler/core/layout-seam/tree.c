// engine/core/src/layout_seam/tree.rs
#include "../core.h"

static bool layout_seam_link_neighbors(struct layout_seam *self, struct slot_id parent,
                                       struct slot_id_option prev, struct slot_id_option next,
                                       struct txn_journal *j, struct core_fault *error);
static bool layout_seam_detach_from_parent(struct layout_seam *self, struct slot_id_option parent,
                                           struct slot_id_option prev, struct slot_id_option next,
                                           struct txn_journal *j, struct layout_driver *driver,
                                           struct core_fault *error);
static bool layout_seam_promote_unmounted_child(struct layout_seam *self, struct slot_id c,
                                                struct txn_journal *j, struct layout_driver *driver,
                                                struct slot_id_option *out, struct core_fault *error);
static bool layout_seam_start_unmount(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                                      struct layout_driver *driver,
                                      struct slot_id_option_slot_id_option_pair_option *out,
                                      struct core_fault *error);
static bool layout_seam_finish_unmount(struct layout_seam *self, struct slot_id id,
                                       struct slot_id_option parent, struct txn_journal *j,
                                       struct layout_driver *driver, struct core_fault *error);

static bool stale_base(struct core_fault *error) {
    *error = (struct core_fault){CORE_FAULT_STALE_BASE};
    return false;
}

// tree.rs:6-24
static bool layout_seam_link_neighbors(struct layout_seam *self, struct slot_id parent,
                                       struct slot_id_option prev, struct slot_id_option next,
                                       struct txn_journal *j, struct core_fault *error) {
    struct layout_row *row;
    if (prev.some) {
        TRY(layout_seam_edit(self, prev.value, j, &row, error));
        row->next = next;
    } else {
        TRY(layout_seam_edit(self, parent, j, &row, error));
        row->first = compact_slot_from_option(next);
    }
    if (next.some) {
        TRY(layout_seam_edit(self, next.value, j, &row, error));
        row->prev = prev;
    } else {
        TRY(layout_seam_edit(self, parent, j, &row, error));
        row->last = compact_slot_from_option(prev);
    }
    return true;
}

// tree.rs:25-70
bool layout_seam_place_before(struct layout_seam *self, struct slot_id id, struct slot_id parent,
                              struct slot_id_option before, struct bool_option _forward,
                              struct txn_journal *j, struct layout_driver *driver, struct core_fault *error) {
    (void)_forward;
    const struct layout_row *row;
    TRY(layout_seam_row(self, id, &row, error));
    if (!slot_id_option_equal(row->parent, (struct slot_id_option){true, parent})
        || slot_id_option_equal(before, (struct slot_id_option){true, id}))
        return stale_base(error);
    struct slot_id_option prev = row->prev, next = row->next;
    if (slot_id_option_equal(next, before))
        return true;
    if (before.some) {
        TRY(layout_seam_row(self, before.value, &row, error));
        if (!slot_id_option_equal(row->parent, (struct slot_id_option){true, parent}))
            return stale_base(error);
    }
    TRY(layout_seam_row(self, parent, &row, error));
    struct slot_id_option was_last = compact_slot_get(row->last);
    TRY(layout_seam_link_neighbors(self, parent, prev, next, j, error));
    struct slot_id_option left;
    if (before.some) {
        TRY(layout_seam_row(self, before.value, &row, error));
        left = row->prev;
    } else {
        TRY(layout_seam_row(self, parent, &row, error));
        left = compact_slot_get(row->last);
    }
    TRY(layout_seam_link_neighbors(self, parent, left, (struct slot_id_option){true, id}, j, error));
    TRY(layout_seam_link_neighbors(self, parent, (struct slot_id_option){true, id}, before, j, error));
    TRY(layout_seam_row(self, parent, &row, error));
    struct slot_id_option last = compact_slot_get(row->last);
    if (!slot_id_option_equal(was_last, last)) {
        if (was_last.some)
            TRY(layout_seam_last(self, was_last.value, false, j, driver, error));
        if (last.some)
            TRY(layout_seam_last(self, last.value, true, j, driver, error));
    }
    if (driver)
        TRY(driver->place_before(driver->self, id, parent, layout_seam_in_flow(self, before), error));
    TRY(layout_seam_sync_paragraph_runs(self, id, (struct slot_id_option){true, parent}, j, driver, error));
    self->needs_flush = true;
    return true;
}

// tree.rs:71-80
// `next`, or the first sibling after it that the solver has among the parent's children.
struct slot_id_option layout_seam_in_flow(const struct layout_seam *self, struct slot_id_option next) {
    while (next.some) {
        const struct layout_row *r = paged_column_layout_row_get(&self->rows, next.value);
        if (!r || !(layout_kind_is_top_layer(r->kind) || r->kind == LAYOUT_KIND_METADATA))
            break;
        next = r->next;
    }
    return next;
}

// tree.rs:81-99
static bool layout_seam_detach_from_parent(struct layout_seam *self, struct slot_id_option parent,
                                           struct slot_id_option prev, struct slot_id_option next,
                                           struct txn_journal *j, struct layout_driver *driver,
                                           struct core_fault *error) {
    if (!parent.some)
        return true;
    TRY(layout_seam_link_neighbors(self, parent.value, prev, next, j, error));
    if (!next.some && prev.some)
        TRY(layout_seam_last(self, prev.value, true, j, driver, error));
    return true;
}

// tree.rs:100-120
static bool layout_seam_promote_unmounted_child(struct layout_seam *self, struct slot_id c,
                                                struct txn_journal *j, struct layout_driver *driver,
                                                struct slot_id_option *out, struct core_fault *error) {
    struct layout_row *row;
    TRY(layout_seam_edit(self, c, j, &row, error));
    row->inherit_next = COMPACT_SLOT_NONE;
    row->inherit_prev = COMPACT_SLOT_NONE;
    struct slot_id_option next = row->next;
    row->parent = (struct slot_id_option){};
    row->prev = (struct slot_id_option){};
    row->next = (struct slot_id_option){};
    struct constraints space = row->space;
    bool unused;
    TRY(style_site_last(&row->site, &row->state, false, &unused, error));
    if (driver)
        TRY(driver->constrain_root(driver->self, c, space, error));
    TRY(layout_seam_restyle(self, c, j, driver, error));
    *out = next;
    return true;
}

// tree.rs:121-145
static bool layout_seam_start_unmount(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                                      struct layout_driver *driver,
                                      struct slot_id_option_slot_id_option_pair_option *out,
                                      struct core_fault *error) {
    const struct layout_row *row = paged_column_layout_row_get(&self->rows, id);
    if (!row) {
        *out = (struct slot_id_option_slot_id_option_pair_option){};
        return true;
    }
    struct slot_id_option parent = row->parent, prev = row->prev, next = row->next;
    struct slot_id_option child = compact_slot_get(row->first);
    const struct computed_style *style = layout_seam_shared_get(&row->style);
    if (self->insets)
        TRY(insets_mark(self->insets, id, style, nullptr, j, error));
    bool named = style->named || row->reads_body;
    uint16_t inherits = style->inherits;
    layout_seam_clear_mount_memo(self);
    TRY(layout_seam_subscribe(self, id, inherits, 0, j, error));
    TRY(layout_seam_depends(self, id, named, false, j, error));
    TRY(layout_seam_forget_dial(self, id, j, error));
    TRY(layout_seam_detach_from_parent(self, parent, prev, next, j, driver, error));
    *out = (struct slot_id_option_slot_id_option_pair_option){true, {parent, child}};
    return true;
}

// tree.rs:146-158
static bool layout_seam_finish_unmount(struct layout_seam *self, struct slot_id id,
                                       struct slot_id_option parent, struct txn_journal *j,
                                       struct layout_driver *driver, struct core_fault *error) {
    TRY(layout_seam_log(self, id, j, error));
    paged_column_layout_row_remove(&self->rows, id);
    TRY(layout_seam_sync_paragraph_runs(self, id, parent, j, driver, error));
    self->needs_flush = true;
    return true;
}

// tree.rs:159-175
bool layout_seam_unmount(struct layout_seam *self, struct slot_id id, struct txn_journal *j,
                         struct layout_driver *driver, struct core_fault *error) {
    struct slot_id_option_slot_id_option_pair_option started;
    TRY(layout_seam_start_unmount(self, id, j, driver, &started, error));
    if (!started.some)
        return true;
    struct slot_id_option parent = started.value.first;
    struct slot_id_option child = started.value.second;
    if (driver) {
        bool done;
        do {
            TRY(driver->unmount(driver->self, id, &done, error));
        } while (!done);
    }
    while (child.some)
        TRY(layout_seam_promote_unmounted_child(self, child.value, j, driver, &child, error));
    return layout_seam_finish_unmount(self, id, parent, j, driver, error);
}
