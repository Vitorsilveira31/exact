// engine/core-layout/src/unmount.rs
#include "core-layout.h"

enum : size_t { ORPHANS_A_CALL = 8 };

static struct layout_job *unmount_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static struct node_meta *unmount_meta(struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
}

// unmount.rs:29-188
bool core_layout_driver_unmount_step(struct core_layout_driver *self, struct slot_id id, bool *out,
                                     struct core_fault *error) {
    struct unmount_removing u;
    struct unmounting_option prior = TAKE(&self->unmounting);
    if (prior.some && prior.value.kind == UNMOUNTING_REMOVING) {
        u = prior.value.removing;
    } else {
        // Otherwise the prior state is a restoring one, or there is none.
        struct slot_id_list parts;
        if (prior.some) {
            parts = prior.value.restoring.second;
        } else {
            struct node_meta *meta = unmount_meta(self, id);
            parts = core_layout_driver_table_before_unmount(self, id,
                                                            meta ? meta->parent : (struct slot_id_option){});
        }
        uint32_t now = parts.count < ORPHANS_A_CALL ? parts.count : ORPHANS_A_CALL;
        if (!core_layout_driver_restore_table_parts(self, SUBLIST(parts, 0, now), error))
            return false;
        parts = SUBLIST(parts, now, parts.count);
        if (parts.count) {
            self->unmounting =
                (struct unmounting_option){true, {.kind = UNMOUNTING_RESTORING, .restoring = {id, parts}}};
            *out = false;
            return true;
        }
        core_layout_driver_forget_observations(self, id);
        struct node_meta *old =
            layout_pages_pages_node_meta_box_remove(&self->nodes, node_key_slot(core_layout_slot_key(id)));
        if (!old) {
            *out = true;
            return true;
        }
        core_layout_driver_set_math_tracked(self, id, false);
        struct size_option root_at = {};
        if (node_meta_viewport(old).some) {
            for (uint32_t i = 0; i < self->roots.count && !root_at.some; i++)
                if (slot_id_equal(self->roots.at[i], id))
                    root_at = (struct size_option){true, i};
        }
        if (root_at.some)
            REMOVE(&self->roots, root_at.value, 1);
        bool was_abs = self->abs_nodes.count != 0 && slot_id_set_remove(&self->abs_nodes, id);
        core_layout_driver_clear_inline_lines(self, id);
        core_layout_driver_clear_inline_run_children(self, id);
        struct bool_solver_pair_option old_button = {};
        struct node_key_list orphans = {};
        if (old->key.some) {
            struct node_key key = old->key.value;
            layout_pages_pages_slot_id_remove(&self->key_to_slot, node_key_slot(key));
            if (self->buttons && self->buttons->count) {
                struct bool_solver_pair removed;
                if (node_key_bool_solver_pair_map_remove(self->buttons, key, &removed))
                    old_button = (struct bool_solver_pair_option){true, removed};
            }
            struct node_key_list children = simple_tree_children(layout_job_tree(unmount_job(self)), key);
            orphans = COPY(children);
            layout_job_txn_remove_begin(unmount_job(self), key);
        }
        u = (struct unmount_removing){
            .slot = id,
            .old = old,
            .root_at = root_at,
            .was_abs = was_abs,
            .old_button = old_button,
            .removed = false,
            .orphans = orphans,
        };
    }
    struct layout_job *job = unmount_job(self);
    if (!u.removed) {
        if (u.old->key.some) {
            if (!layout_job_txn_remove_step(job)) {
                self->unmounting =
                    (struct unmounting_option){true, {.kind = UNMOUNTING_REMOVING, .removing = u}};
                *out = false;
                return true;
            }
            struct node_key_option viewport = node_meta_viewport(u.old);
            if (viewport.some) {
                // A viewport's one child is the root just removed, so it has no
                // child to orphan and its removal is complete in its first step.
                layout_job_txn_remove_begin(job, viewport.value);
                (void)layout_job_txn_remove_step(job);
            }
        }
        u.removed = true;
    }
    uint32_t taken = u.orphans.count < ORPHANS_A_CALL ? u.orphans.count : ORPHANS_A_CALL;
    for (uint32_t i = 0; i < taken; i++) {
        struct node_key child_key = u.orphans.at[i];
        struct slot_id_option found =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(child_key));
        if (!found.some)
            continue;
        struct slot_id child_slot = found.value;
        core_layout_driver_save_meta(self, child_slot);
        // A box left without a parent is a root in a viewport of its own.
        enum layout_kind kind = LAYOUT_KIND_CONTAINER;
        struct constraints space = {};
        // A root is the box that has a viewport: the list of roots is not searched.
        bool was_root = false;
        struct node_meta *cm = unmount_meta(self, child_slot);
        if (cm) {
            kind = cm->kind;
            struct constraints_option root_space = node_meta_root_space(cm);
            if (root_space.some)
                space = root_space.value;
            was_root = node_meta_viewport(cm).some;
        }
        struct style_box_style *vp = core_layout_driver_viewport_box_style(self, space);
        struct node_key viewport = layout_job_txn_insert_shared(job, (struct node_key_option){}, vp);
        layout_job_txn_reparent(job, child_key, viewport, 0);
        struct node_meta *mine = layout_pages_pages_node_meta_box_find_mut(
            &self->nodes, node_key_slot(core_layout_slot_key(child_slot)));
        if (mine) {
            mine->parent = (struct slot_id_option){};
            node_meta_root_mut(mine)->viewport = (struct node_key_option){true, viewport};
        }
        if (self->buttons) {
            if (kind == LAYOUT_KIND_BUTTON_BOX) {
                struct style_box_style style =
                    style_box_style_clone(simple_tree_style(layout_job_tree(job), child_key));
                core_layout_driver_update_button_registration(self, child_key, kind, &style);
            } else {
                core_layout_driver_set_button_entry(self, child_key, (struct bool_solver_pair_option){});
            }
        }
        if (!was_root) {
            PUSH(&self->roots, child_slot);
            if (self->txn_active)
                undo_log_push(&self->undo,
                              (struct driver_undo){.kind = DRIVER_UNDO_ROOT_ADDED, .root_added = child_slot});
        }
    }
    u.orphans = SUBLIST(u.orphans, taken, u.orphans.count);
    if (u.orphans.count) {
        self->unmounting = (struct unmounting_option){true, {.kind = UNMOUNTING_REMOVING, .removing = u}};
        *out = false;
        return true;
    }
    struct node_meta *old = u.old;
    struct size_option root_at = u.root_at;
    bool was_abs = u.was_abs;
    struct bool_solver_pair_option old_button = u.old_button;
    // A caption leaves its button's list; the captions of a box removed become
    // roots, as the core makes them.
    if (old->is_caption && old->parent.some) {
        struct slot_id parent = old->parent.value;
        core_layout_driver_mark_button_dirty(self, parent);
        struct slot_id_list *holder_captions;
        if (!core_layout_driver_captions_mut(self, parent, &holder_captions, error))
            return false;
        RETAIN(c, holder_captions, !slot_id_equal(*c, id));
    }
    core_layout_driver_clear_text_runs(self, id);
    struct f32_f32_pair_option intrinsic = {};
    struct f32_f32_pair pair;
    if (slot_id_f32_f32_pair_map_remove(&self->intrinsic, id, &pair))
        intrinsic = (struct f32_f32_pair_option){true, pair};
    struct slice_option reservation = {};
    struct slice text;
    if (slot_id_slice_map_remove(&self->reservations, id, &text))
        reservation = (struct slice_option){true, text};
    core_layout_driver_set_face_room(self, id, (struct f32_i32_pair_option){});
    bool covered = slot_id_set_remove(&self->covered, id);
    core_layout_driver_forget_aside(self, id);
    struct slot_id_list *captions = SHARE(old->captions);
    if (self->txn_active) {
        if (intrinsic.some)
            undo_log_push(&self->undo,
                          (struct driver_undo){.kind = DRIVER_UNDO_INTRINSIC, .intrinsic = {id, intrinsic}});
        if (reservation.some)
            undo_log_push(&self->undo, (struct driver_undo){.kind = DRIVER_UNDO_RESERVATION,
                                                            .reservation = {id, reservation}});
        if (covered)
            undo_log_push(&self->undo,
                          (struct driver_undo){.kind = DRIVER_UNDO_COVERED, .covered = {id, true}});
        undo_log_push(&self->undo, (struct driver_undo){.kind = DRIVER_UNDO_REMOVE,
                                                        .remove = {.slot = id,
                                                                   .old = old,
                                                                   .root_at = root_at,
                                                                   .was_abs = was_abs,
                                                                   .old_button = old_button}});
    }
    if (captions) {
        EACH (caption, *captions) {
            if (!core_layout_driver_uncaption(self, *caption, (struct node_key_option){}, error))
                return false;
        }
    }
    *out = true;
    return true;
}
