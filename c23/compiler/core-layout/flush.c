// engine/core-layout/src/flush.rs
#include "core-layout.h"

enum : size_t { FLUSH_MAX_PASSES = 8 };

static bool core_layout_driver_wraps_title(struct core_layout_driver *self, const struct node_meta *button);
static void core_layout_driver_flush_dirty_buttons(struct core_layout_driver *self);
static void core_layout_driver_install_button_leaf(struct core_layout_driver *self, struct slot_id id,
                                                   struct node_key key, struct measure_leaf *leaf);

// The node table is keyed by the node key of a slot.
static struct node_meta *flush_find_key(struct core_layout_driver *self, struct node_key key) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(key));
}

static struct node_meta *flush_find(struct core_layout_driver *self, struct slot_id id) {
    return flush_find_key(self, core_layout_slot_key(id));
}

static struct layout_job *flush_job(struct core_layout_driver *self) {
    return driver_job_deref(&self->job)->job;
}

static struct simple_tree *flush_tree(struct core_layout_driver *self) {
    return layout_job_tree(flush_job(self));
}

// flush.rs:11-15
int32_t flush_title_insets(float body) {
    static const float ACCESSIBILITY[] = {28.f, 33.f, 40.f, 47.f, 53.f};
    int32_t steps = 0;
    for (size_t i = 0; i < sizeof ACCESSIBILITY / sizeof ACCESSIBILITY[0]; i++) {
        if (body >= ACCESSIBILITY[i])
            steps++;
    }
    return (24 + 4 * steps) * 64;
}

#if EXACT_IOS
// flush.rs:84-103
// Take new distances beside the title of each button. Returns whether a button has them.
bool core_layout_driver_set_title_insets(struct core_layout_driver *self, int32_t insets) {
    if (self->title_insets == insets)
        return false;
    if (self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){DRIVER_UNDO_TITLE_INSETS, .title_insets = self->title_insets});
    self->title_insets = insets;
    struct slot_id_list buttons = {};
    EACH (pair, layout_pages_pages_node_meta_box_iter(&self->nodes)) {
        const struct node_meta *meta = pair->second;
        if (meta->kind != LAYOUT_KIND_BUTTON || !meta->key.some)
            continue;
        struct slot_id_option slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(meta->key.value));
        if (slot.some)
            PUSH(&buttons, slot.value);
    }
    EACH (id, buttons)
        core_layout_driver_mark_button_dirty(self, *id);
    return self->dirty_buttons.count != 0;
}
#endif

// Whether the box adds the distances on both sides of the title (UIKit owns them unless the
// author wrote padding or both of the sides).
static bool flush_owns(const struct computed_style *style, struct style_prop_id a, struct style_prop_id b) {
    return !UIKIT
           || !(computed_style_written(style, STYLE_PROP_ID_PADDING)
                || (computed_style_written(style, a) && computed_style_written(style, b)));
}

// `as i32` from an `f32` that is finite: it saturates.
static int32_t flush_i32_from_f32(float v) {
    if (v >= 2147483648.0f)
        return INT32_MAX;
    if (v <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)v;
}

// flush.rs:35-66
struct button_chrome button_chrome_for_title(const struct computed_style *style, int32_t symbol_extent,
                                             int32_t insets) {
    struct bool_value_style_value_pair axis = computed_style_caption_axis(style);
    int32_t gap = 0;
    if (axis.second.kind == VALUE_STYLE_VALUE_LENGTH) {
        gap = axis.second.length > 0 ? axis.second.length : 0;
    } else if (axis.second.kind == VALUE_STYLE_VALUE_POINTS) {
        float px = bits_float(axis.second.points);
        if (isfinite(px) && px > 0.0f)
            gap = flush_i32_from_f32(px * 64.0f + 0.5f);
    }
    bool one_side = UIKIT
                    && computed_style_written(style, STYLE_PROP_ID_PAD_LEFT)
                           != computed_style_written(style, STYLE_PROP_ID_PAD_RIGHT);
    return (struct button_chrome){
        .standard = style->appearance != 2,
        .horizontal = flush_owns(style, STYLE_PROP_ID_PAD_LEFT, STYLE_PROP_ID_PAD_RIGHT) ? insets : 0,
        .one_side = one_side,
        .vertical = flush_owns(style, STYLE_PROP_ID_PAD_TOP, STYLE_PROP_ID_PAD_BOTTOM),
        .column = axis.first,
        .gap = gap,
        .symbol_extent = symbol_extent,
        .wraps = false,
    };
}

