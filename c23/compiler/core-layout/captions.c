// engine/core-layout/src/captions.rs
#include "core-layout.h"

static struct slot_id_option core_layout_driver_owning_button_slot(struct core_layout_driver *self,
                                                                   struct slot_id slot);

// The record of a slot, or null when there is none.
static struct node_meta *captions_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

// The open layout job behind the driver.
static struct layout_job *captions_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static bool captions_list_has(const struct slot_id_list *list, struct slot_id slot) {
    EACH (item, *list)
        if (slot_id_equal(*item, slot))
            return true;
    return false;
}

// captions.rs:7-15
// Find the native button or pop-up whose size depends on this caption.
static struct slot_id_option core_layout_driver_owning_button_slot(struct core_layout_driver *self,
                                                                   struct slot_id slot) {
    for (;;) {
        const struct node_meta *meta = captions_meta(self, slot);
        if (!meta)
            return (struct slot_id_option){};
        if (!meta->is_caption) {
            if (node_meta_owns_caption(meta))
                return (struct slot_id_option){true, slot};
            return (struct slot_id_option){};
        }
        if (!meta->parent.some)
            return (struct slot_id_option){};
        slot = meta->parent.value;
    }
}

// captions.rs:18-28
// Record a native button owner whose caption text or style changed (`LLP 1258.003` D1).
void core_layout_driver_mark_button_dirty(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->native_button_sizing)
        return;
    struct slot_id_option button = core_layout_driver_owning_button_slot(self, slot);
    if (!button.some)
        return;
    if (slot_id_set_add(&self->dirty_buttons, button.value) && self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){DRIVER_UNDO_DIRTY_BUTTON, .dirty_button = {button.value, false}});
}

// captions.rs:30-73
void core_layout_driver_collect_button_caption(struct core_layout_driver *self, const struct node_meta *owner,
                                               struct builder *label,
                                               struct font_size_option *first_caption_font,
                                               struct slot_id_option *symbol, bool *custom_caption) {
    if (!owner->captions)
        return;
    EACH (item, *owner->captions) {
        struct slot_id child = *item;
        struct node_meta *meta = captions_meta(self, child);
        if (!meta)
            continue;
        if (meta->style->display == VALUE_DISPLAY_NONE)
            continue;
#if EXACT_BUTTON_METRICS
        if (button_has_custom_caption_style(meta->style))
            *custom_caption = true;
#endif
        if (meta->kind == LAYOUT_KIND_TEXT || meta->kind == LAYOUT_KIND_ABSENT_TEXT) {
            struct slice text = slice_trim(driver_text_deref(&meta->text));
            bool listed =
                core_layout_driver_looks_for_titles(self) && slot_id_slice_map_has(self->reservations, child);
            if (!first_caption_font->some && (listed || text.length != 0))
                *first_caption_font =
                    (struct font_size_option){true, points_font_size(meta->kind, meta->style)};
            if (text.length != 0) {
                if (label->length != 0)
                    put_byte(label, ' ');
                put(label, text);
            }
        }
        if (meta->kind == LAYOUT_KIND_IMAGE && !symbol->some) {
            if (label->length != 0)
                *custom_caption = true;
            *symbol = (struct slot_id_option){true, child};
        }
        core_layout_driver_collect_button_caption(self, meta, label, first_caption_font, symbol,
                                                  custom_caption);
    }
}

// captions.rs:75-84
bool core_layout_driver_captions_mut(struct core_layout_driver *self, struct slot_id holder,
                                     struct slot_id_list **out, struct core_fault *error) {
    core_layout_driver_save_meta(self, holder);
    struct node_meta *parent =
        layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(holder)));
    if (!parent) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    if (!parent->captions)
        parent->captions = NEW(struct slot_id_list);
    OWN(&parent->captions, slot_id_list_clone(*parent->captions));
    *out = parent->captions;
    return true;
}

