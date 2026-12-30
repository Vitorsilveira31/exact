// motion/src/engine/hold.rs
#include "../motion.h"

static thread_local uint64_t NEXT_SERIAL = 1;

static bool engine_begin_transform_hold_with_counter(struct engine *self, uint64_t node, double now_s,
                                                     struct motion_property_value_x2_option presented,
                                                     uint64_t *counter, struct transform_hold_option *out,
                                                     struct engine_error *error);
static struct hold_start engine_take_hold(struct engine *self, struct u64_property_property_pair key,
                                          uint64_t serial, double now_s, struct motion_property_value value);
static void engine_set_held(struct engine *self, struct hold_token token, double now_s,
                            struct motion_property_value value);
static bool engine_end_hold_with_fallback_inner(struct engine *self, struct hold_token token, double now_s,
                                                struct hold_end end,
                                                struct spring_config_option fallback_spring, bool *out,
                                                struct engine_error *error);
static bool hold_allocate_serial(uint64_t *counter, uint64_t *out, struct engine_error *error);
static bool hold_allocate_serials(uint64_t *counter, uint64_t count, uint64_t *out,
                                  struct engine_error *error);
static bool hold_owned_by_slot(const struct slots_slots *slots, uint64_t serial);
static bool finish_return_keep(struct engine *self, struct u64_property_property_pair key);

// hold.rs:69-71
struct hold_start transform_hold_translate(struct transform_hold self) {
    return self.translate;
}

// hold.rs:74-76
struct hold_start transform_hold_scale(struct transform_hold self) {
    return self.scale;
}

// hold.rs:103-110
bool engine_begin_transform_hold(struct engine *self, uint64_t node, double now_s,
                                 struct motion_property_value_x2_option presented,
                                 struct transform_hold_option *out, struct engine_error *error) {
    return self->links->begin_transform_hold(self, node, now_s, presented, out, error);
}

// hold.rs:112-119
bool engine_begin_transform_hold_full(struct engine *self, uint64_t node, double now_s,
                                      struct motion_property_value_x2_option presented,
                                      struct transform_hold_option *out, struct engine_error *error) {
    return engine_begin_transform_hold_with_counter(self, node, now_s, presented, &NEXT_SERIAL, out, error);
}

// hold.rs:121-149
static bool engine_begin_transform_hold_with_counter(struct engine *self, uint64_t node, double now_s,
                                                     struct motion_property_value_x2_option presented,
                                                     uint64_t *counter, struct transform_hold_option *out,
                                                     struct engine_error *error) {
    struct u64_property_property_pair keys[2] = {{node, PROPERTY_PROPERTY_TRANSLATE},
                                                 {node, PROPERTY_PROPERTY_SCALE}};
    for (uint32_t i = 0; i < 2; i++) {
        if (!slots_slots_contains_key(&self->slots, keys[i])) {
            *out = (struct transform_hold_option){};
            return true;
        }
    }
    if (!engine_validate_time(self, now_s, error))
        return false;
    struct motion_property_value_x2 values = {};
    if (presented.some) {
        values = presented.value;
    } else {
        for (uint32_t i = 0; i < 2; i++) {
            const struct engine_slot *slot = slots_slots_get(&self->slots, keys[i]);
            const struct running *running = engine_slot_running(slot);
            values.at[i] = running ? running_sample_value(running, fmax(now_s, self->shown)).first
                                   : engine_slot_presented(slot);
        }
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (!engine_validate_value(keys[i].second, values.at[i], error))
            return false;
    }
    uint64_t serial = 0;
    if (!hold_allocate_serials(counter, 2, &serial, error))
        return false;
    if (!engine_advance(self, now_s, error))
        return false;
    struct hold_start translate = engine_take_hold(self, keys[0], serial, now_s, values.at[0]);
    struct hold_start scale = engine_take_hold(self, keys[1], serial + 1, now_s, values.at[1]);
    *out = (struct transform_hold_option){true, {.translate = translate, .scale = scale}};
    return true;
}

