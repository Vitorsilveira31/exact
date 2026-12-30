// engine/core-layout/src/observations.rs
#include "core-layout.h"

// observations.rs: self.nodes.find(&slot_key(slot))
static struct node_meta *observations_find_node(struct layout_pages_pages_node_meta_box *nodes,
                                                struct slot_id slot) {
    return layout_pages_pages_node_meta_box_find(nodes, node_key_slot(core_layout_slot_key(slot)));
}

// `as i32` from a double: NaN is 0 and the value saturates.
static int32_t observations_i32_from_f64(double v) {
    if (isnan(v))
        return 0;
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)v;
}

// observations.rs:324-349
bool core_layout_driver_restyle_reader(struct core_layout_driver *self, struct slot_id id,
                                       enum layout_kind kind, const struct computed_style *style,
                                       struct computed_style_shared_style_box_style_shared_pair *out,
                                       struct core_fault *error) {
    if (!self->observations || !slot_id_view_regions_map_has(self->observations->views, id))
        return core_layout_driver_styled_for(self, id, kind, style, out, error);
    OWN(&self->observations, observations_clone(self->observations));
    slot_id_view_regions_map_get(self->observations->views, id)->edges = 0;
    struct computed_style_shared_style_box_style_shared_pair result;
    TRY(core_layout_driver_styled_for(self, id, kind, style, &result, error));
    OWN(&self->observations, observations_clone(self->observations));
    struct view_regions *reader = slot_id_view_regions_map_get(self->observations->views, id);
    reader->measured_edges &= reader->edges;
    if (reader->edges == 0 && !reader->reads_guide)
        slot_id_view_regions_map_remove(&self->observations->views, id, nullptr);
    else if (reader->measured_edges == 0)
        reader->measured = nullptr;
    *out = result;
    return true;
}

// observations.rs:351-364
void core_layout_driver_record_view_regions(struct core_layout_driver *self, struct slot_id id,
                                            struct view_report report) {
    if (!self->observations)
        return;
    OWN(&self->observations, observations_clone(self->observations));
    struct view_regions *reader = slot_id_view_regions_map_get(self->observations->views, id);
    if (!reader)
        return;
    reader->generation = report.generation;
    reader->guide = reader->reads_guide ? report.guide : (struct i32_x4_option){};
    reader->measured_edges = reader->edges & report.edges;
    struct i32_x4_x4_option bands = reader->measured_edges != 0 ? report.bands : (struct i32_x4_x4_option){};
    bool same =
        reader->measured ? bands.some && i32_x4_x4_equal(reader->measured, &bands.value) : !bands.some;
    if (!same)
        reader->measured = bands.some ? BOX(bands.value) : nullptr;
}

// observations.rs:366-383
void core_layout_driver_observe_reader(struct core_layout_driver *self, struct slot_id slot, bool regional,
                                       uint16_t view_edges) {
    if (!self->observations)
        self->observations = BOX((struct observations){});
    const struct view_regions *view = slot_id_view_regions_map_get(self->observations->views, slot);
    uint16_t observed = view ? view->edges : 0;
    if (view_edges & (uint16_t)~observed) {
        OWN(&self->observations, observations_clone(self->observations));
        slot_id_view_regions_map_entry(&self->observations->views, slot, nullptr)->edges |= view_edges;
    }
    const struct depths *old = slot_id_depths_map_get(self->observations->readers, slot);
    if (old && (!regional || old->regions))
        return;
    OWN(&self->observations, observations_clone(self->observations));
    struct depths *reader = slot_id_depths_map_entry(&self->observations->readers, slot, nullptr);
    if (regional)
        reader->regions = BOX((struct i32_x4_x5){});
}