// captions.rs:90-141
// A caption that leaves its button becomes a box of the solvers: a root in a viewport of its own,
// or a child of `parent`. Its own captions follow it unless it is itself a native button.
bool core_layout_driver_uncaption(struct core_layout_driver *self, struct slot_id slot,
                                  struct node_key_option parent, struct core_fault *error) {
    const struct node_meta *found =
        layout_pages_pages_node_meta_box_get(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    if (!found || !found->is_caption || found->kind == LAYOUT_KIND_METADATA)
        return true;
    enum layout_kind kind = found->kind;
    struct computed_style *style = SHARE(found->style);
    struct driver_text text = driver_text_clone(&found->text);
    struct constraints_option root_space = node_meta_root_space(found);
    struct constraints space = root_space.some ? root_space.value : (struct constraints){};
    bool markdown = found->markdown;
    core_layout_driver_save_meta(self, slot);
    struct node_key_node_key_option_computed_style_shared_triple made = {};
    TRY(core_layout_driver_new_box(self, slot, kind, style, &text, markdown, parent, space, &made, error));
    layout_pages_pages_slot_id_insert(&self->key_to_slot, node_key_slot(made.first), slot);
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_KEYED, .keyed = made.first});
    bool is_leaf = core_layout_driver_uses_measured_leaf(self, kind, style);
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    meta->key = (struct node_key_option){true, made.first};
    meta->is_caption = false;
    meta->style = made.third;
    if (is_leaf)
        PUSH(&self->releafed, slot);
    if (!parent.some)
        meta->parent = (struct slot_id_option){};
    if (made.second.some) {
        node_meta_root_mut(meta)->viewport = made.second;
        if (!captions_list_has(&self->roots, slot)) {
            if (parent.some)
                PUSH(&self->top_layer, slot);
            PUSH(&self->roots, slot);
            if (self->txn_active)
                undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_ROOT_ADDED, .root_added = slot});
        }
    }
    struct slot_id_option owner = meta->parent;
    if (!core_layout_captions_children(kind) && kind != LAYOUT_KIND_TEXT && kind != LAYOUT_KIND_ABSENT_TEXT) {
        struct slot_id_list *children = TAKE(&meta->captions);
        if (children) {
            EACH (caption, *children) {
                TRY(core_layout_driver_uncaption(self, *caption, (struct node_key_option){true, made.first},
                                                 error));
            }
        }
    }
    core_layout_driver_table_on_mount(self, slot, owner, kind);
    return true;
}

// captions.rs:143-158
void core_layout_driver_set_button_entry(struct core_layout_driver *self, struct node_key key,
                                         struct bool_solver_pair_option entry) {
    struct node_key_bool_solver_pair_map *map = self->buttons;
    if (!map)
        return;
    if (!entry.some && !map->count)
        return;
    struct bool_solver_pair *previous = node_key_bool_solver_pair_map_get(*map, key);
    struct bool_solver_pair_option old =
        previous ? (struct bool_solver_pair_option){true, *previous} : (struct bool_solver_pair_option){};
    if (entry.some)
        node_key_bool_solver_pair_map_put(map, key, entry.value);
    else
        node_key_bool_solver_pair_map_remove(map, key, nullptr);
    if (!bool_solver_pair_option_equal(old, entry) && self->txn_active)
        undo_log_push(&self->undo,
                      (struct driver_undo){DRIVER_UNDO_BUTTON_CHANGED, .button_changed = {key, old}});
}

// captions.rs:162-184
// A button box's rule, read from the box its solver places it in: its parent, or a root's
// viewport, a block.
void core_layout_driver_update_button_registration(struct core_layout_driver *self, struct node_key key,
                                                   enum layout_kind kind,
                                                   const struct style_box_style *box_style) {
    if (!self->buttons)
        return;
    if (kind != LAYOUT_KIND_BUTTON_BOX) {
        core_layout_driver_set_button_entry(self, key, (struct bool_solver_pair_option){});
        return;
    }
    struct simple_tree *tree = layout_job_tree(captions_job(self));
    struct node_key_option parent = simple_tree_parent(tree, key);
    struct style_display_option parent_display = {};
    if (parent.some)
        parent_display = (struct style_display_option){true, simple_tree_style(tree, parent.value)->display};
    bool fits = button_fits(box_style, parent_display);
    enum solver inner = SOLVER_BLOCK;
    if (box_style->display == STYLE_DISPLAY_FLEX)
        inner = SOLVER_FLEX;
    else if (box_style->display == STYLE_DISPLAY_GRID)
        inner = SOLVER_GRID;
    core_layout_driver_set_button_entry(self, key, (struct bool_solver_pair_option){true, {fits, inner}});
}

// captions.rs:188-205
// Give a box its solver's style. A button box in it is sized by a rule that the box's display
// selects.
void core_layout_driver_set_solver_style(struct core_layout_driver *self, struct node_key key,
                                         struct style_box_style *style) {
    struct layout_job *job = captions_job(self);
    bool redisplayed = simple_tree_style(layout_job_tree(job), key)->display != style->display;
    layout_job_txn_set_shared_style(job, key, style);
    if (!redisplayed || !self->buttons || !self->buttons->count)
        return;
    uint32_t count = simple_tree_children(layout_job_tree(job), key).count;
    for (uint32_t idx = 0; idx < count; idx++) {
        struct node_key child = simple_tree_children(layout_job_tree(job), key).at[idx];
        struct slot_id_option slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(child));
        const struct node_meta *button = slot.some ? captions_meta(self, slot.value) : nullptr;
        if (button && button->kind == LAYOUT_KIND_BUTTON_BOX) {
            struct style_box_style box_style =
                style_box_style_clone(simple_tree_style(layout_job_tree(job), child));
            core_layout_driver_update_button_registration(self, child, LAYOUT_KIND_BUTTON_BOX, &box_style);
            layout_job_mark_dirty(job, child);
        }
    }
}
