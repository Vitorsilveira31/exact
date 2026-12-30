// scene/src/positions.rs
#include "scene.h"

#if EXACT_NATIVE
enum : uint64_t { POSITIONS_TRANSFORM = (1ull << SCENE_TABLE_TRANSFORM) };

// positions.rs:8-40
bool producer_publish_positions(struct producer *self, struct scene_tables *base, uint32_t first,
                                struct f32_x2_list old, struct f32_x2_list next,
                                struct scene_revision_option *out, struct slice *error) {
    *out = (struct scene_revision_option){};
    if (!producer_based(self) || producer_acknowledged_tables(self) != nullptr || old.count != next.count)
        return true;
    struct scene_revision made = {};
    if (!scene_producer_effect_revision(&self->walked, producer_acknowledged_revision(self), self->revision,
                                        &made, error)) {
        return false;
    }
    made.header.tables = POSITIONS_TRANSFORM;
    made.positions = (struct scene_position_list){};
    for (uint32_t i = 0; i < next.count; i++) {
        float tx = next.at[i].at[0], ty = next.at[i].at[1];
        if (tx != old.at[i].at[0] || ty != old.at[i].at[1])
            PUSH(&made.positions, scene_position_new(first + i, tx, ty));
    }
    if (made.positions.count == 0)
        return true;
    if (!snapshot_snapshot_apply(&self->walked, &made, error))
        return false;
    scene_sides_move_views(&base->sides, made.positions);
    self->revision = made.header.revision;
    struct u64_scene_tables_option_scene_revision_option_triple triple = {.first = self->revision};
    self->out = (struct u64_scene_tables_option_scene_revision_option_triple_option){true, triple};
    *out = (struct scene_revision_option){true, made};
    return true;
}

// positions.rs:127-137
bool snapshot_snapshot_plain_leaf(const struct snapshot_snapshot *self, uint32_t node, enum host host,
                                  struct f32_x2 arg3) {
    float tx = arg3.at[0], ty = arg3.at[1];
    const struct scene_item *item = snapshot_snapshot_item(self, node);
    if (!item || item->node.kind != SCENE_KIND_BOX || item->children.count != 0)
        return false;
    const struct transform_slice_pair *row = u64_transform_slice_pair_map_get(self->sides.transforms, node);
    if (row) {
        struct transform want = scene_position_transform(scene_position_new(node, tx, ty));
        if (!transform_equal(&row->first, &want))
            return false;
    } else if (!(tx == 0.f && ty == 0.f)) {
        return false;
    }
    struct tier_option tier = snapshot_snapshot_tier(self, node, host);
    if (!tier.some || tier.value != TIER_VIEW)
        return false;
    if (u64_scene_box_shadow_slice_pair_map_get(self->sides.shadows, node))
        return false;
    if (u64_press_feedback_slice_pair_map_get(self->sides.press_feedback, node))
        return false;
    if (u64_keyframe_anim_slice_pair_map_get(self->sides.keyframe_anims, node))
        return false;
    return !u64_clip_rect_slice_pair_map_get(self->sides.clips, node);
}
#endif
