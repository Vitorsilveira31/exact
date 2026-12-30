// engine/core-layout/src/lib.rs
#include "core-layout.h"

enum : size_t { KEPT_STYLES = 8 };

static void core_layout_driver_undo_one(struct core_layout_driver *self, struct driver_undo item);

// The open layout job behind the driver, as the job's own methods take it.
static struct layout_job *driver_layout_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static bool slot_list_has(struct slot_id_list *list, struct slot_id slot) {
    EACH (item, *list)
        if (slot_id_equal(*item, slot))
            return true;
    return false;
}

static struct slot_id_list slot_list_of(struct slot_id_set set) {
    struct slot_id_list out = {};
    EACH (slot, set)
        PUSH(&out, *slot);
    return out;
}

// lib.rs:81-82 (the box of a slot stays in the top layer)
static bool top_layer_stays(struct core_layout_driver *self, struct slot_id slot) {
    const struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    return meta && node_meta_in_top_layer(meta);
}

// lib.rs:65-71
bool core_layout_set_member(struct slot_id_set *set, struct slot_id slot, bool present) {
    if (present)
        return slot_id_set_add(set, slot);
    return slot_id_set_remove(set, slot);
}

// lib.rs:73-82
bool core_layout_captions_children(enum layout_kind kind) {
    return kind == LAYOUT_KIND_BUTTON || kind == LAYOUT_KIND_SVG || kind == LAYOUT_KIND_WEB_VIEW
           || kind == LAYOUT_KIND_VIDEO || kind == LAYOUT_KIND_NATIVE_VIEW
           || layout_kind_is_form_control(kind);
}

// lib.rs:84-89
struct node_key core_layout_slot_key(struct slot_id slot) {
    return (struct node_key){slot.slot, slot.generation};
}

// lib.rs:133-135
struct live_job_simple_tree_layout_releases *driver_job_deref(struct driver_job *self) {
    if (!self->value.some)
        UNREACHABLE("open layout session");
    return &self->value.value;
}

// lib.rs:251-253
bool core_layout_style_candidate(const struct computed_style *old, const struct computed_style *new) {
    return value_style_value_equal(old->width, new->width)
           && (new->position != 2 || value_style_value_equal(old->insets.at[0], new->insets.at[0]));
}

