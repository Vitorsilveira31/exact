// motion/src/engine.rs
#include "motion.h"

static bool engine_observe_with_cause(struct engine *self, struct change change, enum layout_cause cause,
                                      struct engine_error *error);

// engine.rs:114-119
bool engine_same(struct motion_property_value a, struct motion_property_value b) {
    return double_bits(a.x) == double_bits(b.x) && double_bits(a.y) == double_bits(b.y)
           && double_bits(a.z) == double_bits(b.z) && double_bits(a.w) == double_bits(b.w);
}

// engine.rs:122-124
struct engine_slot engine_slot_settled(struct motion_property_value target) {
    return (struct engine_slot){target, nullptr};
}

// engine.rs:125-127
struct motion_property_value engine_slot_presented(const struct engine_slot *self) {
    return self->live ? self->live->presented : self->target;
}

// engine.rs:128-130
const struct running *engine_slot_running(const struct engine_slot *self) {
    if (!self->live || !self->live->running.some)
        return nullptr;
    return &self->live->running.value;
}

// engine.rs:131-133
struct engine_owner_option engine_slot_owner(const struct engine_slot *self) {
    return self->live ? self->live->owner : (struct engine_owner_option){};
}

// engine.rs:135-144
struct live *engine_slot_live(struct engine_slot *self) {
    // The box, made presenting the target if the slot was settled.
    if (!self->live)
        self->live = BOX((struct live){.presented = self->target});
    return self->live;
}

// engine.rs:146-152
void engine_slot_settle(struct engine_slot *self) {
    const struct live *live = self->live;
    if (live && !live->running.some && !live->owner.some && engine_same(live->presented, self->target))
        self->live = nullptr;
}

// engine.rs:153-160
void engine_slot_set_target(struct engine_slot *self, struct motion_property_value target) {
    if (!engine_same(target, self->target)) {
        // The presentation stays where it is.
        engine_slot_live(self);
    }
    self->target = target;
    engine_slot_settle(self);
}

// engine.rs:161-167
void engine_slot_set_presented(struct engine_slot *self, struct motion_property_value presented) {
    if (!self->live && engine_same(presented, self->target))
        return;
    engine_slot_live(self)->presented = presented;
    engine_slot_settle(self);
}

// engine.rs:168-174
void engine_slot_set_running(struct engine_slot *self, struct running_option running) {
    if (!self->live && !running.some)
        return;
    engine_slot_live(self)->running = running;
    engine_slot_settle(self);
}

// engine.rs:175-179
struct running_option engine_slot_take_running(struct engine_slot *self) {
    if (!self->live)
        return (struct running_option){};
    struct running_option running = TAKE(&self->live->running);
    engine_slot_settle(self);
    return running;
}

// engine.rs:180-186
void engine_slot_set_owner(struct engine_slot *self, struct engine_owner_option owner) {
    if (!self->live && !owner.some)
        return;
    engine_slot_live(self)->owner = owner;
    engine_slot_settle(self);
}

// engine.rs:245-247
void slot_hasher_write_u8(struct slot_hasher *self, uint8_t value) {
    slot_hasher_write_u64(self, value);
}

// engine.rs:251-253
void slot_hasher_write_u64(struct slot_hasher *self, uint64_t value) {
    uint64_t rotated = (self->value << 5) | (self->value >> 59);
    self->value = (rotated ^ value) * 0x517cc1b727220a95ULL;
}

// engine.rs:322-324
struct engine engine_new(void) {
    return engine_default();
}

// engine.rs:327-329
double engine_now(const struct engine *self) {
    return self->now;
}

// engine.rs:361-367
bool engine_set_transitions(struct engine *self, uint64_t node, struct transitions transitions,
                            struct engine_error *error) {
    return self->links->set_transitions(self, node, transitions, error);
}

// engine.rs:369-381
bool engine_set_transitions_full(struct engine *self, uint64_t node, struct transitions transitions,
                                 struct engine_error *error) {
    struct transition_error failure;
    if (!transitions_validate(&transitions, &failure)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_TRANSITION, .transition = failure};
        return false;
    }
    if (transitions.value.count == 1 && transition_equal(&transitions.value.at[0], &TRANSITION_INITIAL))
        u64_transitions_map_remove(&self->transitions, node, nullptr);
    else
        u64_transitions_map_put(&self->transitions, node, transitions);
    return true;
}

// engine.rs:395-406
bool engine_set_layout_transition_full(struct engine *self, uint64_t node,
                                       const struct transitions *transitions, struct engine_error *error) {
    struct transition_error failure;
    if (!transitions_validate(transitions, &failure)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_TRANSITION, .transition = failure};
        return false;
    }
    const struct transition *declaration = transitions_matching(transitions, PROPERTY_PROPERTY_LAYOUT);
    if (declaration)
        u64_transition_map_put(&self->layout, node, transition_clone(declaration));
    else
        u64_transition_map_remove(&self->layout, node, nullptr);
    return true;
}