// flush.rs:68-78
struct i32_x3 button_chrome_dimensions(struct button_chrome self, int32_t height) {
    return (struct i32_x3){{
        self.standard ? self.horizontal : 0,
        self.standard && self.vertical ? 12 * 64 : 0,
        self.vertical ? height : 0,
    }};
}

// flush.rs:106-124
// `UIButton.Configuration` wraps a title unless the button asks for one line. An AppKit push
// button wraps one only on request, and the other hosts draw one line.
static bool core_layout_driver_wraps_title(struct core_layout_driver *self, const struct node_meta *button) {
    if (!UIKIT && !EXACT_HOST_APPKIT)
        return false;
    // The text whose style the host's face takes: the first of its own that shows words.
    const struct node_meta *caption = NULL;
    if (button->captions) {
        EACH (id, *button->captions) {
            struct node_meta *meta = flush_find(self, *id);
            if (meta && (meta->kind == LAYOUT_KIND_TEXT || meta->kind == LAYOUT_KIND_ABSENT_TEXT)
                && meta->style->display != VALUE_DISPLAY_NONE
                && slice_trim(driver_text_deref(&meta->text)).length) {
                caption = meta;
                break;
            }
        }
    }
    uint32_t line_break = computed_style_title_line_break(caption ? caption->style : NULL, button->style);
    if (line_break == 0)
        return UIKIT;
    return line_break == 2;
}

