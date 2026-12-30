// scene/src/snapshot.rs
#include "scene.h"

#if EXACT_IOS && !EXACT_NATIVE
static struct u32_u32_pair entry_partition(const struct scene_entry *entry) {
    if (scene_entry_presenter_live(entry))
        return (struct u32_u32_pair){entry->modal_group, UINT32_MAX};
    return (struct u32_u32_pair){entry->outlet, entry->column & 3};
}

// The portable iOS catalogue has no entry index. Recompute the visible stack for each outlet.
static void snapshot_snapshot_cover_reference(struct snapshot_snapshot *self) {
    struct u32_u32_pair_u32_map top = {};
    struct u32_u32_pair partition = {};
    struct u32_u32_pair modal = {};
    bool tabbed = false, pending = false;
    EACH (row, snapshot_snapshot_ordered_entries(self)) {
        const struct scene_entry *entry = &(*row)->first;
        bool selected = scene_entry_stack(entry).some;
        if (selected) {
            if (!tabbed) {
                tabbed = true;
                modal = (struct u32_u32_pair){};
            }
            pending = entry->outlet == 0;
        } else if (tabbed) {
            continue;
        }
        uint32_t order = scene_entry_stack_order(entry);
        if (entry->modal_group && !scene_entry_presenter_live(entry)) {
            struct u32_u32_pair candidate = {entry->modal_group, order};
            if (u32_u32_pair_order(&candidate, &modal) > 0)
                modal = candidate;
        }
        if (entry->node || selected)
            partition = entry_partition(entry);
        u32_u32_pair_u32_map_put(&top, partition, order);
    }
    EACH (row, self->sides.entries) {
        const struct scene_entry *entry = &row->value.first;
        if (!entry->node)
            continue;
        uint32_t order = scene_entry_stack_order(entry);
        bool covered;
        if (modal.first && entry->modal_group <= modal.first) {
            covered = entry->modal_group != modal.first || order != modal.second;
        } else {
            const uint32_t *last = u32_u32_pair_u32_map_get(top, entry_partition(entry));
            covered = !last || *last != order;
        }
        if (covered || pending || (tabbed && !scene_entry_stack(entry).some) || scene_entry_pane_hidden(entry))
            u32_set_add(&self->covered, entry->node);
        else if (entry->modal_group || entry->presentation == SCENE_PRESENTATION_SHEET)
            u32_set_add(&self->modals, entry->node);
    }
}
#endif

// snapshot.rs:811-818
struct u32_set snapshot_snapshot_covered_entry_roots(struct scene_entry_list entries) {
    struct snapshot_snapshot scene = {};
    EACH (entry, entries)
        u64_scene_entry_slice_pair_map_put(&scene.sides.entries, entry->visit,
                                           (struct scene_entry_slice_pair){*entry, {}});
    snapshot_snapshot_cover(&scene);
    return scene.covered;
}

// snapshot.rs:822-838
void snapshot_snapshot_cover(struct snapshot_snapshot *self) {
    snapshot_snapshot_clear_navigation(self);
    if (self->sides.entries.count == 0)
        return;
#if !EXACT_IOS || EXACT_NATIVE
    if (!self->entry_index)
        self->entry_index = BOX(entry_index_default());
    struct scene_entry_option_scene_entry_option_pair_list changes = {};
    EACH (row, self->sides.entries) {
        struct scene_entry_option_scene_entry_option_pair change = {{}, {true, row->value.first}};
        PUSH(&changes, change);
    }
    entry_index_update(self->entry_index, changes, self->sides.entries, &self->covered, &self->modals);
#else
    snapshot_snapshot_cover_reference(self);
#endif
}
