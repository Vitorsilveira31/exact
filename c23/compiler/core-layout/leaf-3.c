// engine/core-layout/src/leaf.rs
#include "core-layout.h"

static bool core_layout_driver_is_fixed_text(struct core_layout_driver *self, const struct node_meta *meta,
                                             const struct driver_text *changed, bool had_runs);
static bool leaf_same_but_colours(struct owned_text_run_list_owned_text_run_list_mut_pair arg0);

struct leaf_refresh {
    struct slot_id id;
    struct node_key key;
    enum layout_kind kind;
};
LIST(leaf_refresh_list, struct leaf_refresh);

// The record of a slot, or null when there is none.
struct node_meta *leaf_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

// The children of a node in the job's tree.
static struct node_key_list driver_children(struct core_layout_driver *self, struct node_key parent) {
    return simple_tree_children(
        layout_job_tree(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job))), parent);
}

// `text_runs.insert` or `remove`: stores `next`, or removes the value when it is none, and gives back the
// value that was there.
static struct owned_text_run_list_option text_runs_replace(struct core_layout_driver *self, struct slot_id id,
                                                           struct owned_text_run_list_option next) {
    struct owned_text_run_list_option old = {};
    struct owned_text_run_list *current = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    if (current)
        old = (struct owned_text_run_list_option){true, *current};
    if (next.some)
        slot_id_owned_text_run_list_map_put(&self->text_runs, id, next.value);
    else
        slot_id_owned_text_run_list_map_remove(&self->text_runs, id, nullptr);
    return old;
}

static bool owned_text_run_is_valid(const struct owned_text_run *r) {
    return isfinite(r->size) && r->size > 0.0f && (!r->leading.some || isfinite(r->leading.value))
           && isfinite(r->letter_spacing);
}

static bool value_is_definite(struct value_style_value v) {
    return v.kind == VALUE_STYLE_VALUE_LENGTH || v.kind == VALUE_STYLE_VALUE_POINTS;
}

// Whether the node's parent is aligned on its baseline.
static bool parent_is_baseline(struct core_layout_driver *self, const struct node_meta *meta) {
    if (!meta->parent.some)
        return false;
    const struct node_meta *parent = leaf_meta(self, meta->parent.value);
    return parent && parent->style->align == VALUE_ALIGN_BASELINE;
}

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
// leaf.rs:712-739
void core_layout_driver_refresh_text_leaves(struct core_layout_driver *self) {
    struct u128_node_meta_box_pair_list pairs = layout_pages_pages_node_meta_box_iter(&self->nodes);
    struct leaf_refresh_list leaves = {};
    EACH (pair, pairs) {
        const struct node_meta *meta = pair->second;
        if (!meta->key.some)
            continue;
        struct node_key key = meta->key.value;
        enum layout_kind kind = meta->kind;
#if !EXACT_HOST_APPKIT
        if (kind != LAYOUT_KIND_BUTTON)
            continue;
#endif
        if (meta->is_caption || !core_layout_driver_uses_measured_leaf(self, kind, meta->style)
            || !(layout_kind_is_text(kind) || layout_kind_is_form_control(kind)
                 || kind == LAYOUT_KIND_BUTTON))
            continue;
        struct slot_id_option slot = layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(key));
        if (!slot.some)
            continue;
        PUSH(&leaves, ((struct leaf_refresh){slot.value, key, kind}));
    }
    EACH (leaf, leaves) {
        if (leaf->kind == LAYOUT_KIND_BUTTON && self->native_button_sizing)
            core_layout_driver_mark_button_dirty(self, leaf->id);
        else
            core_layout_driver_refresh_leaf(self, leaf->id, leaf->key);
    }
}
#endif

// leaf.rs:741-749
void core_layout_driver_refresh_leaf(struct core_layout_driver *self, struct slot_id id,
                                     struct node_key key) {
    core_layout_driver_save_meta(self, id);
    struct node_meta *meta = leaf_meta(self, id);
    struct measure_leaf *leaf =
        core_layout_driver_make_leaf(self, id, meta->kind, meta->style, &meta->text, meta->markdown);
    layout_job_txn_set_leaf(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)), key,
                            leaf);
    meta = leaf_meta(self, id);
    meta->leaf_stale = false;
    PUSH(&self->releafed, id);
}

// leaf.rs:751-757
void core_layout_driver_clear_text_runs(struct core_layout_driver *self, struct slot_id id) {
    struct owned_text_run_list old = {};
    if (slot_id_owned_text_run_list_map_remove(&self->text_runs, id, &old)) {
        if (self->txn_active)
            undo_log_push(&self->undo,
                          (struct driver_undo){DRIVER_UNDO_TEXT_RUNS, .text_runs = {id, {true, old}}});
    }
}