// observations.rs:385-406
void core_layout_driver_forget_observations(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->observations)
        return;
    const struct observations *state = self->observations;
    if (!(observations_affects(state, slot) || slot_id_i32_i32_option_pair_map_has(state->containers, slot)
          || slot_id_owner_block_map_has(state->owners, slot)
          || slot_id_i32_option_x4_map_has(state->padding, slot)))
        return;
    OWN(&self->observations, observations_clone(self->observations));
    struct observations *owned = self->observations;
    slot_id_i32_i32_option_pair_map_remove(&owned->containers, slot, nullptr);
    slot_id_pane_query_map_remove(&owned->queries, slot, nullptr);
    slot_id_i32_x2_map_remove(&owned->card_ports, slot, nullptr);
    slot_id_i32_x2_map_remove(&owned->readable_lists, slot, nullptr);
    slot_id_owner_block_map_remove(&owned->owners, slot, nullptr);
    slot_id_expansion_map_remove(&owned->expansions, slot, nullptr);
    slot_id_i32_option_x4_map_remove(&owned->padding, slot, nullptr);
    slot_id_depths_map_remove(&owned->readers, slot, nullptr);
    slot_id_view_regions_map_remove(&owned->views, slot, nullptr);
}

// observations.rs:408-469
struct depths_option core_layout_driver_changed_depth(struct core_layout_driver *self,
                                                      const struct observations *state, struct slot_id slot,
                                                      struct owner_block_i64_i64_triple_option alloc,
                                                      struct owner_block_i64_i64_triple_option local_box) {
    const struct depths *old = slot_id_depths_map_get(state->readers, slot);
    if (!old)
        return (struct depths_option){};
    const struct node_meta *node = observations_find_node(&self->nodes, slot);
    if (!node || !node->participates)
        return (struct depths_option){};
    int64_t w = layout_unit_raw(node->size.width);
    int64_t h = layout_unit_raw(node->size.height);
    struct i32_x5 local = {};
    struct i32_x4_x5 regions = {};
    if (alloc.some) {
        struct owner_block owner = alloc.value.first;
        int64_t x = alloc.value.second;
        int64_t y = alloc.value.third;
        if (old->regions) {
            for (int i = 0; i < 5; i++) {
                struct i32_x4 band = owner.regions.some ? owner.regions.value.at[i] : owner.band;
                regions.at[i] = owner_block_overlap_with(&owner, band, x, y, w, h);
            }
        }
        int64_t gap = (int64_t)owner.size.height - y - h;
        if (gap < 0)
            gap = 0;
        float keyboard = self->env ? fmaxf(self->env->keyboard_height - self->env->keyboard_gap, 0.0f) : 0.0f;
        int32_t units = owner.keyboard.some ? owner.keyboard.value
                                            : observations_i32_from_f64((double)keyboard * 64. + 0.5);
        int64_t lower = (int64_t)units - gap;
        local.at[4] = (int32_t)(lower < 0 ? 0 : lower);
    }
    if (local_box.some) {
        struct owner_block owner = local_box.value.first;
        struct i32_x4 overlap =
            owner_block_overlap(&owner, local_box.value.second, local_box.value.third, w, h);
        for (int i = 0; i < 4; i++)
            local.at[i] = overlap.at[i];
    }
    // A scroll view consumes its owner's overlap. Its children still have
    // their own UIKit margins, already in each child's coordinate space.
    const struct view_regions *view = slot_id_view_regions_map_get(state->views, slot);
    if (view && view->edges != 0 && view->measured) {
        for (int i = 0; i < 16; i++) {
            if (view->measured_edges & (1u << i))
                regions.at[1 + i / 4].at[i % 4] = view->measured->at[i / 4].at[i % 4];
        }
    }
    bool changed = old->regions && !i32_x4_x5_equal(old->regions, &regions);
    if (!changed && i32_x5_equal(&old->insets, &local))
        return (struct depths_option){};
    struct depths depths = {.insets = local};
    if (changed)
        depths.regions = BOX(regions);
    else if (old->regions)
        depths.regions = SHARE(old->regions);
    return (struct depths_option){true, depths};
}

// observations.rs:471-488
struct layout_point core_layout_driver_placed_box_offset(struct core_layout_driver *self, struct slot_id slot,
                                                         const struct node_meta *meta) {
    struct layout_point pos = core_layout_driver_dom_offset(self, slot, meta);
    const struct expansion *expansion =
        self->observations ? slot_id_expansion_map_get(self->observations->expansions, slot) : nullptr;
    if (expansion)
        pos.y = layout_unit_add_add(pos.y, layout_unit_from_raw(expansion_shift(*expansion)));
    // A host scrolls from the left edge of the content. Where the content continues to the left
    // of its start, its children move into reach.
    struct slot_id_option port = meta->parent;
    if (node_meta_viewport(meta).some)
        port = (struct slot_id_option){};
    const struct node_meta *port_meta =
        port.some ? observations_find_node(&self->nodes, port.value) : nullptr;
    struct i32_option travel = port_meta ? node_meta_travel_left(port_meta) : (struct i32_option){};
    if (travel.some)
        pos.x = layout_unit_add_add(pos.x, layout_unit_from_raw(travel.value));
    return pos;
}