// flush.rs:128-244
// Rebuild dirty native buttons and pop-ups once per flush after installing the session's
// `TextSource` (`LLP 1258.003` D1).
static void core_layout_driver_flush_dirty_buttons(struct core_layout_driver *self) {
    if (!self->native_button_sizing || !self->dirty_buttons.count)
        return;
    struct slot_id_set dirty = TAKE(&self->dirty_buttons);
    EACH (id, dirty) {
        struct slot_id slot = *id;
        if (self->txn_active)
            undo_log_push(&self->undo,
                          (struct driver_undo){DRIVER_UNDO_DIRTY_BUTTON, .dirty_button = {slot, true}});
        struct node_meta *button = flush_find(self, slot);
        if (!button || !button->key.some || !node_meta_owns_caption(button))
            continue;
        struct node_key key = button->key.value;
#if EXACT_SELECT_CONTROL
        if (button->kind == LAYOUT_KIND_SELECT) {
            core_layout_driver_refresh_select(self, slot, key);
            continue;
        }
#endif
        const struct computed_style *style = button->style;
        struct builder joined = {};
        struct font_size_option caption_font = {};
        struct slot_id_option symbol = {};
        bool custom_caption = false;
        core_layout_driver_collect_button_caption(self, button, &joined, &caption_font, &symbol,
                                                  &custom_caption);
        struct subtitle_option subtitle = {};
        if (BUTTON_SUBTITLES)
            subtitle = core_layout_driver_split_subtitle(self, button, &joined, &caption_font);
        struct slice text = built(&joined);
        struct f32_f32_pair_option face = {};
        if (symbol.some) {
            struct f32_f32_pair *intrinsic = slot_id_f32_f32_pair_map_get(self->intrinsic, symbol.value);
            if (intrinsic)
                face = (struct f32_f32_pair_option){true, *intrinsic};
        }
        struct slice_option titles = {};
        if (core_layout_driver_looks_for_titles(self) && button->captions) {
            EACH (caption_id, *button->captions) {
                struct slice *reservation = slot_id_slice_map_get(self->reservations, *caption_id);
                if (reservation) {
                    titles = (struct slice_option){true, *reservation};
                    break;
                }
            }
        }
        struct font_size effective_font =
            caption_font.some ? caption_font.value : points_font_size(LAYOUT_KIND_BUTTON, style);
#if EXACT_BUTTON_METRICS
        struct u32_x2_button_metrics_shared_pair_option measured = {};
        bool uncaptured = titles.some && reservation_uncaptured(titles.value);
        if (!custom_caption && !uncaptured)
            measured = button_configured(style, self->measurer);
        if (measured.some) {
            struct button_metrics *metrics = measured.value.second;
            struct f32_f32_pair_option leaf_face = face;
            if (symbol.some) {
                struct node_meta *child = flush_find(self, symbol.value);
                if (child) {
                    struct f32_f32_pair_option size =
                        button_metrics_symbol_size(metrics, driver_text_deref(&child->text));
                    if (size.some)
                        leaf_face = size;
                }
            }
            struct button_leaf leaf = {};
            struct slice err = {};
            if (button_leaf_try_new(measured.value.first, metrics, text, titles, leaf_face, &leaf, &err)) {
                struct button_leaf *boxed_leaf = BOX(leaf);
                struct measure_leaf *boxed = BOX(button_leaf_as_measure_leaf(boxed_leaf));
                core_layout_driver_install_button_leaf(self, slot, key, boxed);
                // A new face can change only the cross size of a column child.
                struct node_key_option parent = simple_tree_parent(flush_tree(self), key);
                if (parent.some)
                    layout_job_mark_dirty(flush_job(self), parent.value);
                continue;
            }
            text = err;
        }
#endif
        bool kept = false;
        struct slot_id kept_symbol = {};
        struct f32_i32_pair kept_room = {};
        if (face.some && symbol.some && titles.some) {
            struct f32_i32_pair *old = slot_id_f32_i32_pair_map_get(self->face_rooms.at[0], symbol.value);
            struct f32_i32_pair_option old_room = {};
            if (old)
                old_room = (struct f32_i32_pair_option){true, *old};
            struct slice_x2 shown = {{text, titles.value}};
            struct f32_i32_pair_option fit =
                core_layout_driver_fit_face(self, face.value.first, old_room, shown, effective_font, style);
            if (fit.some) {
                kept = true;
                kept_symbol = symbol.value;
                kept_room = (struct f32_i32_pair){face.value.first, fit.value.second};
                face.value.first = fit.value.first;
            }
        }
        // Keep the last cell measurement across source edits. The worker can
        // coalesce them and AppKit need not report an unchanged face again.
#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
        if (face.some)
            symbol = (struct slot_id_option){};
#endif
        int32_t symbol_extent = 0;
        if (symbol.some) {
            struct node_meta *child = flush_find(self, symbol.value);
            if (child && slice_starts(driver_text_deref(&child->text), TEXT("symbol:"))) {
                int32_t units = points_font_size(child->kind, child->style).units;
                symbol_extent = units > 0 ? units : 0;
            }
        }
        struct button_chrome chrome = button_chrome_for_title(style, symbol_extent, self->title_insets);
        chrome.wraps = core_layout_driver_wraps_title(self, button);
        struct core_leaf leaf = core_leaf_with_natural(
            LAYOUT_KIND_BUTTON, driver_text_from_owned(text), titles, effective_font, face,
            (struct button_chrome_option){true, chrome}, SHARE(self->measurer), SHARE(self->asked));
        if (subtitle.some)
            core_leaf_set_subtitle(&leaf, subtitle.value);
        struct measure_leaf *installed;
        if (self->typography)
            installed = self->typography(leaf, style);
        else
            installed = BOX(core_leaf_as_measure_leaf(BOX(leaf)));
        core_layout_driver_install_button_leaf(self, slot, key, installed);
        if (kept)
            core_layout_driver_set_face_room(self, kept_symbol,
                                             (struct f32_i32_pair_option){true, kept_room});
    }
}

