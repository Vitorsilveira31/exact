// session/verify/src/scene_checks.rs: Snapshot::paint_order with stable published sibling rank.
struct verify_modal_ranked_node {
    int64_t rank;
    uint32_t node;
};
LIST(verify_modal_ranked_node_list, struct verify_modal_ranked_node);

static int64_t verify_modal_paint_rank(const struct snapshot_snapshot *scene, uint32_t node) {
    const struct scene_paint_order_slice_pair *row =
        u64_scene_paint_order_slice_pair_map_get(scene->sides.stacking, node);
    return row ? row->first.rank : 0;
}

static struct u32_list verify_scene_paint_order(const struct snapshot_snapshot *scene) {
    struct u32_list order = {};
    struct u32_list pending = {};
    struct u32_list roots = snapshot_snapshot_roots(scene);
    for (uint32_t i = roots.count; i-- > 0;)
        PUSH(&pending, roots.at[i]);

    while (pending.count) {
        uint32_t node = pending.at[--pending.count];
        PUSH(&order, node);
        const struct scene_item *item = snapshot_snapshot_item(scene, node);
        if (!item)
            continue;

        struct verify_modal_ranked_node_list children = {};
        for (uint32_t i = 0; i < item->children.count; i++) {
            struct verify_modal_ranked_node next = {
                .rank = verify_modal_paint_rank(scene, item->children.at[i]),
                .node = item->children.at[i],
            };
            uint32_t at = children.count;
            PUSH(&children, next);
            while (at && children.at[at - 1].rank > next.rank) {
                children.at[at] = children.at[at - 1];
                at--;
            }
            children.at[at] = next;
        }
        for (uint32_t i = children.count; i-- > 0;)
            PUSH(&pending, children.at[i].node);
    }
    return order;
}
