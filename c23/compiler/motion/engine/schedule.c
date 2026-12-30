// motion/src/engine/schedule.rs
#include "../motion.h"

// schedule.rs:14-78
struct f64_option engine_next_change_full(const struct engine *self) {
    double now = engine_sample_time(self);
    if (engine_clock_pending(self))
        return (struct f64_option){true, now};
    struct f64_option best = {};
    EACH (key, self->running) {
        const struct engine_slot *slot = slots_slots_get(&self->slots, *key);
        const struct running *run = slot ? engine_slot_running(slot) : nullptr;
        if (!run)
            continue;
        double next = now;
        if (run->pending.some)
            next = now;
        else if (now < run->start)
            next = run->start;
        else if (run->curve.kind == CURVE_EASING && run->curve.easing.easing.kind == EASING_STEPS
                 && run->curve.easing.duration > 0.0) {
            double count = run->curve.easing.easing.steps.count;
            double duration = run->curve.easing.duration;
            double step = floor((now - run->start) / duration * count) + 1.0;
            next = fmin(run->start + step / count * duration, running_end_at(run, now));
        }
        if (next <= now)
            return (struct f64_option){true, now};
        best = (struct f64_option){true, best.some ? fmin(best.value, next) : next};
    }
    EACH (node, self->animating) {
        bool culled = u64_set_has(self->culled, *node);
        bool forced = u64_set_has(self->forced, *node);
        struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, *node);
        if (!plays)
            UNREACHABLE("an animating node has animations");
        EACH (play, *plays) {
            if (play->hold.some || (culled && !__builtin_isfinite(animation_end_time(&play->animation))))
                continue;
            uint32_t mask = keyframes_property_mask(&play->animation.keyframes);
            struct property_property_list properties = animation_properties_in_mask(mask);
            EACH (property, properties) {
                if (!forced && self->lowered.at[*property])
                    continue;
                if (play->pending.some)
                    return (struct f64_option){true, now};
                struct motion_property_value_option underlying = engine_target(self, *node, *property);
                if (!underlying.some)
                    underlying = engine_base(*property);
                if (!underlying.some)
                    continue;
                struct f64_option local =
                    animation_next_change(&play->animation, animation_play_local(play, now), *property,
                                          underlying.value, play->dark);
                if (local.some) {
                    double next = fmax(play->start + local.value, now);
                    if (next <= now)
                        return (struct f64_option){true, now};
                    best = (struct f64_option){true, best.some ? fmin(best.value, next) : next};
                }
            }
        }
    }
    return best;
}