// hold.rs:151-176
static struct hold_start engine_take_hold(struct engine *self, struct u64_property_property_pair key,
                                          uint64_t serial, double now_s, struct motion_property_value value) {
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    struct engine_owner_option owner = engine_slot_owner(slot);
    if (owner.some && owner.value.kind == ENGINE_OWNER_HELD)
        u64_velocity_tracker_map_remove(&self->held, owner.value.held, nullptr);
    engine_slot_set_presented(slot, value);
    engine_slot_set_running(slot, (struct running_option){});
    u64_property_property_pair_set_remove(&self->running, key);
    u64_property_property_pair_set_remove(&self->pending, key);
    u64_property_property_pair_set_remove(&self->played, key);
    engine_slot_set_owner(slot,
                          (struct engine_owner_option){true, {.kind = ENGINE_OWNER_HELD, .held = serial}});
    u64_property_property_pair_set_add(&self->dirty, key);
    struct hold_token token = {.node = key.first, .property = key.second, .serial = serial};
    engine_track(self, token, now_s, value);
    return (struct hold_start){token, value};
}

// hold.rs:184-191
bool engine_update_transform_hold(struct engine *self, struct transform_hold held, double now_s,
                                  struct motion_property_value_x2 values, bool *out,
                                  struct engine_error *error) {
    return self->links->update_transform_hold(self, held, now_s, values, out, error);
}

// hold.rs:193-211
bool engine_update_transform_hold_full(struct engine *self, struct transform_hold held, double now_s,
                                       struct motion_property_value_x2 values, bool *out,
                                       struct engine_error *error) {
    struct hold_start starts[2] = {held.translate, held.scale};
    for (uint32_t i = 0; i < 2; i++) {
        if (!engine_has_hold(self, starts[i].token)) {
            *out = false;
            return true;
        }
    }
    for (uint32_t i = 0; i < 2; i++) {
        if (!engine_validate_value(starts[i].token.property, values.at[i], error))
            return false;
    }
    if (!engine_advance(self, now_s, error))
        return false;
    for (uint32_t i = 0; i < 2; i++)
        engine_set_held(self, starts[i].token, now_s, values.at[i]);
    *out = true;
    return true;
}

// hold.rs:213-221
static void engine_set_held(struct engine *self, struct hold_token token, double now_s,
                            struct motion_property_value value) {
    struct u64_property_property_pair key = {token.node, token.property};
    engine_slot_set_presented(slots_slots_get_mut(&self->slots, key), value);
    u64_property_property_pair_set_add(&self->dirty, key);
    engine_track(self, token, now_s, value);
}

// hold.rs:230-238
bool engine_begin_hold(struct engine *self, uint64_t node, enum property_property property, double now_s,
                       struct motion_property_value_option presented, struct hold_start_option *out,
                       struct engine_error *error) {
    return self->links->begin_hold(self, node, property, now_s, presented, out, error);
}

// hold.rs:240-268
bool engine_begin_hold_full(struct engine *self, uint64_t node, enum property_property property, double now_s,
                            struct motion_property_value_option presented, struct hold_start_option *out,
                            struct engine_error *error) {
    struct u64_property_property_pair key = {node, property};
    if (!slots_slots_contains_key(&self->slots, key)) {
        *out = (struct hold_start_option){};
        return true;
    }
    if (presented.some && !engine_validate_value(property, presented.value, error))
        return false;
    if (!engine_validate_time(self, now_s, error))
        return false;
    uint64_t serial = 0;
    if (!hold_allocate_serial(&NEXT_SERIAL, &serial, error))
        return false;
    if (!engine_advance(self, now_s, error))
        return false;
    // A played transition presents its target; its host shows its curve
    double at = engine_sample_time(self);
    bool played = u64_property_property_pair_set_has(self->played, key);
    struct motion_property_value value = {};
    if (presented.some) {
        value = presented.value;
    } else {
        const struct engine_slot *slot = slots_slots_get(&self->slots, key);
        const struct running *running = engine_slot_running(slot);
        value = running && played ? running_sample_value(running, at).first : engine_slot_presented(slot);
    }
    *out = (struct hold_start_option){true, engine_take_hold(self, key, serial, now_s, value)};
    return true;
}

// hold.rs:272-276
bool engine_has_hold(const struct engine *self, struct hold_token token) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){token.node, token.property});
    if (!slot)
        return false;
    struct engine_owner_option owner = engine_slot_owner(slot);
    return owner.some && owner.value.kind == ENGINE_OWNER_HELD && owner.value.held == token.serial;
}

// hold.rs:292-296
bool engine_is_held(const struct engine *self, uint64_t node, enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    if (!slot)
        return false;
    struct engine_owner_option owner = engine_slot_owner(slot);
    return owner.some && owner.value.kind == ENGINE_OWNER_HELD;
}

