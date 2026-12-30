// engine/core-layout/src/lib.rs
#include "core-layout.h"

// The record of a slot, or null when there is none.
static struct node_meta *driver_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

static struct node_meta *driver_meta_mut(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

static struct layout_job *driver_layout_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

// spacing.rs:159-166
#if EXACT_APPLE && EXACT_HOST_APPKIT
static void driver_mark_all_spacing(struct core_layout_driver *self) {
    if (!self->spacing)
        return;
    EACH (pair, layout_pages_pages_node_meta_box_iter(&self->nodes)) {
        const struct node_meta *meta = pair->second;
        if (!computed_style_system_gap(meta->style) || !meta->key.some)
            continue;
        struct slot_id_option slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(meta->key.value));
        if (slot.some)
            slot_id_set_add(&self->spacing->stale, slot.value);
    }
}
#endif

// The index of `key` among `children`, which must hold it where the tree says.
static bool place_index(struct core_layout_driver *self, struct node_key_list children, struct node_key key,
                        size_t *out, struct core_fault *error) {
    struct size_option index = simple_tree_child_index(layout_job_tree(driver_layout_job(self)), key);
    if (!index.some || index.value >= children.count || !node_key_equal(children.at[index.value], key)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    *out = index.value;
    return true;
}

// lib.rs:965-1021
bool core_layout_driver_place_before(struct core_layout_driver *self, struct slot_id id,
                                     struct slot_id parent, struct slot_id_option before,
                                     struct core_fault *error) {
    struct node_key_option key = core_layout_driver_key_of(self, id);
    if (!key.some) {
        // A caption keeps its place in its button's list, which orders it when it
        // leaves the button.
        const struct node_meta *meta = driver_meta(self, id);
        if (meta && meta->parent.some && slot_id_equal(meta->parent.value, parent)) {
            struct slot_id_list *list = nullptr;
            TRY(core_layout_driver_captions_mut(self, parent, &list, error));
            RETAIN(child, list, !slot_id_equal(*child, id));
            uint32_t at = list->count;
            if (before.some) {
                for (uint32_t i = 0; i < list->count; i++) {
                    if (slot_id_equal(list->at[i], before.value)) {
                        at = i;
                        break;
                    }
                }
            }
            INSERT(list, at, id);
            core_layout_driver_mark_button_dirty(self, parent);
        }
        return true;
    }
    const struct node_meta *self_meta = driver_meta(self, id);
    if (self_meta && node_meta_viewport(self_meta).some)
        return true;
    if (core_layout_driver_table_place_before(self, id, parent, before))
        return true;
    struct node_key_option parent_key = core_layout_driver_key_of(self, parent);
    if (!parent_key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct node_key_list children =
        simple_tree_children(layout_job_tree(driver_layout_job(self)), parent_key.value);
    size_t old_idx;
    TRY(place_index(self, children, key.value, &old_idx, error));
    size_t post_removal_idx;
    if (!before.some) {
        post_removal_idx = children.count - 1;
    } else {
        struct node_key_option b_key = core_layout_driver_key_of(self, before.value);
        if (!b_key.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
        size_t b_idx;
        TRY(place_index(self, children, b_key.value, &b_idx, error));
        post_removal_idx = b_idx - (b_idx > old_idx);
    }
    if (post_removal_idx != old_idx) {
        layout_job_txn_reparent(driver_layout_job(self), key.value, parent_key.value, post_removal_idx);
#if EXACT_APPLE
        core_layout_driver_mark_spacing(self, id);
#endif
    }
    return true;
}

// lib.rs:1023-1025
bool core_layout_driver_set_style(struct core_layout_driver *self, struct slot_id id,
                                  const struct computed_style *style, struct core_fault *error) {
    struct computed_style *shared = nullptr;
    return core_layout_driver_set_and_retain_style(self, id, style, &shared, error);
}

// lib.rs:1027-1094
bool core_layout_driver_set_and_retain_style(struct core_layout_driver *self, struct slot_id id,
                                             const struct computed_style *style, struct computed_style **out,
                                             struct core_fault *error) {
    struct node_meta *meta = driver_meta(self, id);
    if (!meta) {
        *out = nullptr;
        return true;
    }
    if (meta->is_caption) {
        core_layout_driver_mark_button_dirty(self, id);
        core_layout_driver_save_meta(self, id);
        driver_meta_mut(self, id)->style = BOX(computed_style_clone(style));
        *out = nullptr;
        return true;
    }
    if (!meta->key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct node_key key = meta->key.value;
    enum layout_kind kind = meta->kind;
    bool was_baseline = meta->style->align == VALUE_ALIGN_BASELINE;
    bool switched = core_layout_driver_is_tier2_text(self, kind, meta->style)
                    != core_layout_driver_is_tier2_text(self, kind, style);
#if EXACT_HOST_APPKIT
    struct i32_x2 padding_before = reservation_field_padding(kind, meta->style);
    struct i32_x2 padding_after = reservation_field_padding(kind, style);
#endif
    bool remeasure =
        core_layout_driver_uses_measured_leaf(self, kind, style)
        && (meta->leaf_stale
            || (ANDROID_IMAGE_SIZES && kind == LAYOUT_KIND_IMAGE
                && computed_style_needs_image_size(meta->style) != computed_style_needs_image_size(style))
            || computed_style_content_sized_field(meta->style) != computed_style_content_sized_field(style)
            || !f32_x2_option_equal(reservation_auto_ratio(kind, meta->style),
                                    reservation_auto_ratio(kind, style))
            || !font_size_equal(points_font_size(kind, meta->style), points_font_size(kind, style))
#if EXACT_HOST_APPKIT
            || !i32_x2_equal(&padding_before, &padding_after)
#endif
            || (self->typography ? !computed_style_measures_text_as(meta->style, style)
                                 : ((kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT)
                                    && computed_style_text_transform(meta->style)
                                           != computed_style_text_transform(style))));
    core_layout_driver_save_meta(self, id);
    // Once for the column that the old style made, and once for the new one's.
#if EXACT_APPLE
    core_layout_driver_mark_spacing(self, id);
#endif
    struct computed_style_shared_style_box_style_shared_pair restyled = {};
    if (!core_layout_driver_restyle_reader(self, id, kind, style, &restyled, error)) {
        self->refused_style = (struct slot_id_core_fault_pair_option){true, {id, *error}};
        return false;
    }
    struct computed_style *shared = restyled.first;
    struct style_box_style *box_style = restyled.second;
    driver_meta_mut(self, id)->style = SHARE(shared);
#if EXACT_APPLE
    core_layout_driver_mark_spacing(self, id);
#endif
    core_layout_driver_update_button_registration(self, key, kind, box_style);
    const struct style_box_style *old = simple_tree_style(layout_job_tree(driver_layout_job(self)), key);
    bool redisplayed = old->display != box_style->display;
    bool renested = redisplayed || old->position != box_style->position
                    || old->contains_fixed != box_style->contains_fixed;
    core_layout_driver_set_solver_style(self, key, box_style);
    if (!was_baseline && style->align == VALUE_ALIGN_BASELINE)
        core_layout_driver_releaf_stale_children(self, key);
    if (switched) {
        TRY(core_layout_driver_switch_paragraph(self, id, key, kind, style, error));
    } else if (remeasure) {
        core_layout_driver_refresh_leaf(self, id, key);
    } else {
        core_layout_driver_sync_inline_style(self, id, key, kind, style);
    }
    if (kind == LAYOUT_KIND_BUTTON)
        core_layout_driver_mark_button_dirty(self, id);
    core_layout_driver_table_on_style(self, id, kind);
    if (renested)
        core_layout_driver_mark_nested_tables(self);
    *out = shared;
    return true;
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
// lib.rs:1102-1120
bool core_layout_driver_set_button_symbol(struct core_layout_driver *self, struct slot_id id,
                                          struct slice source, bool *out, struct core_fault *error) {
    const struct node_meta *meta = driver_meta(self, id);
    if (!meta) {
        *out = false;
        return true;
    }
    struct slice text = driver_text_deref(&meta->text);
    bool measured =
        meta->is_caption || slice_starts(source, TEXT("symbol:")) || slice_starts(text, TEXT("symbol:"));
    if (!measured || meta->kind != LAYOUT_KIND_IMAGE || slice_equal(text, source)) {
        *out = false;
        return true;
    }
    struct node_key_option key = {};
    TRY(node_meta_leaf_key(meta, &key, error));
    core_layout_driver_save_meta(self, id);
    driver_meta_mut(self, id)->text = driver_text_from_owned(source);
    if (key.some)
        core_layout_driver_refresh_leaf(self, id, key.value);
    else
        core_layout_driver_mark_button_dirty(self, id);
    bool restyled;
    TRY(core_layout_driver_restyle_slot(self, id, &restyled, error));
    *out = true;
    return true;
}
#endif

// lib.rs:1122-1145
bool core_layout_driver_set_text(struct core_layout_driver *self, struct slot_id id, struct slice text,
                                 bool *out, struct core_fault *error) {
    const struct node_meta *meta = driver_meta(self, id);
    if (!meta) {
        *out = true;
        return true;
    }
    bool grid = !meta->is_caption && core_layout_driver_keeps_line_lengths(self, meta->kind, meta->style);
    struct driver_text_option_option result = {};
    TRY(text_edit_poll(&self->text_edit, TEXT("set_text"), id, text, &meta->text, grid, &result, error));
    if (!result.some) {
        *out = false;
        return true;
    }
    if (!result.value.some) {
        *out = true;
        return true;
    }
    struct driver_text changed = result.value.value;
    bool had_runs = slot_id_owned_text_run_list_map_has(self->text_runs, id);
    core_layout_driver_clear_text_runs(self, id);
    TRY(core_layout_driver_apply_text_leaf(self, id, changed, had_runs, error));
    *out = true;
    return true;
}

// lib.rs:1147-1187
bool core_layout_driver_set_kind(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind,
                                 struct core_fault *error) {
    const struct node_meta *meta = driver_meta(self, id);
    if (!meta)
        return true;
    if (meta->kind == kind)
        return true;
    if (meta->is_caption) {
        core_layout_driver_save_meta(self, id);
        driver_meta_mut(self, id)->kind = kind;
        return true;
    }
    if (!meta->key.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    struct node_key key = meta->key.value;
    enum layout_kind old_kind = meta->kind;
    bool markdown = meta->markdown;
    struct computed_style *style = SHARE(meta->style);
    struct driver_text text = driver_text_clone(&meta->text);
    core_layout_driver_save_meta(self, id);
    driver_meta_mut(self, id)->kind = kind;
    if (layout_kind_is_top_layer(old_kind) || layout_kind_is_top_layer(kind))
        TRY(core_layout_driver_reparent_modal(self, id, key, old_kind, kind, error));
    struct computed_style_shared_style_box_style_shared_pair styled = {};
    TRY(core_layout_driver_styled_for(self, id, kind, style, &styled, error));
    struct style_box_style *box_style = styled.second;
    core_layout_driver_update_button_registration(self, key, kind, box_style);
    layout_job_txn_set_shared_style(driver_layout_job(self), key, box_style);
    core_layout_driver_clear_inline_on_kind(self, id, key, kind, style);
    if (core_layout_driver_uses_measured_leaf(self, kind, style)) {
        struct measure_leaf *leaf = core_layout_driver_make_leaf(self, id, kind, style, &text, markdown);
        layout_job_txn_set_leaf(driver_layout_job(self), key, leaf);
    } else {
        layout_job_txn_set_leaf(driver_layout_job(self), key, nullptr);
        TRY(core_layout_driver_sync_slot_inline_text(self, id, error));
    }
    driver_meta_mut(self, id)->leaf_stale = false;
    PUSH(&self->releafed, id);
    core_layout_driver_table_on_kind(self, id, old_kind, kind);
#if EXACT_APPLE
    core_layout_driver_mark_spacing(self, id);
#endif
    return true;
}

// lib.rs:1189-1208
bool core_layout_driver_set_markdown(struct core_layout_driver *self, struct slot_id id, bool enabled,
                                     bool *out, struct core_fault *error) {
    (void)error;
    const struct node_meta *meta = driver_meta(self, id);
    if (!meta) {
        *out = false;
        return true;
    }
    if (meta->markdown == enabled
        || !(meta->kind == LAYOUT_KIND_TEXT || meta->kind == LAYOUT_KIND_ABSENT_TEXT)) {
        *out = false;
        return true;
    }
    struct node_key_option key = meta->key;
    if (key.some && !core_layout_driver_uses_measured_leaf(self, meta->kind, meta->style))
        key = (struct node_key_option){};
    core_layout_driver_save_meta(self, id);
    driver_meta_mut(self, id)->markdown = enabled;
    if (key.some)
        core_layout_driver_refresh_leaf(self, id, key.value);
    *out = key.some;
    return true;
}

// lib.rs:1210-1217
bool core_layout_driver_set_text_runs(struct core_layout_driver *self, struct slot_id id,
                                      struct owned_text_run_list_option runs, struct core_fault *error) {
    return core_layout_driver_set_slot_text_runs(self, id, runs, error);
}

// lib.rs:1224-1231
bool core_layout_driver_set_intrinsic_size(struct core_layout_driver *self, struct slot_id id,
                                           struct f32_f32_pair_option size, struct core_fault *error) {
    return core_layout_driver_set_image_intrinsic(self, id, size, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
// lib.rs:1234-1237
bool core_layout_driver_set_native_baseline(struct core_layout_driver *self, struct slot_id id,
                                            struct f32_option baseline, struct core_fault *error) {
    return core_layout_driver_set_leaf_baseline(self, id, baseline, error);
}
#endif

// lib.rs:1239-1246
bool core_layout_driver_set_text_reservation(struct core_layout_driver *self, struct slot_id id,
                                             struct slice_option reservation, struct core_fault *error) {
    return core_layout_driver_set_leaf_reservation(self, id, reservation, error);
}

// lib.rs:1248-1257
bool core_layout_driver_set_table_span(struct core_layout_driver *self, struct slot_id id, bool row,
                                       struct u32_option span, struct core_fault *error) {
    (void)error;
    core_layout_driver_table_set_span(self, id, row, span);
    return true;
}

// lib.rs:1259-1262
bool core_layout_driver_set_insets(struct core_layout_driver *self, struct i32_x4 values,
                                   struct core_fault *error) {
    return core_layout_driver_update_safe_area(self, values, error);
}

// lib.rs:1264-1271
bool core_layout_driver_set_root_font(struct core_layout_driver *self, struct body_font body, bool *out,
                                      struct core_fault *error) {
#if EXACT_IOS
    bool retitled = core_layout_driver_set_title_insets(self, flush_title_insets(body_font_points(body)));
#else
    bool retitled = false;
#endif
    bool updated;
    TRY(core_layout_driver_update_root_font(self, body, &updated, error));
    *out = updated | retitled;
    return true;
}

// lib.rs:1272-1275
bool core_layout_driver_set_env(struct core_layout_driver *self, const struct env_layout_env *env,
                                struct core_fault *error) {
    return core_layout_driver_update_env(self, env, error);
}

// lib.rs:1277-1279
struct i32_x4_i32_option_x4_pair core_layout_driver_scroll_padding(struct core_layout_driver *self,
                                                                   struct slot_id id) {
    struct i32_x4_i32_option_x4_pair_option padding = core_layout_driver_settled_padding(self, id);
    if (padding.some)
        return padding.value;
    return (struct i32_x4_i32_option_x4_pair){};
}

// lib.rs:1281-1288
void core_layout_driver_set_owner(struct core_layout_driver *self, struct slot_id id,
                                  struct owner_block_option owner,
                                  struct i32_i32_option_pair_option container) {
    core_layout_driver_record_owner(self, id, owner, container);
}

// lib.rs:1289-1291
struct slot_id_view_regions_map_option core_layout_driver_view_regions(struct core_layout_driver *self) {
    if (!self->observations)
        return (struct slot_id_view_regions_map_option){};
    return (struct slot_id_view_regions_map_option){true, self->observations->views};
}

// lib.rs:1292-1294
void core_layout_driver_set_view_regions(struct core_layout_driver *self, struct slot_id id,
                                         struct view_report report) {
    core_layout_driver_record_view_regions(self, id, report);
}

// lib.rs:1296-1299
bool core_layout_driver_set_covered(struct core_layout_driver *self, struct slot_id id, bool covered,
                                    struct core_fault *error) {
    return core_layout_driver_apply_covered(self, id, covered, error);
}

// lib.rs:1300-1303
bool core_layout_driver_set_aside(struct core_layout_driver *self, struct slot_id page, bool aside,
                                  struct core_fault *error) {
    return core_layout_driver_apply_aside(self, page, aside, error);
}

#if EXACT_HOST_APPKIT || EXACT_BUTTON_METRICS
// lib.rs:1306-1311
void core_layout_driver_remeasure_text(struct core_layout_driver *self) {
#if EXACT_APPLE && EXACT_HOST_APPKIT
    driver_mark_all_spacing(self);
#endif
    core_layout_driver_refresh_text_leaves(self);
    core_layout_driver_restyle_lines(self);
}
#endif

// lib.rs:1313-1315
void core_layout_driver_set_native_button_sizing(struct core_layout_driver *self, bool enabled) {
    self->native_button_sizing = enabled;
}

// lib.rs:1317-1344
bool core_layout_driver_constrain_root(struct core_layout_driver *self, struct slot_id id,
                                       struct constraints space, struct core_fault *error) {
    const struct node_meta *meta = driver_meta(self, id);
    if (!meta)
        return true;
    if (meta->parent.some) {
        // A promoted top-layer child already had its own solver viewport. Its place was
        // told from the boxes around it, which can go without a box laid out anew.
        core_layout_driver_save_meta(self, id);
        driver_meta_mut(self, id)->parent = (struct slot_id_option){};
        PUSH(&self->releafed, id);
    } else if (constraints_option_equal(node_meta_root_space(meta),
                                        (struct constraints_option){true, space})) {
        return true;
    }
    core_layout_driver_set_viewport_space(self, space);
    TRY(core_layout_driver_resize_root(self, id, space, error));
    uint32_t top_count = self->top_layer.count;
    for (uint32_t i = 0; i < top_count; i++) {
        struct slot_id slot = self->top_layer.at[i];
        const struct node_meta *slot_meta = driver_meta(self, slot);
        if (slot_meta && node_meta_in_top_layer(slot_meta)) {
            struct slot_id_constraints_pair_option doc = core_layout_driver_document(self, slot);
            if (doc.some && slot_id_equal(doc.value.first, id))
                TRY(core_layout_driver_resize_root(self, slot, space, error));
        }
    }
    TRY(core_layout_driver_restyle_math_nodes(self, error));
    return true;
}

// lib.rs:1346-1363
bool core_layout_driver_flush(struct core_layout_driver *self, const struct text_source *text,
                              bool (*emit)(void *context, struct layout_delta, struct core_fault *error),
                              void *context, struct driver_stats *out, struct core_fault *error) {
    return core_layout_driver_flush_sync(self, text, emit, context, out, error);
}

// lib.rs:1365-1373
bool core_layout_driver_flush_sync(struct core_layout_driver *self, const struct text_source *text,
                                   bool (*emit)(void *context, struct layout_delta, struct core_fault *error),
                                   void *context, struct driver_stats *out, struct core_fault *error) {
    struct layout_checkpoints slices = {job_budget_new(UINT32_MAX)};
    return core_layout_driver_flush_at(self, text, emit, context, &slices, out, error);
}

// lib.rs:1375-1377
struct slice_option core_layout_driver_glyph_lines(struct core_layout_driver *self, struct slot_id id) {
    return core_layout_driver_glyph_lines_styled(self, id, 0);
}

// lib.rs:1379-1381
struct slice_option core_layout_driver_glyph_lines_styled(struct core_layout_driver *self, struct slot_id id,
                                                          uint8_t default_decorations) {
    if (!self->inline_)
        return (struct slice_option){};
    return self->inline_->glyph_lines(self, id, default_decorations);
}

// lib.rs:1383-1386
void core_layout_driver_set_env_revision(struct core_layout_driver *self, uint64_t rev) {
    core_layout_driver_set_inline_env_revision(self, rev);
    core_layout_driver_restyle_lines(self);
}

// lib.rs:1388-1390
struct i32_option core_layout_driver_tight_text_width(struct core_layout_driver *self, struct slot_id id,
                                                      int32_t max_width, int32_t precision) {
    if (!self->inline_)
        return (struct i32_option){};
    return self->inline_->tight_width(self, id, max_width, precision);
}

// lib.rs:1397-1399
void core_layout_driver_drop(struct core_layout_driver *self) {
    struct layout_releases_option released = core_layout_driver_detach(self);
    if (released.some)
        layout_releases_drop(&released.value);
}