// leaf.rs:759-809
bool core_layout_driver_set_slot_text_runs(struct core_layout_driver *self, struct slot_id id,
                                           struct owned_text_run_list_option runs, struct core_fault *error) {
    struct node_meta *meta = leaf_meta(self, id);
    if (!meta)
        return true;
    enum layout_kind kind = meta->kind;
    if (kind != LAYOUT_KIND_TEXT && kind != LAYOUT_KIND_ABSENT_TEXT) {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    struct owned_text_run_list_option next = {};
    if (runs.some && runs.value.count) {
        EACH (run, runs.value) {
            if (!owned_text_run_is_valid(run)) {
                *error = (struct core_fault){CORE_FAULT_MALFORMED_STYLE};
                return false;
            }
        }
        next = (struct owned_text_run_list_option){true, runs.value};
    }
    struct owned_text_run_list_option before = {};
    struct owned_text_run_list *current = slot_id_owned_text_run_list_map_get(self->text_runs, id);
    if (current)
        before = (struct owned_text_run_list_option){true, *current};
    if (before.some == next.some && (!before.some || owned_text_run_list_equal(before.value, next.value)))
        return true;
    bool coloured = false;
    if (before.some && next.some) {
        struct owned_text_run_list_owned_text_run_list_mut_pair pair = {before.value, &next.value};
        coloured = leaf_same_but_colours(pair);
    }
    struct node_key_option key = {};
    TRY(node_meta_leaf_key(meta, &key, error));
    struct owned_text_run_list_option old = text_runs_replace(self, id, next);
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_TEXT_RUNS, .text_runs = {id, old}});
    if (key.some) {
        if (core_layout_driver_is_tier2_text(self, kind, meta->style)) {
            core_layout_driver_sync_inline_text_runs(self, id, key.value, kind, meta->style, &meta->text);
        } else if (!coloured) {
            core_layout_driver_refresh_leaf(self, id, key.value);
        }
    }
    return true;
}

// leaf.rs:811-858
bool core_layout_driver_set_image_intrinsic(struct core_layout_driver *self, struct slot_id id,
                                            struct f32_f32_pair_option size, struct core_fault *error) {
    struct node_meta *meta = leaf_meta(self, id);
    if (!meta)
        return true;
    enum layout_kind kind = meta->kind;
    if (!(kind == LAYOUT_KIND_IMAGE || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW
          || kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA || kind == LAYOUT_KIND_NATIVE_VIEW)) {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    bool missing = EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
                   && self->native_button_sizing && kind == LAYOUT_KIND_IMAGE && meta->is_caption && size.some
                   && size.value.first == 0.0f && size.value.second == 0.0f
                   && slice_starts(driver_text_deref(&meta->text), TEXT("symbol:"));
    if (!missing && size.some
        && !(isfinite(size.value.first) && isfinite(size.value.second) && size.value.first > 0.0f
             && size.value.second > 0.0f)) {
        *error = (struct core_fault){CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    struct f32_f32_pair_option before = {};
    struct f32_f32_pair *current = slot_id_f32_f32_pair_map_get(self->intrinsic, id);
    if (current)
        before = (struct f32_f32_pair_option){true, *current};
    if (f32_f32_pair_option_equal(before, size))
        return true;
    struct node_key_option key = {};
    TRY(node_meta_leaf_key(meta, &key, error));
    struct f32_f32_pair_option old = {};
    if (size.some) {
        old = before;
        slot_id_f32_f32_pair_map_put(&self->intrinsic, id, size.value);
    } else {
        core_layout_driver_set_face_room(self, id, (struct f32_i32_pair_option){});
        struct f32_f32_pair removed = {};
        if (slot_id_f32_f32_pair_map_remove(&self->intrinsic, id, &removed))
            old = (struct f32_f32_pair_option){true, removed};
    }
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_INTRINSIC, .intrinsic = {id, old}});
    if (key.some) {
        core_layout_driver_refresh_leaf(self, id, key.value);
        bool restyled = false;
        TRY(core_layout_driver_restyle_slot(self, id, &restyled, error));
    } else if (kind == LAYOUT_KIND_IMAGE) {
        core_layout_driver_mark_button_dirty(self, id);
    }
    return true;
}

// leaf.rs:863-872
struct measure_leaf *leaf_typographic(struct core_leaf base, const struct computed_style *style) {
    struct typography_rows_option t = computed_style_measurement_typography(style);
    if (t.some) {
        struct typographic_leaf leaf = {base, {true, t.value}, {}};
        return BOX(typographic_leaf_as_measure_leaf(BOX(leaf)));
    }
    return BOX(core_leaf_as_measure_leaf(BOX(base)));
}

// leaf.rs:879-901
static bool core_layout_driver_is_fixed_text(struct core_layout_driver *self, const struct node_meta *meta,
                                             const struct driver_text *changed, bool had_runs) {
    const struct computed_style *style = meta->style;
    return !had_runs && meta->kind == LAYOUT_KIND_TEXT && meta->key.some && value_is_definite(style->width)
           && value_is_definite(style->height) && !computed_style_has_intrinsic_bounds(style)
           && !computed_style_text_fit(style).some && computed_style_shrink(style) == 0.0f
           && style->flex_basis.kind == VALUE_STYLE_VALUE_AUTO
           && style->align_self == 0
           // Text that shows past its box extends the scroller around it.
           && style->overflow.at[0] != 0
           && style->overflow.at[1] != 0
           // A baseline-aligned parent can read a different baseline at the same size.
           && !parent_is_baseline(self, meta) && driver_text_deref(&meta->text).length > 0
           && driver_text_deref(changed).length > 0
           && !slice_contains(driver_text_deref(&meta->text), TEXT("\n"))
           && !slice_contains(driver_text_deref(changed), TEXT("\n"));
}

// leaf.rs:903-946
bool core_layout_driver_apply_text_leaf(struct core_layout_driver *self, struct slot_id id,
                                        struct driver_text changed, bool had_runs, struct core_fault *error) {
    struct node_meta *meta = leaf_meta(self, id);
    bool measured = !meta->is_caption && core_layout_driver_uses_measured_leaf(self, meta->kind, meta->style);
    bool fixed_text = measured && core_layout_driver_is_fixed_text(self, meta, &changed, had_runs);
    bool has_leaf = false;
    struct node_key key = {};
    struct measure_leaf *leaf = nullptr;
    if (measured && !fixed_text) {
        if (!meta->key.some) {
            *error = (struct core_fault){CORE_FAULT_STALE_SLOT};
            return false;
        }
        key = meta->key.value;
        leaf = core_layout_driver_make_leaf(self, id, meta->kind, meta->style, &changed, meta->markdown);
        has_leaf = true;
    }
    if (meta->is_caption)
        core_layout_driver_mark_button_dirty(self, id);
    struct node_key slot = core_layout_slot_key(id);
    meta = leaf_meta(self, id);
    // A later box edit gets its own record. Rollback restores that box
    // before restoring its original label.
    if (self->txn_active && !node_marks_contains(&self->meta_saved, slot)
        && node_marks_insert(&self->text_saved, slot))
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_TEXT,
                                                        .text = {id, TAKE(&meta->text), meta->leaf_stale}});
    meta->text = changed;
    if (has_leaf) {
        layout_job_txn_set_leaf(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)), key,
                                leaf);
        meta->leaf_stale = false;
        PUSH(&self->releafed, id);
    } else if (fixed_text) {
        meta->leaf_stale = true;
    } else {
        TRY(core_layout_driver_sync_slot_inline_text(self, id, error));
    }
    return true;
}