// hold.rs:300-307
bool engine_update_hold(struct engine *self, struct hold_token token, double now_s,
                        struct motion_property_value value, bool *out, struct engine_error *error) {
    return self->links->update_hold(self, token, now_s, value, out, error);
}

// hold.rs:309-322
bool engine_update_hold_full(struct engine *self, struct hold_token token, double now_s,
                             struct motion_property_value value, bool *out, struct engine_error *error) {
    if (!engine_has_hold(self, token)) {
        *out = false;
        return true;
    }
    if (!engine_validate_value(token.property, value, error))
        return false;
    if (!engine_advance(self, now_s, error))
        return false;
    engine_set_held(self, token, now_s, value);
    *out = true;
    return true;
}

// hold.rs:328-330
struct motion_property_value_option engine_hold_velocity(const struct engine *self, struct hold_token token,
                                                         double now_s) {
    return self->links->hold_velocity(self, token, now_s);
}

// hold.rs:332-341
struct motion_property_value_option engine_hold_velocity_full(const struct engine *self,
                                                              struct hold_token token, double now_s) {
    if (!engine_has_hold(self, token) || !isfinite(now_s))
        return (struct motion_property_value_option){};
    const struct velocity_tracker *tracker = u64_velocity_tracker_map_get(self->held, token.serial);
    struct motion_property_value velocity =
        tracker ? velocity_tracker_estimate(tracker, now_s) : MOTION_PROPERTY_VALUE_ZERO;
    return (struct motion_property_value_option){true, velocity};
}

// hold.rs:351-357
bool engine_track_hold_full(struct engine *self, struct hold_token token, double now_s,
                            struct motion_property_value shown) {
    if (!engine_has_hold(self, token) || !isfinite(now_s) || !motion_property_value_is_finite(shown))
        return false;
    engine_track(self, token, now_s, shown);
    return true;
}

// hold.rs:359-374
void engine_track(struct engine *self, struct hold_token token, double now_s,
                  struct motion_property_value value) {
    // A replaced or removed hold leaves its tracker; forget those here, among the few live holds,
    // rather than on every removal path.
    if (self->held.count && !u64_velocity_tracker_map_has(self->held, token.serial))
        RETAIN(e, &self->held, hold_owned_by_slot(&self->slots, e->key));
    velocity_tracker_push(u64_velocity_tracker_map_entry(&self->held, token.serial, nullptr), now_s, value);
}

// The entries of `slots` that hold `serial`: at least one of them owns it.
static bool hold_owned_by_slot(const struct slots_slots *slots, uint64_t serial) {
    EACH (slot, slots_slots_entries(slots)) {
        struct engine_owner_option owner = engine_slot_owner(*slot);
        if (owner.some && owner.value.kind == ENGINE_OWNER_HELD && owner.value.held == serial)
            return true;
    }
    return false;
}

// hold.rs:376-388
void engine_finish_returns(struct engine *self) {
    RETAIN(key, &self->running, finish_return_keep(self, *key));
}

// The running slot's test of `engine_finish_returns`: a return that ends settles its slot.
static bool finish_return_keep(struct engine *self, struct u64_property_property_pair key) {
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    struct engine_owner_option owner = engine_slot_owner(slot);
    if (!(owner.some && owner.value.kind == ENGINE_OWNER_RETURNING))
        return true;
    *slot = engine_slot_settled(slot->target);
    u64_property_property_pair_set_remove(&self->pending, key);
    slots_slots_compact(&self->slots, key);
    u64_property_property_pair_set_add(&self->dirty, key);
    return false;
}

// hold.rs:396-403
bool engine_end_hold(struct engine *self, struct hold_token token, double now_s, struct hold_end end,
                     bool *out, struct engine_error *error) {
    return self->links->end_hold(self, token, now_s, end, out, error);
}

// hold.rs:410-421
bool engine_end_hold_with_fallback(struct engine *self, struct hold_token token, double now_s,
                                   struct hold_end end, struct spring_config_option fallback_spring,
                                   bool *out, struct engine_error *error) {
    if (!fallback_spring.some)
        return engine_end_hold(self, token, now_s, end, out, error);
    return engine_end_hold_with_fallback_inner(self, token, now_s, end, fallback_spring, out, error);
}