// flush.rs:247-254
static void core_layout_driver_install_button_leaf(struct core_layout_driver *self, struct slot_id id,
                                                   struct node_key key, struct measure_leaf *leaf) {
    core_layout_driver_save_meta(self, id);
    layout_job_txn_set_leaf(flush_job(self), key, leaf);
    struct node_meta *meta = flush_find(self, id);
    if (meta)
        meta->leaf_stale = false;
    PUSH(&self->releafed, id);
}

// Takes a box out of its scene's placement, as a removal of the receipts does. Returns whether it
// took part in the layout before.
static bool flush_retire(struct core_layout_driver *self, struct flush_marks *dirty_seen,
                         struct slot_id_list *dirty_emit, struct node_key_u32_pair key) {
    struct slot_id_option found = core_layout_driver_scene_slot(self, key);
    if (!found.some)
        return false;
    struct slot_id slot = found.value;
    core_layout_driver_save_meta(self, slot);
    bool moved = false;
    struct node_meta *meta = flush_find(self, slot);
    if (meta) {
        moved = meta->participates;
        meta->participates = false;
        meta->size = (struct layout_size){};
        meta->placed_offset = (struct layout_point){};
        meta->placed_parent = (struct node_key_option){};
        meta->baseline = (struct layout_unit){};
        meta->interior = NULL;
    }
    core_layout_driver_clear_inline_lines(self, slot);
    core_layout_driver_set_abs(self, slot, false);
    flush_marks_push(dirty_seen, dirty_emit, slot);
    return moved;
}

