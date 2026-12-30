// motion/src/engine.rs
#include "host-style.h"

// engine.rs:387-393
bool engine_set_layout_transition(struct engine *self, uint64_t node, const struct transitions *transitions,
                                  struct engine_error *error) {
    return self->links->set_layout_transition(self, node, transitions, error);
}

// engine.rs:500-513
bool engine_remove_property(struct engine *self, uint64_t node, enum property_property property) {
    struct u64_property_property_pair key = {node, property};
    if (property == PROPERTY_PROPERTY_D)
        u64_path_track_map_remove(&self->paths, node, nullptr);
    u64_property_property_pair_set_remove(&self->dirty, key);
    u64_property_property_pair_set_remove(&self->running, key);
    u64_property_property_pair_set_remove(&self->pending, key);
    u64_property_property_pair_set_remove(&self->played, key);
    struct engine_slot_option removed = slots_slots_remove(&self->slots, key);
    struct engine_owner_option owner =
        removed.some ? engine_slot_owner(&removed.value) : (struct engine_owner_option){};
    if (owner.some && owner.value.kind == ENGINE_OWNER_HELD)
        u64_velocity_tracker_map_remove(&self->held, owner.value.held, nullptr);
    return removed.some;
}

// engine.rs:518-522
bool engine_is_active(const struct engine *self, uint64_t node, enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    if (!slot)
        return false;
    struct engine_owner_option owner = engine_slot_owner(slot);
    return (owner.some && owner.value.kind == ENGINE_OWNER_HELD) || engine_slot_running(slot) != nullptr;
}

// engine.rs:584-592
// Supply the untransformed reference box for percentage translation springs. Clearing it restores
// the layout target, or component-wise settling if unknown.
void engine_set_translate_box(struct engine *self, uint64_t node, struct f64_f64_pair_option size) {
    if (size.some && isfinite(size.value.first) && isfinite(size.value.second) && size.value.first >= 0.0
        && size.value.second >= 0.0)
        u64_f64_f64_pair_map_put(&self->translate_boxes, node, size.value);
    else
        u64_f64_f64_pair_map_remove(&self->translate_boxes, node, nullptr);
}

// engine.rs:1021-1029
// What a sampling host paints for one property now: a sampled animation over the property's own
// value, unless a transition runs (it wins) or the animation is lowered (the compositor plays
// it); else the slot's value. `frame` reports the same values as they change.
struct motion_property_value_option engine_sampled_value(const struct engine *self, uint64_t node,
                                                          enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    struct motion_property_value_option underlying = {};
    if (slot)
        underlying = (struct motion_property_value_option){true, engine_slot_presented(slot)};
    if ((slot && engine_slot_running(slot) != nullptr) || engine_lowered_for(self, node, property))
        return underlying;
    struct motion_property_value_option base_value = underlying.some ? underlying : engine_base(property);
    if (!base_value.some)
        return (struct motion_property_value_option){};
    struct motion_property_value_option animated = engine_animated(self, node, property, base_value.value);
    return animated.some ? animated : underlying;
}