// leaf.rs:948-966
void core_layout_driver_releaf_stale_children(struct core_layout_driver *self, struct node_key parent_key) {
    uint32_t count = driver_children(self, parent_key).count;
    for (uint32_t idx = 0; idx < count; idx++) {
        struct node_key child = driver_children(self, parent_key).at[idx];
        struct slot_id_option slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(child));
        if (!slot.some)
            continue;
        const struct node_meta *meta = leaf_meta(self, slot.value);
        if (!meta)
            continue;
        if (!meta->leaf_stale || meta->is_caption
            || !core_layout_driver_uses_measured_leaf(self, meta->kind, meta->style))
            continue;
        core_layout_driver_refresh_leaf(self, slot.value, child);
    }
}

// leaf.rs:970-978
// Whether the runs differ from the `old` ones in colours alone, which no measurement reads.
static bool leaf_same_but_colours(struct owned_text_run_list_owned_text_run_list_mut_pair arg0) {
    struct owned_text_run_list old = arg0.first;
    struct owned_text_run_list *next = arg0.second;
    if (old.count != next->count)
        return false;
    for (uint32_t i = 0; i < old.count; i++) {
        struct owned_text_run *new_run = &next->at[i];
        uint32_t colour = new_run->color_rgba;
        new_run->color_rgba = old.at[i].color_rgba;
        bool same = owned_text_run_equal(&old.at[i], new_run);
        new_run->color_rgba = colour;
        if (!same)
            return false;
    }
    return true;
}

// leaf.rs:985-994
bool leaf_with(struct layout_driver *driver,
               struct measure_leaf *(*attach)(struct core_leaf, const struct computed_style *),
               struct layout_driver **out, struct slice *error) {
    if (driver->kind != ANY_CORE_LAYOUT_DRIVER) {
        *error = TEXT("typography requires the core layout driver");
        return false;
    }
    struct core_layout_driver *core = driver->self;
    core->typography = attach;
    *out = driver;
    return true;
}
