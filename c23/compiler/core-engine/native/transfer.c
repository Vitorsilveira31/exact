// engine/core-engine/src/native/transfer.rs
#include "../core-engine.h"

// The side table that holds the rows of one table.
static const struct side *transfer_side_of(enum scene_table table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("no side table holds these rows");
}

#if EXACT_NATIVE
// transfer.rs:5-15
void transfer_publish_drop(uint32_t node, const struct properties_properties *props,
                           struct scene_sides *sides, struct u32_x3 preview) {
    struct slice kind = {}, rejected = {};
    struct slice_slice_pair_option policy = transfer_drop_policy(props);
    if (policy.some) {
        kind = policy.value.first;
        rejected = policy.value.second;
    } else if (preview.at[0] == 0 && preview.at[1] == 0 && preview.at[2] == 0) {
        return;
    }
    struct drop_target row =
        drop_target_new(node, (uint32_t)kind.length, preview.at[0], preview.at[1], preview.at[2]);
    kind = format("{}{}", kind, rejected);
    publication_insert(transfer_side_of(SCENE_TABLE_DROP_TARGET), sides, &row, kind);
}

// transfer.rs:19-71
bool transfer_publish_drag_offer(uint32_t node, const struct properties_properties *props,
                                 struct scene_sides *sides, struct plan *plan, struct sites_site site,
                                 struct slice *error) {
    struct offer_option found = {};
    if (!transfer_offer(props, &found, error))
        return false;
    if (found.some) {
        struct offer *offer = &found.value;
        uint32_t start = 0, end = 0;
        if (site.declaration != VIEW) {
            struct nodes_row declaration = plan_node(plan, site.declaration);
            struct u32_list handlers = handlers_range_iter(declaration.handlers);
            EACH (id, handlers) {
                switch (plan_handler(plan, *id)->event) {
                case EVENT_KIND_DRAGSTART:
                    start = 1;
                    break;
                case EVENT_KIND_DRAGEND:
                    end = 1;
                    break;
                default:
                    break;
                }
            }
        }
        struct lift_style_option lift_found = transfer_lift(props);
        struct lift_style lift = lift_found.some ? lift_found.value : (struct lift_style){};
        struct f32_f32_pair inset_radius = lift.shape.some ? lift.shape.value : (struct f32_f32_pair){};
        struct scene_drag_offer row =
            scene_drag_offer_new(node, offer->plain_end, offer->html_end, offer->type_end, offer->data_end,
                                 offer->assets_end, offer->pictures, start, end, lift.shape.some,
                                 inset_radius.first, inset_radius.second, (uint32_t)lift.background);
        publication_insert(transfer_side_of(SCENE_TABLE_DRAG_OFFER), sides, &row, offer->payload);
    }
    return true;
}
#endif
