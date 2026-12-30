// motion/src/engine/slots.rs
#include "../motion.h"

// slots.rs:34-41
struct slots_slots slots_slots_default(void) {
    return (struct slots_slots){
        .zero = engine_slot_settled(MOTION_PROPERTY_VALUE_ZERO),
        .one = engine_slot_settled(motion_property_value_scalar(1.0)),
    };
}

// slots.rs:46-51
// The settled slot a bit stands for, for `property`.
const struct engine_slot *slots_slots_identity(const struct slots_slots *self,
                                               enum property_property property) {
    struct motion_property_value_option identity = property_property_identity(property);
    if (!identity.some)
        return nullptr;
    if (engine_same(self->zero.target, identity.value))
        return &self->zero;
    if (engine_same(self->one.target, identity.value))
        return &self->one;
    return nullptr;
}

// slots.rs:54-56
// The properties `node` has slots for, a bit a property.
uint32_t slots_slots_held(const struct slots_slots *self, uint64_t node) {
    uint32_t *held = u64_u32_map_get(self->held, node);
    return held ? *held : 0;
}

// slots.rs:58-60
bool slots_slots_contains_key(const struct slots_slots *self, struct u64_property_property_pair key) {
    return (slots_slots_held(self, key.first) & (1u << (uint32_t)key.second)) != 0;
}

// slots.rs:62-68
const struct engine_slot *slots_slots_get(const struct slots_slots *self,
                                          struct u64_property_property_pair key) {
    const struct engine_slot *entry = u64_property_property_pair_engine_slot_map_get(self->entries, key);
    if (entry)
        return entry;
    return slots_slots_contains_key(self, key) ? slots_slots_identity(self, key.second) : nullptr;
}

// slots.rs:71-78
// The slot, made an entry if a bit stood for it.
struct engine_slot *slots_slots_get_mut(struct slots_slots *self, struct u64_property_property_pair key) {
    if (!u64_property_property_pair_engine_slot_map_has(self->entries, key)) {
        const struct engine_slot *implied = slots_slots_identity(self, key.second);
        if (!implied || !slots_slots_contains_key(self, key))
            return nullptr;
        u64_property_property_pair_engine_slot_map_put(&self->entries, key,
                                                       engine_slot_settled(implied->target));
    }
    return u64_property_property_pair_engine_slot_map_get(self->entries, key);
}

// slots.rs:80-87
void slots_slots_insert(struct slots_slots *self, struct u64_property_property_pair key,
                        struct engine_slot slot) {
    uint32_t *held = u64_u32_map_entry(&self->held, key.first, nullptr);
    *held |= 1u << (uint32_t)key.second;
    if (slots_implied(key.second, &slot))
        u64_property_property_pair_engine_slot_map_remove(&self->entries, key, nullptr);
    else
        u64_property_property_pair_engine_slot_map_put(&self->entries, key, slot);
}

// slots.rs:89-99
struct engine_slot_option slots_slots_remove(struct slots_slots *self,
                                             struct u64_property_property_pair key) {
    uint32_t bit = 1u << (uint32_t)key.second;
    uint32_t *held = u64_u32_map_get(self->held, key.first);
    if (!held || !(*held & bit))
        return (struct engine_slot_option){};
    *held &= ~bit;
    if (!*held)
        u64_u32_map_remove(&self->held, key.first, nullptr);
    struct engine_slot removed;
    if (u64_property_property_pair_engine_slot_map_remove(&self->entries, key, &removed))
        return (struct engine_slot_option){true, removed};
    const struct engine_slot *identity = slots_slots_identity(self, key.second);
    return identity ? (struct engine_slot_option){true, *identity} : (struct engine_slot_option){};
}

// slots.rs:102-110
// Make `key`'s entry a bit again if a bit can stand for it.
void slots_slots_compact(struct slots_slots *self, struct u64_property_property_pair key) {
    const struct engine_slot *slot = u64_property_property_pair_engine_slot_map_get(self->entries, key);
    if (slot && slots_implied(key.second, slot))
        u64_property_property_pair_engine_slot_map_remove(&self->entries, key, nullptr);
}

// slots.rs:113-120
// Forget every slot of `node`.
void slots_slots_remove_node(struct slots_slots *self, uint64_t node) {
    uint32_t held = 0;
    u64_u32_map_remove(&self->held, node, &held);
    while (held) {
        enum property_property property = property_property_from_slot((uint32_t)__builtin_ctz(held));
        held &= held - 1;
        u64_property_property_pair_engine_slot_map_remove(
            &self->entries, (struct u64_property_property_pair){node, property}, nullptr);
    }
}

// slots.rs:124-126
// The slots that are entries: every slot that has a presentation, a curve or an owner is one.
struct engine_slot_ref_list slots_slots_entries(const struct slots_slots *self) {
    struct engine_slot_ref_list out = {};
    EACH (e, self->entries)
        PUSH(&out, &e->value);
    return out;
}

// slots.rs:157-160
// Whether a bit stands for `slot`: settled at `property`'s identity.
bool slots_implied(enum property_property property, const struct engine_slot *slot) {
    if (slot->live)
        return false;
    struct motion_property_value_option identity = property_property_identity(property);
    return identity.some && engine_same(identity.value, slot->target)
           && identity.value.oklab == slot->target.oklab;
}

// slots.rs:164-166
const struct engine_slot *slots_slots_index(const struct slots_slots *self,
                                            struct u64_property_property_pair key) {
    const struct engine_slot *slot = slots_slots_get(self, key);
    if (!slot)
        UNREACHABLE("an observed property");
    return slot;
}
