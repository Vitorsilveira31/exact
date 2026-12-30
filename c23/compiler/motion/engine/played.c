// motion/src/engine/played.rs
#include "../motion.h"

static struct played_curve_option played_curve(const struct running *running);

// played.rs:137-169
struct played_transition_option engine_play_transition_full(struct engine *self, uint64_t node,
                                                            enum property_property property) {
    struct u64_property_property_pair key = {node, property};
    double at = engine_sample_time(self);
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    if (!slot || engine_slot_owner(slot).some)
        return (struct played_transition_option){};
    const struct running *running = engine_slot_running(slot);
    if (!running)
        return (struct played_transition_option){};
    struct played_curve_option curve = played_curve(running);
    if (!curve.some)
        return (struct played_transition_option){};
    // A played transition is its host's: it never waits for a frame here (LLP 1003.001 D8).
    struct played_transition played = {
        .from = running->from,
        .to = running->to,
        .start = running_start_at(running, at),
        .curve = curve.value,
    };
    struct motion_property_value target = slot->target;
    engine_slot_set_presented(slot, target);
    if (slot->live && slot->live->running.some) {
        slot->live->running.value.start = played.start;
        slot->live->running.value.pending = (struct f64_option){};
    }
    u64_property_property_pair_set_remove(&self->pending, key);
    u64_property_property_pair_set_remove(&self->running, key);
    u64_property_property_pair_set_add(&self->played, key);
    u64_property_property_pair_set_add(&self->dirty, key);
    return (struct played_transition_option){true, played};
}

// Whether a played transition is still in flight at `now`. One that has ended settles at the target it
// presents, and is presented again, so that an animation it covered shows.
static bool played_keep(struct engine *self, struct u64_property_property_pair key, double now) {
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    if (!slot)
        return false;
    const struct running *running = engine_slot_running(slot);
    bool done = !running || running_sample_value(running, now).second;
    if (done) {
        engine_slot_set_running(slot, (struct running_option){});
        u64_property_property_pair_set_add(&self->dirty, key);
    }
    return !done;
}

// played.rs:220-233
// Played transitions that would have ended by `now` are dropped: their slots settle at the target
// they already present, and are presented again, so that an animation the transition covered shows.
void engine_retire_played(struct engine *self, double now) {
    RETAIN(key, &self->played, played_keep(self, *key, now));
}

// played.rs:237-248
// A running transition's shape, as a host plays it.
static struct played_curve_option played_curve(const struct running *running) {
    if (running->curve.kind == CURVE_EASING) {
        return (struct played_curve_option){
            true,
            {.kind = PLAYED_CURVE_EASING,
             .easing = {running->curve.easing.easing, running->curve.easing.duration}}};
    }
    struct f64_motion_property_value_list_pair_option frames = running_spring_frames(running);
    if (!frames.some)
        return (struct played_curve_option){};
    return (struct played_curve_option){
        true, {.kind = PLAYED_CURVE_FRAMES, .frames = {frames.value.first, frames.value.second}}};
}
