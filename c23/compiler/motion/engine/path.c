// motion/src/engine/path.rs
#include "../motion.h"

// path.rs:37-43
struct path_track path_track_settled(struct path_value *path) {
    return (struct path_track){.target = path, .from = path, .reversing_adjusted_start = path};
}

// `f64::clamp(0.0, 1.0)`: NaN stays NaN.
static double unit_clamp(double x) {
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}

// path.rs:55-161
void engine_observe_path_full(struct engine *self, uint64_t node, struct path_value_option path) {
    struct u64_property_property_pair key = {node, PROPERTY_PROPERTY_D};
    if (!path.some || !path_value_is_finite(&path.value)) {
        if (u64_path_track_map_remove(&self->paths, node, nullptr)) {
            u64_property_property_pair_set_remove(&self->running, key);
            u64_property_property_pair_set_remove(&self->pending, key);
            u64_property_property_pair_set_remove(&self->played, key);
            slots_slots_remove(&self->slots, key);
            u64_property_property_pair_set_remove(&self->dirty, key);
        }
        return;
    }
    struct path_track *track = u64_path_track_map_get(self->paths, node);
    if (!track) {
        u64_path_track_map_put(&self->paths, node, path_track_settled(BOX(path.value)));
        return;
    }
    if (path_value_equal(track->target, &path.value)) {
        const struct transitions *transitions = u64_transitions_map_get(self->transitions, node);
        if (transitions && !transitions_matching(transitions, PROPERTY_PROPERTY_D)) {
            u64_property_property_pair_set_remove(&self->played, key);
            u64_property_property_pair_set_remove(&self->running, key);
            u64_property_property_pair_set_remove(&self->pending, key);
            slots_slots_remove(&self->slots, key);
            u64_property_property_pair_set_add(&self->dirty, key);
        }
        return;
    }
    // Any new path takes the curve back from the host
    u64_property_property_pair_set_remove(&self->played, key);
    double now = engine_sample_time(self);
    struct running_option running = {};
    const struct engine_slot *slot = slots_slots_get(&self->slots, key);
    if (slot && engine_slot_running(slot))
        running = (struct running_option){true, *engine_slot_running(slot)};
    struct path_value *current = track->target;
    if (running.some) {
        double progress = running_sample_value(&running.value, now).first.x;
        current = BOX(path_value_lerp(track->from, track->target, progress));
    }
    const struct transitions *transitions = u64_transitions_map_get(self->transitions, node);
    const struct transition *matching =
        transitions ? transitions_matching(transitions, PROPERTY_PROPERTY_D) : nullptr;
    struct transition declaration = {};
    bool declared = matching && transition_starts(matching);
    if (declared)
        declaration = transition_governing(matching, PROPERTY_PROPERTY_D);
    struct path_value *next = BOX(path.value);
    if (!declared || !path_value_interpolable(current, next) || path_value_equal(current, next)) {
        // Not interpolable, or nothing covers `d`: at once.
        u64_path_track_map_put(&self->paths, node, path_track_settled(next));
        u64_property_property_pair_set_remove(&self->running, key);
        u64_property_property_pair_set_remove(&self->pending, key);
        if (slots_slots_remove(&self->slots, key).some)
            u64_property_property_pair_set_add(&self->dirty, key);
        return;
    }
    bool reverses = running.some && running.value.curve.kind == CURVE_EASING
                    && path_value_equal(&path.value, track->reversing_adjusted_start);
    struct path_value *adjusted = current;
    double factor = 1.0;
    if (reverses) {
        // CSS §3.2, the reversing case.
        double shortening = running.value.reversing_shortening;
        double progress = running_easing_progress(&running.value, now);
        adjusted = track->target;
        factor = unit_clamp(fabs(progress * shortening + (1.0 - shortening)));
    }
    struct running curve =
        running_start(&declaration,
                      (struct motion_property_value_motion_property_value_pair){
                          motion_property_value_scalar(0.0), MOTION_PROPERTY_VALUE_ZERO},
                      motion_property_value_scalar(1.0), now, motion_property_value_scalar(0.0), factor,
                      (struct f64_f64_pair_option){});
    u64_path_track_map_put(
        &self->paths, node,
        (struct path_track){.target = next, .from = current, .reversing_adjusted_start = adjusted});
    curve.pending = self->start_on_frame ? (struct f64_option){true, now} : (struct f64_option){};
    if (curve.pending.some)
        u64_property_property_pair_set_add(&self->pending, key);
    struct motion_property_value presented = running_sample_value(&curve, now).first;
    engine_keep(self, key,
                (struct engine_slot){.target = motion_property_value_scalar(1.0),
                                     .live = BOX((struct live){presented, {true, curve}, {}})});
    u64_property_property_pair_set_add(&self->running, key);
    u64_property_property_pair_set_add(&self->dirty, key);
}