// hold.rs:423-430
bool engine_end_hold_full(struct engine *self, struct hold_token token, double now_s, struct hold_end end,
                          bool *out, struct engine_error *error) {
    return engine_end_hold_with_fallback_inner(self, token, now_s, end, (struct spring_config_option){}, out,
                                               error);
}

// hold.rs:432-517
static bool engine_end_hold_with_fallback_inner(struct engine *self, struct hold_token token, double now_s,
                                                struct hold_end end,
                                                struct spring_config_option fallback_spring, bool *out,
                                                struct engine_error *error) {
    if (!engine_has_hold(self, token)) {
        *out = false;
        return true;
    }
    struct motion_property_value velocity =
        end.kind == HOLD_END_RELEASE ? end.release.velocity : MOTION_PROPERTY_VALUE_ZERO;
    if (!engine_validate_value(token.property, velocity, error))
        return false;
    if (!engine_advance(self, now_s, error))
        return false;
    u64_velocity_tracker_map_remove(&self->held, token.serial, nullptr);
    struct f64_f64_pair_option basis = engine_translate_box(self, token.node, token.property);
    struct u64_property_property_pair key = {token.node, token.property};
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    struct motion_property_value from = engine_slot_presented(slot);
    struct transition fallback_decl = {};
    if (fallback_spring.some) {
        fallback_decl = transition_new(
            (struct transition_property){TRANSITION_PROPERTY_ALL}, 0.0,
            (struct timing_function){.kind = TIMING_FUNCTION_SPRING, .spring = fallback_spring.value});
    }
    const struct transition *declaration = nullptr;
    if (!self->still) {
        const struct transitions *transitions = u64_transitions_map_get(self->transitions, token.node);
        declaration = transitions ? transitions_matching(transitions, token.property) : nullptr;
        if (!declaration && fallback_spring.some)
            declaration = &fallback_decl;
        bool moves = !motion_property_value_equal(&from, &slot->target)
                     || (!motion_property_value_equal(&velocity, &MOTION_PROPERTY_VALUE_ZERO) && declaration
                         && declaration->timing.kind == TIMING_FUNCTION_SPRING);
        if (declaration && !(transition_starts(declaration) && moves))
            declaration = nullptr;
    }
    // Do not use observe: its unchanged-target fast path deliberately
    // suppresses redundant commits, whereas this is a presentation release.
    // A fling keeps its release instant; a cancel or a release at rest
    // waits for the first presented frame, as an authored curve does
    // (LLP 1003.001 D6).
    bool fling = !motion_property_value_equal(&velocity, &MOTION_PROPERTY_VALUE_ZERO);
    double at = fmax(now_s, self->shown);
    struct f64_option pend =
        self->start_on_frame && !fling ? (struct f64_option){true, at} : (struct f64_option){};
    struct running_option running = {};
    if (declaration) {
        double start = pend.some ? at : now_s;
        struct running curve = running_start(
            declaration, (struct motion_property_value_motion_property_value_pair){from, velocity},
            slot->target, start, from, 1.0, basis);
        curve.pending = pend;
        running = (struct running_option){true, curve};
    }
    struct motion_property_value presented = slot->target;
    if (running.some) {
        struct motion_property_value_bool_pair sample = running_sample_value(&running.value, at);
        presented = sample.first;
        if (sample.second)
            running = (struct running_option){};
    }
    struct engine_owner_option owner = {};
    if (running.some)
        owner =
            (struct engine_owner_option){true, {.kind = ENGINE_OWNER_RETURNING, .returning = token.serial}};
    engine_slot_set_running(slot, running);
    engine_slot_set_presented(slot, presented);
    engine_slot_set_owner(slot, owner);
    if (engine_slot_running(slot)) {
        u64_property_property_pair_set_add(&self->running, key);
        if (pend.some)
            u64_property_property_pair_set_add(&self->pending, key);
    }
    u64_property_property_pair_set_add(&self->dirty, key);
    *out = true;
    return true;
}

// hold.rs:520-522
static bool hold_allocate_serial(uint64_t *counter, uint64_t *out, struct engine_error *error) {
    return hold_allocate_serials(counter, 1, out, error);
}

// hold.rs:524-530
static bool hold_allocate_serials(uint64_t *counter, uint64_t count, uint64_t *out,
                                  struct engine_error *error) {
    if (*counter > UINT64_MAX - count) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_HOLD_SERIAL_EXHAUSTED};
        return false;
    }
    *out = *counter;
    *counter += count;
    return true;
}
