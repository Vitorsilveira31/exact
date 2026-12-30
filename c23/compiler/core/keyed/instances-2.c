// engine/core/src/keyed/instances.rs
#include "../../core-eval/core-eval.h"

static void instances_drop_under_instances_frame_plan_value_shared(
    struct ordered_ordered_slice_instances_frame_plan_value_shared *map, struct slice prefix,
    const struct ordered_ordered_slice_instances_frame_plan_value_shared *stays, bool root);
static void instances_drop_under_u32_instances_context_plan_value_pair(
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair *map, struct slice prefix,
    const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *stays, bool root);

// instances.rs:313-321
bool instances_instances_plan_value_unread(const struct instances_instances_plan_value *self,
                                           struct slice_u32_plan_value_map_map writes) {
    EACH (owner, writes) {
        const struct instances_frame_plan_value *frame =
            ordered_ordered_slice_instances_frame_plan_value_shared_get_slice(&self->frames, owner->key);
        if (!frame)
            return false;
        EACH (slot, owner->value) {
            const struct local_plan_value *local = instances_local_slot(frame->locals, slot->key);
            if (!local || local->rendered)
                return false;
        }
    }
    return true;
}

// instances.rs:325-331
void instances_instances_plan_value_install_refreshed(struct instances_instances_plan_value *self,
                                                      struct refreshed_plan_value_list lists) {
    if (REFRESHES) {
        EACH (list, lists)
            refreshed_plan_value_install(*list, &self->fields);
    }
}

// instances.rs:334-344
void instances_instances_plan_value_install_unread(struct instances_instances_plan_value *self,
                                                   struct slice_u32_plan_value_map_map writes) {
    EACH (owner, writes) {
        struct instances_frame_plan_value *frame =
            ordered_ordered_slice_instances_frame_plan_value_shared_get_slice(&self->frames, owner->key);
        if (!frame)
            UNREACHABLE("checked owner");
        EACH (slot, owner->value) {
            struct local_plan_value *local = instances_local_slot(frame->locals, slot->key);
            if (!local)
                UNREACHABLE("checked slot");
            local->value = slot->value;
        }
    }
}

// instances.rs:346-358
struct instances_context_plan_value instances_instances_plan_value_push_frame(
    struct instances_instances_plan_value *self, struct instances_frame_plan_value frame) {
    frame.prop_end = frame.outer.value ? frame.outer.value->prop_end : 0;
    if (frame.component_use.some) {
        uint64_t end = frame.component_use.value.second + (uint64_t)frame.component_use.value.third.count;
        if (end > frame.prop_end)
            frame.prop_end = end;
    }
    struct instances_frame_plan_value *shared = BOX(frame);
    if (frame.address.some)
        ordered_ordered_slice_instances_frame_plan_value_shared_insert(&self->frames, frame.address.value,
                                                                       shared);
    return (struct instances_context_plan_value){shared};
}

// instances.rs:373-394
bool instances_instances_plan_value_enter_in(
    struct instances_instances_plan_value *self, const struct instances_instances_plan_value *previous,
    struct slice_u32_plan_value_map_map writes, const struct instances_context_plan_value *outer,
    struct slice address, struct plan_value_option value, struct size_option index, struct u32_option region,
    bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context,
    struct instances_context_plan_value *out, struct trap *error) {
    struct slice_option_u32_local_plan_value_shared_pair_list_option_pair located;
    TRY(instances_instances_plan_value_locals_trap(previous, address, writes, init, context, &located,
                                                   error));
    struct instances_frame_plan_value frame = instances_frame_plan_value_default();
    frame.region = region;
    frame.outer = instances_context_plan_value_clone(outer);
    frame.address = located.first;
    frame.value = value;
    frame.index = index;
    frame.locals = located.second;
    *out = instances_instances_plan_value_push_frame(self, frame);
    return true;
}