// flush.rs:256-475
bool core_layout_driver_flush_at(struct core_layout_driver *self, const struct text_source *text,
                                 bool (*emit)(void *context, struct layout_delta, struct core_fault *error),
                                 void *context, struct layout_checkpoints *slices, struct driver_stats *out,
                                 struct core_fault *error) {
    core_layout_driver_poll_releases(self);
    if (!core_layout_driver_refresh_queries(self, slices, error))
        return false;
    if (!core_layout_driver_refresh_tables(self, error))
        return false;
#if EXACT_APPLE
    if (!core_layout_driver_space_columns(self, text, slices, error))
        return false;
#endif
    *self->measurer = text_source_clone(text);
    core_layout_driver_flush_dirty_buttons(self);
    if (!core_layout_driver_summarize_measured_text(self, slices, error))
        return false;
    self->asked->host = 0;
    struct node_key_constraint_space_solver_triple_list root_specs = TAKE(&self->root_specs);
    EACH (root, self->roots) {
        layout_checkpoints_charge(slices);
        struct slot_id slot = *root;
        struct node_meta *meta = flush_find(self, slot);
        if (!meta)
            continue;
        struct node_key_option viewport = node_meta_viewport(meta);
        if (!viewport.some)
            continue;
        struct constraints_option root_space = node_meta_root_space(meta);
        struct constraints space = root_space.some ? root_space.value : (struct constraints){};
        struct layout_unit w = layout_unit_from_raw(space.width);
        struct layout_unit h = layout_unit_from_raw(space.height);
        struct constraint_space cs = constraint_space_default();
        cs.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = w};
        cs.available.at[1] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = h};
        cs.percent_basis.at[0] = (struct layout_unit_option){true, w};
        cs.percent_basis.at[1] = (struct layout_unit_option){true, h};
        cs.writing = simple_tree_style(flush_tree(self), viewport.value)->writing;
        cs.env = core_layout_driver_inline_env_revision(self);
        PUSH(&root_specs,
             ((struct node_key_constraint_space_solver_triple){viewport.value, cs, SOLVER_BLOCK}));
    }
    struct slot_id_list dirty_emit = TAKE(&self->releafed);
    size_t saved_start = dirty_emit.count;
    size_t saved_end = dirty_emit.count;
    struct node_marks taken_marks = TAKE(&self->dirty_seen);
    struct flush_marks dirty_seen = {.first = taken_marks,
                                     .second = fragment_arena_clone(layout_job_arena(flush_job(self)))};
    struct driver_stats stats = {};
    struct slot_id_u8_map released = {};
    for (size_t pass = 1; pass <= FLUSH_MAX_PASSES; pass++) {
        struct revalidation_result res = {};
        struct layout_refusal refusal = {};
        if (!layout_job_txn_revalidate_roots(flush_job(self), root_specs, slices, &res, &refusal)) {
            *error = modal_refused(refusal);
            return false;
        }
        for (size_t index = 0; index < dirty_emit.count; index++) {
            if (index % 32 == 0)
                layout_checkpoints_charge(slices);
            struct slot_id slot = dirty_emit.at[index];
            struct node_key key = core_layout_slot_key(slot);
            if (dirty_emit.count > FLUSH_MARKS_LIMIT)
                node_marks_insert(&dirty_seen.first, key);
            struct node_meta *meta = flush_find_key(self, key);
            bool changed = false;
            int32_t first = 0;
            if (meta && meta->key.some) {
                struct measure_leaf *leaf = simple_tree_measured_leaf(flush_tree(self), meta->key.value);
                if (leaf) {
                    first = leaf->first_line(leaf->self);
                    changed = meta->first_baseline != first;
                }
            }
            if (changed) {
                core_layout_driver_save_meta(self, slot);
                flush_find_key(self, key)->first_baseline = first;
            }
        }
        bool any_moved = false;
        size_t removal = 0;
        for (uint32_t r = 0; r < res.retired.count; r++, removal++) {
            if (removal % 32 == 0)
                layout_checkpoints_charge(slices);
            any_moved |= flush_retire(self, &dirty_seen, &dirty_emit, res.retired.at[r]);
        }
        for (uint32_t r = 0; r < res.receipts.list.count; r++) {
            struct receipt_op_list ops = res.receipts.list.at[r].third.ops;
            for (uint32_t i = 0; i < ops.count; i++, removal++) {
                if (removal % 32 == 0)
                    layout_checkpoints_charge(slices);
                if (ops.at[i].kind == RECEIPT_OP_REMOVE)
                    any_moved |= flush_retire(self, &dirty_seen, &dirty_emit, ops.at[i].remove.key);
            }
        }
        // Removals are applied first. Where one took the boundary away, a box above it was
        // hidden in the turn, and what changed inside is hidden too.
        for (uint32_t r = 0; r < res.receipts.list.count; r++) {
            struct node_key receipt_root = res.receipts.list.at[r].first;
            bool is_layout_root = res.receipts.list.at[r].second;
            struct receipt_op_list ops = res.receipts.list.at[r].third.ops;
            struct slot_id_option boundary_slot = {};
            if (!is_layout_root)
                boundary_slot =
                    core_layout_driver_scene_slot(self, (struct node_key_u32_pair){receipt_root, 0});
            struct node_meta *boundary = boundary_slot.some ? flush_find(self, boundary_slot.value) : NULL;
            if (boundary && !boundary->participates)
                continue;
            for (uint32_t i = 0; i < ops.count; i++) {
                if (i % 32 == 0)
                    layout_checkpoints_charge(slices);
                struct slot_id_option_bool_pair applied =
                    core_layout_driver_apply_geometry_op(self, &ops.at[i], receipt_root, is_layout_root);
                any_moved |= applied.second;
                if (applied.first.some)
                    flush_marks_push(&dirty_seen, &dirty_emit, applied.first.value);
            }
        }
        // The first pass's removals and geometry edits already saved each box.
        // Absolute boxes and observations can queue other slots after this point.
        if (pass == 1)
            saved_end = dirty_emit.count;
        if (any_moved) {
            size_t abs_index = 0;
            EACH (abs, self->abs_nodes) {
                if (abs_index % 32 == 0)
                    layout_checkpoints_charge(slices);
                abs_index++;
                flush_marks_push(&dirty_seen, &dirty_emit, *abs);
            }
        }
        stats.solver_work += res.spent;
        stats.nodes_revalidated += res.nodes_revalidated;
        stats.full_roots += res.full_roots;
        stats.short_circuits += res.short_circuits;
        stats.child_questions += res.child_questions;
        bool more = false;
        if (!core_layout_driver_refresh_observations(self, slices, &dirty_emit, &released,
                                                     pass == FLUSH_MAX_PASSES, &more, error))
            return false;
        if (!more)
            break;
        // A self-moving inset can oscillate. Refuse the entire turn before emitting any frames.
        if (pass == FLUSH_MAX_PASSES) {
            *error = DRIVER_LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS;
            return false;
        }
    }
    size_t i = 0;
    while (i < dirty_emit.count) {
        if (i % 32 == 0)
            layout_checkpoints_charge(slices);
        size_t at = i;
        struct slot_id slot = dirty_emit.at[i];
        struct node_key key = core_layout_slot_key(slot);
        i++;
        struct node_meta *meta = flush_find_key(self, key);
        if (!meta)
            continue;
        bool left = node_meta_travel_left(meta).some;
        struct published_delta delta = {};
        if (meta->participates) {
            struct layout_point offset = core_layout_driver_placed_box_offset(self, slot, meta);
            int32_t first_line = meta->first_baseline;
            int32_t shrunk = 0;
            struct i32_x2_option settled = fit_settled(self, meta);
            if (settled.some) {
                shrunk = settled.value.at[0];
                first_line = settled.value.at[1];
            }
            int32_t width = layout_unit_raw(meta->size.width);
            int32_t height = layout_unit_raw(meta->size.height);
            int32_t baseline = layout_unit_raw(meta->baseline);
            baseline = baseline < 0 ? 0 : baseline > height ? height : baseline;
            delta.rect = (struct layout_seam_rect){
                .x = layout_unit_raw(offset.x),
                .y = layout_unit_raw(offset.y),
                .width = width,
                .height = height,
            };
            delta.baseline = baseline;
            delta.first_line = first_line;
            delta.shrunk = shrunk;
            delta.participates = true;
            delta.interior = SHARE(meta->interior);
            delta.left = left;
        }
        bool last_same = meta->last_delta.some && published_delta_equal(&meta->last_delta.value, &delta);
        if (!last_same) {
            // The children of such a scroll container move with the end of its content.
            if (left || (meta->last_delta.some && meta->last_delta.value.left)) {
                if (meta->key.some) {
                    struct node_key_list boxes = simple_tree_children(flush_tree(self), meta->key.value);
                    EACH (child, boxes) {
                        struct slot_id_option child_slot =
                            core_layout_driver_scene_slot(self, (struct node_key_u32_pair){*child, 0});
                        if (child_slot.some)
                            flush_marks_push(&dirty_seen, &dirty_emit, child_slot.value);
                    }
                }
            }
            struct layout_delta output = published_delta_to_delta(&delta, slot);
            if (!(saved_start <= at && at < saved_end))
                core_layout_driver_save_meta(self, slot);
            flush_find_key(self, key)->last_delta = (struct published_delta_option){true, delta};
            if (!emit(context, output, error))
                return false;
        }
    }
    self->dirty_seen = dirty_seen.first;
    node_marks_reclaim(&self->dirty_seen, layout_job_arena(flush_job(self)));
    dirty_emit.count = 0;
    self->releafed = dirty_emit;
    root_specs.count = 0;
    self->root_specs = root_specs;
    stats.host_measurements = self->asked->host;
    *out = stats;
    return true;
}