// observations.rs:490-563
struct owner_block_i64_i64_triple_option_padding_path_pair core_layout_driver_allocation(
    struct core_layout_driver *self, const struct observations *observations, struct slot_id slot,
    struct allocation_cache *cache, struct layout_checkpoints *slices) {
    struct slot_id id = slot;
    struct padding_path path = {};
    int64_t x = 0;
    int64_t y = 0;
    struct owner_block_ref_i64_i64_triple_option acc = {};
    for (;;) {
        if (!slot_id_equal(id, slot)) {
            struct owner_block_ref_i64_i64_triple_option *known =
                slot_id_owner_block_ref_i64_i64_triple_option_map_get(cache->ancestors, id);
            if (known) {
                acc = *known;
                break;
            }
            layout_checkpoints_charge(slices);
        }
        struct node_meta *meta = observations_find_node(&self->nodes, id);
        if (!meta)
            break;
        if (!slot_id_equal(id, slot) && meta->interior && meta->interior->kind == LAYOUT_INTERIOR_SCROLL) {
            if (cache->cache_ancestors)
                slot_id_owner_block_ref_i64_i64_triple_option_map_put(
                    &cache->ancestors, id, (struct owner_block_ref_i64_i64_triple_option){});
            break;
        }
        if (!slot_id_equal(id, slot)) {
            struct i32_x4_option edges = computed_style_safe_area_reservation(meta->style);
            if (edges.some)
                padding_path_push(&path, (struct i64_x2){.at = {x, y}}, layout_unit_raw(meta->size.width),
                                  layout_unit_raw(meta->size.height), edges.value);
        }
        struct layout_point off = core_layout_driver_placed_box_offset(self, id, meta);
        x += layout_unit_raw(off.x);
        y += layout_unit_raw(off.y);
        struct slot_id_layout_point_pair entry = {id, off};
        PUSH(&cache->chain, entry);
        struct owner_block *owner = slot_id_owner_block_map_get(observations->owners, id);
        if (owner) {
            acc = (struct owner_block_ref_i64_i64_triple_option){true, {owner, 0, 0}};
            break;
        }
        if (!meta->parent.some || layout_kind_is_top_layer(meta->kind)) {
            acc = (struct owner_block_ref_i64_i64_triple_option){true, {nullptr, 0, 0}};
            break;
        }
        id = meta->parent.value;
    }
    struct slot_id_layout_point_pair *top;
    while ((top = POP(&cache->chain))) {
        struct slot_id_layout_point_pair popped = *top;
        if (acc.some) {
            acc.value.second += layout_unit_raw(popped.second.x);
            acc.value.third += layout_unit_raw(popped.second.y);
        }
        if (!slot_id_equal(popped.first, slot)) {
            layout_checkpoints_charge(slices);
            if (cache->cache_ancestors && padding_path_is_empty(&path))
                slot_id_owner_block_ref_i64_i64_triple_option_map_put(&cache->ancestors, popped.first, acc);
        }
    }
    if (!acc.some)
        return (struct owner_block_i64_i64_triple_option_padding_path_pair){{}, path};
    struct owner_block owner;
    if (acc.value.first) {
        owner = *acc.value.first;
    } else {
        struct i32_x4_x5_option regions = {};
        const struct depths *reader = slot_id_depths_map_get(observations->readers, slot);
        if (reader && reader->regions && self->env)
            regions = layout_regions_units(&self->env->regions);
        owner = (struct owner_block){
            .size = self->viewport_space,
            .band = self->safe_area,
            .cover = true,
            .regions = regions,
        };
    }
    return (struct owner_block_i64_i64_triple_option_padding_path_pair){
        {true, {owner, acc.value.second, acc.value.third}}, path};
}