// instances.rs:399-420
bool instances_instances_plan_value_enter_component(
    struct instances_instances_plan_value *self, const struct instances_instances_plan_value *previous,
    struct slice_u32_plan_value_map_map writes, const struct instances_context_plan_value *outer,
    struct slice address, uint32_t region, uint32_t use_id, uint32_t props_start,
    struct plan_value_list prop_values,
    bool (*init)(void *context, struct u32_plan_value_map *out, struct trap *error), void *context,
    struct instances_context_plan_value *out, struct trap *error) {
    struct slice_option_u32_local_plan_value_shared_pair_list_option_pair located;
    TRY(instances_instances_plan_value_locals_trap(previous, address, writes, init, context, &located,
                                                   error));
    struct instances_frame_plan_value frame = instances_frame_plan_value_default();
    frame.region = (struct u32_option){true, region};
    frame.outer = instances_context_plan_value_clone(outer);
    frame.address = located.first;
    frame.locals = located.second;
    frame.component_use =
        (struct u32_u32_plan_value_list_triple_option){true, {use_id, props_start, prop_values}};
    *out = instances_instances_plan_value_push_frame(self, frame);
    return true;
}

// Locals of a frame without any written slot: an empty map.
static bool instances_no_locals(void *context, struct u32_plan_value_map *out) {
    (void)context;
    *out = (struct u32_plan_value_map){};
    return true;
}

// instances.rs:424-442
struct slice_u32_instances_context_plan_value_triple_list instances_instances_plan_value_component_uses(
    const struct instances_instances_plan_value *self, struct slice_u32_plan_value_map_map writes) {
    struct slice_u32_instances_context_plan_value_triple_list out = {};
    struct slice_instances_frame_plan_value_shared_pair_list frames =
        ordered_ordered_slice_instances_frame_plan_value_shared_iter(&self->frames);
    EACH (entry, frames) {
        const struct instances_frame_plan_value *frame = entry->second;
        if (!frame->component_use.some)
            continue;
        uint32_t id = frame->component_use.value.first;
        struct instances_frame_plan_value *current = nullptr;
        struct u32_plan_value_map *written = slice_u32_plan_value_map_map_get(writes, entry->first);
        if (written && written->count) {
            struct slice_option_u32_local_plan_value_shared_pair_list_option_pair located;
            if (!instances_instances_plan_value_locals_unit(self, entry->first, writes, instances_no_locals,
                                                            nullptr, &located))
                continue;
            struct instances_frame_plan_value copy = instances_frame_plan_value_clone(frame);
            copy.locals = located.second;
            current = BOX(copy);
        } else {
            current = SHARE(entry->second);
        }
        PUSH(&out, ((struct slice_u32_instances_context_plan_value_triple){entry->first, id, {current}}));
    }
    return out;
}

// instances.rs:444-449
struct plan_value_ref_instances_context_plan_value_pair_list instances_instances_plan_value_row_owners(
    const struct instances_instances_plan_value *self, uint32_t slot) {
    struct plan_value_ref_instances_context_plan_value_pair_list out = {};
    struct slice_instances_frame_plan_value_shared_pair_list frames =
        ordered_ordered_slice_instances_frame_plan_value_shared_iter(&self->frames);
    EACH (entry, frames) {
        struct instances_frame_plan_value *frame = entry->second;
        if (!instances_local_slot(frame->locals, slot))
            continue;
        struct plan_value_ref_size_pair_option owner = instances_context_plan_value_item(&frame->outer, 0);
        if (!owner.some)
            continue;
        PUSH(&out,
             ((struct plan_value_ref_instances_context_plan_value_pair){owner.value.first, {SHARE(frame)}}));
    }
    return out;
}

// instances.rs:451-453
void instances_instances_plan_value_bind(struct instances_instances_plan_value *self, struct slice key,
                                         uint32_t site, const struct instances_context_plan_value *context) {
    ordered_ordered_slice_u32_instances_context_plan_value_pair_insert(
        &self->sites, key,
        (struct u32_instances_context_plan_value_pair){site, instances_context_plan_value_clone(context)});
}

// instances.rs:456-460
struct instances_context_plan_value_option instances_instances_plan_value_mounted_context(
    const struct instances_instances_plan_value *self, struct slice address) {
    // The Weak address is gone when it has no text left.
    if (!address.at)
        return (struct instances_context_plan_value_option){};
    struct slice_instances_frame_plan_value_shared_pair_option found =
        ordered_ordered_slice_instances_frame_plan_value_shared_get_key_value_slice(&self->frames, address);
    if (!found.some)
        return (struct instances_context_plan_value_option){};
    // Rc::ptr_eq: the stored key is the same allocation as the address, not only the same text.
    if (found.value.first.at != address.at || found.value.first.length != address.length)
        return (struct instances_context_plan_value_option){};
    return (struct instances_context_plan_value_option){true, {SHARE(found.value.second)}};
}

