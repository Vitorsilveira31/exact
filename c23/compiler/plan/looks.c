// plan/src/looks.rs
#include "plan.h"

static struct u32_option plan_node_above(const struct plan *self, uint32_t id,
                                         struct u32_u32_option_u32_option_pair_map uses);

// looks.rs:7-9
uint8_t looks_row_held(const struct looks_row *self) {
    return self->state & 3;
}

// looks.rs:12-14
uint8_t looks_row_up(const struct looks_row *self) {
    return self->state >> 2;
}

// looks.rs:18-20
bool looks_row_has_state(const struct looks_row *self) {
    return looks_row_held(self) != 0 && self->state != 3;
}

// looks.rs:34-41
// The same for one look at a time.
struct u32_option plan_look_owner(const struct plan *self, const struct looks_row *arg1) {
    struct u32_u32_option_u32_option_pair_map uses = {};
    EACH (frame, self->component_use_frames) {
        if (!frame->slot_arm.some)
            continue;
        const struct component_uses_row *site = plan_component_use(self, frame->use_id);
        struct u32_option_u32_option_pair place = {site->parent, site->arm};
        u32_u32_option_u32_option_pair_map_put(&uses, frame->slot_arm.value, place);
    }
    uint32_t id = arg1->node;
    for (uint8_t step = 0; step < looks_row_up(arg1); step++) {
        struct u32_option above = plan_node_above(self, id, uses);
        if (!above.some)
            return (struct u32_option){};
        id = above.value;
    }
    return (struct u32_option){true, id};
}

// looks.rs:45-59
// The nearest node that is written around `id`: through the arms of regions, and from what fills
// a component's slot to where the component is used.
static struct u32_option plan_node_above(const struct plan *self, uint32_t id,
                                         struct u32_u32_option_u32_option_pair_map uses) {
    struct nodes_row node = plan_node(self, id);
    struct u32_option parent = node.parent;
    struct u32_option arm = node.arm;
    for (size_t step = 0; step <= MAX_SITE_DEPTH; step++) {
        if (parent.some || !arm.some)
            return parent;
        const struct regions_row *region = plan_region(self, plan_arm(self, arm.value)->region);
        const struct u32_option_u32_option_pair *site =
            u32_u32_option_u32_option_pair_map_get(uses, arm.value);
        if (site) {
            parent = site->first;
            arm = site->second;
        } else {
            parent = region->parent;
            arm = region->arm;
        }
    }
    return (struct u32_option){};
}