// lib.rs:257-259
struct layout_releases core_layout_driver_own_retire(struct core_layout_driver self) {
    struct layout_releases_option released = core_layout_driver_detach(&self);
    if (!released.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return released.value;
}

// lib.rs:261-287
struct layout_releases_option core_layout_driver_detach(struct core_layout_driver *self) {
    struct live_job_simple_tree_layout_releases_option taken = TAKE(&self->job.value);
    if (!taken.some)
        return (struct layout_releases_option){};
    struct live_job_simple_tree_layout_releases job = taken.value;
    const struct fragment_arena *arena = layout_job_arena(live_job_simple_tree_layout_releases_deref(&job));
    layout_pages_pages_node_meta_box_retire(TAKE(&self->nodes), arena);
    layout_pages_pages_slot_id_retire(TAKE(&self->key_to_slot), arena);
    undo_log_retire(TAKE(&self->undo), arena);
    fragment_arena_retire_values_slot_id(arena, slot_list_of(TAKE(&self->abs_nodes)));
    struct box_math *math = TAKE(&self->math);
    if (math)
        fragment_arena_retire_values_slot_id(arena, slot_list_of(math->nodes));
    struct inline_state *inline_ = TAKE(&self->inline_);
    if (inline_) {
        struct slot_id_lines_id_pair_list lines = {};
        EACH (entry, inline_->lines)
            PUSH(&lines, {entry->key, entry->value});
        fragment_arena_retire_values_slot_id_lines_id_pair(arena, lines);
        struct slot_id_node_key_list_pair_list run_children = {};
        EACH (entry, inline_->run_children)
            PUSH(&run_children, {entry->key, entry->value});
        fragment_arena_retire_values_slot_id_node_key_list_pair(arena, run_children);
    }
#if EXACT_APPLE
    struct spacing_spacing *spacing = TAKE(&self->spacing);
    if (spacing) {
        struct slot_id_f32_x2_pair_list taken_margins = {};
        EACH (entry, spacing->taken)
            PUSH(&taken_margins, {entry->key, entry->value});
        fragment_arena_retire_values_slot_id_f32_x2_pair(arena, taken_margins);
    }
#endif
    node_marks_reclaim(&self->meta_saved, arena);
    node_marks_reclaim(&self->text_saved, arena);
    node_marks_reclaim(&self->dirty_seen, arena);
    struct text_edit_option edit = TAKE(&self->text_edit);
    if (edit.some)
        text_edit_retire(edit.value, arena);
    return (struct layout_releases_option){true, live_job_simple_tree_layout_releases_retire(job)};
}

// lib.rs:291-335
bool core_layout_driver_commit_step(struct core_layout_driver *self, struct job_budget *budget) {
    if (!layout_job_commit_txn(driver_layout_job(self), budget))
        return false;
    while (!undo_log_is_empty(&self->undo)) {
        if (!job_budget_charge(budget, 1))
            return false;
        for (uint32_t i = 0; i < 32; i++) {
            if (!undo_log_pop(&self->undo).some)
                break;
        }
    }
    size_t dropped = self->styled.count > KEPT_STYLES ? self->styled.count - KEPT_STYLES : 0;
    REMOVE(&self->styled, 0, dropped);
    // The turn's end can release a calculation that only such a style names.
    const struct calc_table *calc = simple_tree_calc_table(layout_job_tree(driver_layout_job(self)));
    RETAIN(solved, &self->styled, !calc_table_can_release(calc, solved->third));
    RETAIN(slot, &self->top_layer, top_layer_stays(self, *slot));
    self->observations_before = nullptr;
    self->styled_before =
        (struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option){};
    self->viewport_space_before = (struct constraints_option){};
    self->safe_area_before = (struct i32_x4_option){};
    self->env_before = (struct env_layout_env_box_option){};
    self->tables_before = (struct table_tables_box_option){};
    core_layout_driver_commit_math(self);
    core_layout_driver_finish_turn(self);
    return true;
}

// lib.rs:337-373
struct u64_option core_layout_driver_rollback_step(struct core_layout_driver *self,
                                                   struct job_budget *budget) {
    if (!self->rollback_count.some) {
        struct size_option rolled = layout_job_rollback_txn(driver_layout_job(self), budget);
        if (!rolled.some)
            return (struct u64_option){};
        self->rollback_count = (struct size_option){true, rolled.value + undo_log_len(&self->undo)};
    }
    while (!undo_log_is_empty(&self->undo)) {
        if (!job_budget_charge(budget, 1))
            return (struct u64_option){};
        for (uint32_t i = 0; i < 32; i++) {
            struct driver_undo_option item = undo_log_pop(&self->undo);
            if (!item.some)
                break;
            core_layout_driver_undo_one(self, item.value);
        }
    }
    self->observations = TAKE(&self->observations_before);
    // A leaf the turn replaced is put back: nothing is to be published again.
    self->releafed.count = 0;
    auto prev_styled = TAKE(&self->styled_before);
    if (prev_styled.some)
        self->styled = prev_styled.value;
    auto prev_viewport_space = TAKE(&self->viewport_space_before);
    if (prev_viewport_space.some)
        self->viewport_space = prev_viewport_space.value;
    auto prev_safe_area = TAKE(&self->safe_area_before);
    if (prev_safe_area.some)
        self->safe_area = prev_safe_area.value;
    auto prev_env = TAKE(&self->env_before);
    if (prev_env.some)
        self->env = prev_env.value;
    auto prev_tables = TAKE(&self->tables_before);
    if (prev_tables.some)
        self->tables = prev_tables.value;
    core_layout_driver_rollback_math(self);
    core_layout_driver_finish_turn(self);
    struct size_option count = TAKE(&self->rollback_count);
    return (struct u64_option){count.some, count.value};
}

// lib.rs:375-482
static void core_layout_driver_undo_one(struct core_layout_driver *self, struct driver_undo item) {
    switch (item.kind) {
    case DRIVER_UNDO_INSERT:
        layout_pages_pages_node_meta_box_remove(&self->nodes,
                                                node_key_slot(core_layout_slot_key(item.insert.slot)));
        if (item.insert.key.some)
            layout_pages_pages_slot_id_remove(&self->key_to_slot, node_key_slot(item.insert.key.value));
        if (item.insert.was_root)
            RETAIN(root, &self->roots, !slot_id_equal(*root, item.insert.slot));
        if (item.insert.was_abs)
            slot_id_set_remove(&self->abs_nodes, item.insert.slot);
        break;
    case DRIVER_UNDO_TEXT: {
        struct node_meta *meta = layout_pages_pages_node_meta_box_find_mut(
            &self->nodes, node_key_slot(core_layout_slot_key(item.text.slot)));
        if (!meta)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        meta->text = item.text.text;
        meta->leaf_stale = item.text.stale;
        break;
    }
    case DRIVER_UNDO_META:
        layout_pages_pages_node_meta_box_insert(
            &self->nodes, node_key_slot(core_layout_slot_key(item.meta.slot)), item.meta.old);
        break;
    case DRIVER_UNDO_REMOVE: {
        struct node_meta *old = item.remove.old;
        if (old->key.some) {
            layout_pages_pages_slot_id_insert(&self->key_to_slot, node_key_slot(old->key.value),
                                              item.remove.slot);
            if (self->buttons && item.remove.old_button.some)
                node_key_bool_solver_pair_map_put(self->buttons, old->key.value,
                                                  item.remove.old_button.value);
        }
        layout_pages_pages_node_meta_box_insert(&self->nodes,
                                                node_key_slot(core_layout_slot_key(item.remove.slot)), old);
        if (item.remove.root_at.some && !slot_list_has(&self->roots, item.remove.slot)) {
            size_t len = self->roots.count;
            size_t at = item.remove.root_at.value;
            INSERT(&self->roots, at < len ? at : len, item.remove.slot);
        }
        if (item.remove.was_abs)
            slot_id_set_add(&self->abs_nodes, item.remove.slot);
        break;
    }
    case DRIVER_UNDO_ROOT_ADDED:
        RETAIN(root, &self->roots, !slot_id_equal(*root, item.root_added));
        break;
    case DRIVER_UNDO_ROOT_REMOVED:
        if (!slot_list_has(&self->roots, item.root_removed.slot)) {
            size_t len = self->roots.count;
            INSERT(&self->roots, item.root_removed.at < len ? item.root_removed.at : len,
                   item.root_removed.slot);
        }
        break;
    case DRIVER_UNDO_ABSOLUTE:
        core_layout_set_member(&self->abs_nodes, item.absolute.first, item.absolute.second);
        break;
    case DRIVER_UNDO_MATH_READER:
        if (!self->math)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        core_layout_set_member(&self->math->nodes, item.math_reader.first, item.math_reader.second);
        break;
    case DRIVER_UNDO_INLINE_LINES:
        if (!self->inline_)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (item.inline_lines.second.some)
            slot_id_lines_id_map_put(&self->inline_->lines, item.inline_lines.first,
                                     item.inline_lines.second.value);
        else
            slot_id_lines_id_map_remove(&self->inline_->lines, item.inline_lines.first, nullptr);
        break;
    case DRIVER_UNDO_RUN_CHILDREN:
        if (!self->inline_)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (item.run_children.second.some)
            slot_id_node_key_list_map_put(&self->inline_->run_children, item.run_children.first,
                                          item.run_children.second.value);
        else
            slot_id_node_key_list_map_remove(&self->inline_->run_children, item.run_children.first, nullptr);
        break;
    case DRIVER_UNDO_INTRINSIC:
        if (item.intrinsic.second.some)
            slot_id_f32_f32_pair_map_put(&self->intrinsic, item.intrinsic.first, item.intrinsic.second.value);
        else
            slot_id_f32_f32_pair_map_remove(&self->intrinsic, item.intrinsic.first, nullptr);
        break;
    case DRIVER_UNDO_RESERVATION:
        if (item.reservation.second.some)
            slot_id_slice_map_put(&self->reservations, item.reservation.first, item.reservation.second.value);
        else
            slot_id_slice_map_remove(&self->reservations, item.reservation.first, nullptr);
        break;
    case DRIVER_UNDO_FACE_ROOM:
#if !EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES
        if (item.face_room.second.some)
            slot_id_f32_i32_pair_map_put(&self->face_rooms.at[0], item.face_room.first,
                                         item.face_room.second.value);
        else
            slot_id_f32_i32_pair_map_remove(&self->face_rooms.at[0], item.face_room.first, nullptr);
#endif
        break;
    case DRIVER_UNDO_TEXT_RUNS:
        if (item.text_runs.second.some)
            slot_id_owned_text_run_list_map_put(&self->text_runs, item.text_runs.first,
                                                item.text_runs.second.value);
        else
            slot_id_owned_text_run_list_map_remove(&self->text_runs, item.text_runs.first, nullptr);
        break;
    case DRIVER_UNDO_COVERED:
        core_layout_set_member(&self->covered, item.covered.first, item.covered.second);
        break;
#if EXACT_APPLE
    case DRIVER_UNDO_SPACED:
        if (!self->spacing)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (item.spaced.second.some)
            slot_id_f32_x2_map_put(&self->spacing->taken, item.spaced.first, item.spaced.second.value);
        else
            slot_id_f32_x2_map_remove(&self->spacing->taken, item.spaced.first, nullptr);
        break;
#endif
    case DRIVER_UNDO_ASIDES:
        self->asides = item.asides;
        break;
    case DRIVER_UNDO_DIRTY_BUTTON:
        core_layout_set_member(&self->dirty_buttons, item.dirty_button.first, item.dirty_button.second);
        break;
#if EXACT_IOS
    case DRIVER_UNDO_TITLE_INSETS:
        self->title_insets = item.title_insets;
        break;
#endif
    case DRIVER_UNDO_KEYED:
        layout_pages_pages_slot_id_remove(&self->key_to_slot, node_key_slot(item.keyed));
        break;
    case DRIVER_UNDO_BUTTON_CHANGED:
        if (self->buttons) {
            if (item.button_changed.old.some)
                node_key_bool_solver_pair_map_put(self->buttons, item.button_changed.key,
                                                  item.button_changed.old.value);
            else
                node_key_bool_solver_pair_map_remove(self->buttons, item.button_changed.key, nullptr);
        }
        break;
    }
}

// lib.rs:485-488
void core_layout_driver_poll_releases(struct core_layout_driver *self) {
    struct job_budget budget = job_budget_new(1);
    layout_releases_step(live_job_simple_tree_layout_releases_releases(driver_job_deref(&self->job)),
                         &budget);
    layout_job_drain_releases(driver_layout_job(self), 32);
}

// lib.rs:490-551
struct core_layout_driver core_layout_driver_new(struct solver_registry registry,
                                                 struct node_key_bool_solver_pair_map *buttons) {
    return (struct core_layout_driver){
        .job.value = {true, live_job_simple_tree_layout_releases_new(layout_releases_default(), 1, 1,
                                                                     simple_tree_default(), registry)},
        .key_to_slot = layout_pages_pages_slot_id_default(),
        .nodes = layout_pages_pages_node_meta_box_default(),
        .roots = {},
        .top_layer = {},
        .abs_nodes = {},
        .buttons = buttons,
        .measurer = BOX(text_source_default()),
        .asked = BOX((struct leaf_asked){}),
        .txn_active = false,
        .rollback_count = {},
        .releafed = {},
        .root_specs = {},
        .undo = {},
        .text_edit = {},
        .meta_saved = {},
        .text_saved = {},
        .dirty_seen = {},
        .styled = {},
        .styled_before = {},
        .default_viewport = nullptr,
        .intrinsic = {},
        .reservations = {},
        .face_rooms = {},
        .names_titles = false,
        .text_runs = {},
        .viewport_space = {},
        .viewport_space_before = {},
        .safe_area = {},
        .safe_area_before = {},
        .env = nullptr,
        .env_before = {},
        .covered = {},
#if EXACT_APPLE
        .spacing = nullptr,
#endif
        .asides = {},
        .math = nullptr,
        .math_slot = {},
        .inset_changes = {},
        .refused_style = {},
        .observations = nullptr,
        .observations_before = nullptr,
        .tables = nullptr,
        .tables_before = {},
        .terminal_tables = false,
        .native_button_sizing = false,
        .dirty_buttons = {},
        .title_insets = flush_title_insets(0.0f),
        .unmounting = {},
        .tracks = nullptr,
        .tracks_context = nullptr,
        .typography = nullptr,
        .late_shaper = {},
        .inline_ = nullptr,
    };
}

// lib.rs:555-583
bool core_layout_driver_new_box(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind,
                                const struct computed_style *style, const struct driver_text *text,
                                bool markdown, struct node_key_option parent, struct constraints space,
                                struct node_key_node_key_option_computed_style_shared_triple *out,
                                struct core_fault *error) {
    bool modal = layout_kind_is_top_layer(kind) && parent.some;
    struct computed_style_shared_style_box_style_shared_pair styled;
    if (!core_layout_driver_styled(self, id, kind, style, space, &styled, error))
        return false;
    struct node_key_option viewport = {};
    if (!parent.some || modal) {
        struct style_box_style *viewport_style = core_layout_driver_viewport_box_style(self, space);
        viewport = (struct node_key_option){true, layout_job_txn_insert_shared(driver_layout_job(self),
                                                                               (struct node_key_option){},
                                                                               viewport_style)};
    }
    struct node_key_option host = modal ? viewport : (parent.some ? parent : viewport);
    struct node_key key = layout_job_txn_insert_shared(driver_layout_job(self), host, SHARE(styled.second));
    if (core_layout_driver_uses_measured_leaf(self, kind, style)) {
        struct measure_leaf *leaf = core_layout_driver_make_leaf(self, id, kind, style, text, markdown);
        layout_job_txn_set_leaf(driver_layout_job(self), key, leaf);
    } else {
        core_layout_driver_sync_inline_text(self, key, kind, style, text);
    }
    if (kind == LAYOUT_KIND_BUTTON_BOX)
        core_layout_driver_update_button_registration(self, key, kind, styled.second);
    *out = (struct node_key_node_key_option_computed_style_shared_triple){key, viewport, styled.first};
    return true;
}

// lib.rs:587-594
void core_layout_driver_save_meta(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->txn_active || !node_marks_insert(&self->meta_saved, core_layout_slot_key(slot)))
        return;
    struct node_meta *old =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    if (old)
        undo_log_push(&self->undo, (struct driver_undo){.kind = DRIVER_UNDO_META,
                                                        .meta = {slot, BOX(node_meta_clone(old))}});
}

// lib.rs:597-599
struct node_key_option core_layout_driver_key_of(struct core_layout_driver *self, struct slot_id slot) {
    const struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    return meta ? meta->key : (struct node_key_option){};
}

// lib.rs:601-605
void core_layout_driver_set_abs(struct core_layout_driver *self, struct slot_id slot, bool is_abs) {
    if (core_layout_set_member(&self->abs_nodes, slot, is_abs) && self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){.kind = DRIVER_UNDO_ABSOLUTE, .absolute = {slot, !is_abs}});
}