// instances.rs:462-464
const struct u32_instances_context_plan_value_pair *instances_instances_plan_value_site(
    const struct instances_instances_plan_value *self, struct slice key) {
    return ordered_ordered_slice_u32_instances_context_plan_value_pair_get_slice(&self->sites, key);
}

// Store the frames of an overlay in a map that is not yet empty: each one shares its frame.
struct overlay_frames {
    struct ordered_ordered_slice_instances_frame_plan_value_shared *target;
};

static void instances_overlay_frame(void *context, struct slice key,
                                    struct instances_frame_plan_value *frame) {
    struct overlay_frames *overlay = context;
    ordered_ordered_slice_instances_frame_plan_value_shared_insert(overlay->target, key, SHARE(frame));
}

static void instances_overlay_frames(
    struct ordered_ordered_slice_instances_frame_plan_value_shared *target,
    struct ordered_ordered_slice_instances_frame_plan_value_shared incoming) {
    if (ordered_ordered_slice_instances_frame_plan_value_shared_is_empty(target)) {
        *target = incoming;
        return;
    }
    struct overlay_frames overlay = {target};
    ordered_ordered_slice_instances_frame_plan_value_shared_for_each(&incoming, instances_overlay_frame,
                                                                     &overlay);
}

// The sites of an overlay, cloned into a map that is not yet empty.
struct overlay_sites {
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair *target;
};

static void instances_overlay_site(void *context, struct slice key,
                                   const struct u32_instances_context_plan_value_pair *site) {
    struct overlay_sites *overlay = context;
    ordered_ordered_slice_u32_instances_context_plan_value_pair_insert(
        overlay->target, key, u32_instances_context_plan_value_pair_clone(site));
}

static void instances_overlay_sites(
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair *target,
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair incoming) {
    if (ordered_ordered_slice_u32_instances_context_plan_value_pair_is_empty(target)) {
        *target = incoming;
        return;
    }
    struct overlay_sites overlay = {target};
    ordered_ordered_slice_u32_instances_context_plan_value_pair_for_each(&incoming, instances_overlay_site,
                                                                         &overlay);
}

// instances.rs:469-491
void instances_instances_plan_value_patch(struct instances_instances_plan_value *self,
                                          struct slice_list replaced, struct slot_id_list dropped,
                                          struct instances_instances_plan_value render) {
    EACH (prefix, replaced) {
        instances_drop_under_instances_frame_plan_value_shared(&self->frames, *prefix, &render.frames, false);
        instances_drop_under_u32_instances_context_plan_value_pair(&self->sites, *prefix, &render.sites,
                                                                   false);
    }
    EACH (id, dropped) {
        uint64_t key = slot_id_bits(*id);
        if (!directory_directory_properties_field_plan_value_option_pair_list_get(&render.fields, key).some)
            directory_directory_properties_field_plan_value_option_pair_list_remove(&self->fields, key);
    }
    directory_directory_properties_field_plan_value_option_pair_list_overlay(&self->fields, render.fields);
    instances_overlay_frames(&self->frames, render.frames);
    instances_overlay_sites(&self->sites, render.sites);
}

// instances.rs:495-508
struct instances_instances_plan_value instances_instances_plan_value_staged_sites(
    const struct instances_instances_plan_value *self, struct slice_list replaced,
    struct slot_id_list dropped, struct instances_instances_plan_value render) {
    struct instances_instances_plan_value next = instances_instances_plan_value_clone(self);
    EACH (prefix, replaced) {
        instances_drop_under_instances_frame_plan_value_shared(&next.frames, *prefix, &render.frames, true);
        instances_drop_under_u32_instances_context_plan_value_pair(&next.sites, *prefix, &render.sites, true);
    }
    instances_instances_plan_value_patch(&next, (struct slice_list){}, dropped, render);
    return next;
}