// engine.rs:409-411
void engine_keep(struct engine *self, struct u64_property_property_pair key, struct engine_slot slot) {
    slots_slots_insert(&self->slots, key, slot);
}

// The keys of `node` are one run of a sorted set, from its first property on.
static void engine_drop_node_keys(struct u64_property_property_pair_set *keys, uint64_t node) {
    struct u64_property_property_pair first = {node, PROPERTY_PROPERTY_TRANSLATE};
    uint32_t index =
        sorted_place(keys->at, keys->count, sizeof *keys->at, &first, u64_property_property_pair_order);
    while (index < keys->count && keys->at[index].first == node)
        REMOVE(keys, index, 1);
}

// engine.rs:449-494
void engine_remove(struct engine *self, uint64_t node) {
    u64_transitions_map_remove(&self->transitions, node, nullptr);
    u64_transition_map_remove(&self->layout, node, nullptr);
    u64_f64_f64_pair_map_remove(&self->translate_boxes, node, nullptr);
    u64_bool_map_remove(&self->node_dark, node, nullptr);
    u64_animation_play_list_map_remove(&self->animations, node, nullptr);
    u64_set_remove(&self->animating, node);
    u64_set_remove(&self->forced, node);
    u64_set_remove(&self->culled, node);
    engine_forget_timelines(self, node);
    engine_forget_clock(self, node);
    u64_path_track_map_remove(&self->paths, node, nullptr);
    // Removing a list must not scan every other node once per row, nor probe every table once per
    // property: a list row's retirement removes a node per box. Its running, pending and played
    // curves are one range of each ordered index; its pending frame entries (`dirty`) present
    // nothing once its slots and animations are gone (`frame` finds neither), so the next frame's
    // drain takes them.
    engine_drop_node_keys(&self->running, node);
    engine_drop_node_keys(&self->pending, node);
    engine_drop_node_keys(&self->played, node);
    if (self->held.count) {
        struct property_property_list props =
            animation_properties_in_mask(slots_slots_held(&self->slots, node));
        EACH (prop, props) {
            struct u64_property_property_pair key = {node, *prop};
            const struct engine_slot *slot = slots_slots_get(&self->slots, key);
            struct engine_owner_option owner =
                slot ? engine_slot_owner(slot) : (struct engine_owner_option){};
            if (owner.some && owner.value.kind == ENGINE_OWNER_HELD)
                u64_velocity_tracker_map_remove(&self->held, owner.value.held, nullptr);
        }
    }
    slots_slots_remove_node(&self->slots, node);
}

// engine.rs:528-533
void engine_set_still(struct engine *self, bool still) {
    if (still && !self->still)
        engine_finish_returns(self);
    self->still = still;
}

// engine.rs:536-538
bool engine_is_still(const struct engine *self) {
    return self->still;
}

// engine.rs:557-559
bool engine_observe(struct engine *self, struct change change, struct engine_error *error) {
    return engine_observe_with_cause(self, change, LAYOUT_CAUSE_APPLICATION, error);
}

// engine.rs:564-570
// Like `Engine::observe`, attributing whether `change` came from an authored
// `LayoutCause::Application` commit or a host `LayoutCause::Environment` reflow (LLP 1214.001
// D2).
static bool engine_observe_with_cause(struct engine *self, struct change change, enum layout_cause cause,
                                      struct engine_error *error) {
    return self->links->observe(self, change, cause, error);
}

// engine.rs:572-580
bool engine_observe_full(struct engine *self, struct change change, enum layout_cause cause,
                         struct engine_error *error) {
    bool observed = engine_observe_slot(self, change, cause, error);
    slots_slots_compact(&self->slots, (struct u64_property_property_pair){change.node, change.property});
    return observed;
}

// engine.rs:594-603
struct f64_f64_pair_option engine_translate_box(const struct engine *self, uint64_t node,
                                                enum property_property property) {
    if (property != PROPERTY_PROPERTY_TRANSLATE)
        return (struct f64_f64_pair_option){};
    const struct f64_f64_pair *box = u64_f64_f64_pair_map_get(self->translate_boxes, node);
    if (box)
        return (struct f64_f64_pair_option){true, *box};
    const struct engine_slot *layout =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, PROPERTY_PROPERTY_LAYOUT});
    if (!layout)
        return (struct f64_f64_pair_option){};
    return (struct f64_f64_pair_option){true, {layout->target.z, layout->target.w}};
}