// instances.rs:525-529
struct instances_instances_plan_value instances_instances_plan_value_staged(
    const struct instances_instances_plan_value *self, struct slice_list replaced,
    struct slot_id_list dropped, struct instances_instances_plan_value render) {
    struct instances_instances_plan_value next = instances_instances_plan_value_clone(self);
    instances_instances_plan_value_patch(&next, replaced, dropped, render);
    return next;
}

// Whether `key` continues `prefix` by a path separator, or by `:` at the root of a static site.
static bool instances_drop_continues(struct slice key, struct slice prefix, bool root) {
    uint32_t at = prefix.length;
    return key.length == at || key.at[at] == '/' || (root && key.at[at] == ':');
}

struct drop_under_frames {
    struct slice prefix;
    bool root;
    const struct ordered_ordered_slice_instances_frame_plan_value_shared *stays;
    struct slice_list doomed;
};

static bool instances_drop_frame_visit(void *context, struct slice key,
                                       struct instances_frame_plan_value *frame) {
    struct drop_under_frames *drop = context;
    (void)frame;
    if (!slice_starts(key, drop->prefix))
        return true;
    if (instances_drop_continues(key, drop->prefix, drop->root)
        && !ordered_ordered_slice_instances_frame_plan_value_shared_contains_key_slice(drop->stays, key))
        PUSH(&drop->doomed, key);
    return false;
}

struct drop_under_sites {
    struct slice prefix;
    bool root;
    const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *stays;
    struct slice_list doomed;
};

static bool instances_drop_site_visit(void *context, struct slice key,
                                      const struct u32_instances_context_plan_value_pair *site) {
    struct drop_under_sites *drop = context;
    (void)site;
    if (!slice_starts(key, drop->prefix))
        return true;
    if (instances_drop_continues(key, drop->prefix, drop->root)
        && !ordered_ordered_slice_u32_instances_context_plan_value_pair_contains_key_slice(drop->stays, key))
        PUSH(&drop->doomed, key);
    return false;
}

// instances.rs:534-566
// Remove `prefix` and every key that continues it with a path separator, but for the keys `stays`
// holds.
static void instances_drop_under_instances_frame_plan_value_shared(
    struct ordered_ordered_slice_instances_frame_plan_value_shared *map, struct slice prefix,
    const struct ordered_ordered_slice_instances_frame_plan_value_shared *stays, bool root) {
    if (ordered_ordered_slice_instances_frame_plan_value_shared_is_empty(map))
        return;
    struct drop_under_frames drop = {prefix, root, stays, {}};
    ordered_ordered_slice_instances_frame_plan_value_shared_for_each_from_slice(
        map, prefix, instances_drop_frame_visit, &drop);
    EACH (key, drop.doomed)
        ordered_ordered_slice_instances_frame_plan_value_shared_remove_slice(map, *key);
}

// instances.rs:534-566
// Remove `prefix` and every key that continues it with a path separator, but for the keys `stays`
// holds.
static void instances_drop_under_u32_instances_context_plan_value_pair(
    struct ordered_ordered_slice_u32_instances_context_plan_value_pair *map, struct slice prefix,
    const struct ordered_ordered_slice_u32_instances_context_plan_value_pair *stays, bool root) {
    if (ordered_ordered_slice_u32_instances_context_plan_value_pair_is_empty(map))
        return;
    struct drop_under_sites drop = {prefix, root, stays, {}};
    ordered_ordered_slice_u32_instances_context_plan_value_pair_for_each_from_slice(
        map, prefix, instances_drop_site_visit, &drop);
    EACH (key, drop.doomed)
        ordered_ordered_slice_u32_instances_context_plan_value_pair_remove_slice(map, *key);
}

// instances.rs:571-574
void instances_instances_plan_value_make(struct instances_instances_plan_value *self, struct slice address) {
    ordered_ordered_slice_instances_frame_plan_value_shared_insert(&self->frames, address,
                                                                   BOX(instances_frame_plan_value_default()));
}

// instances.rs:576-578
bool instances_instances_plan_value_made(const struct instances_instances_plan_value *self,
                                         struct slice address) {
    return ordered_ordered_slice_instances_frame_plan_value_shared_contains_key_slice(&self->frames, address);
}
