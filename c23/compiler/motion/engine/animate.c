// motion/src/engine/animate.rs
#include "../motion.h"

static void engine_dirty_mask(struct engine *self, uint64_t node, uint32_t mask);
static bool engine_dark_of(const struct engine *self, uint64_t node);
static struct f64_f64_option_f64_option_triple animate_step_play_timing(const struct animation_play *prior,
                                                                        bool paused, double now,
                                                                        struct f64_option pend, bool bound,
                                                                        bool on_clock);
static bool engine_advance_node(struct engine *self, uint64_t node, double now);
static bool animate_same_names(const struct animation_play_list *plays, const struct animation_list *list);
static bool animate_match_old(const struct animation_play_list *old, const struct animation *a,
                              const size_t *used, uint32_t used_count, size_t *out);

// animate.rs:45-48
double animation_play_local(const struct animation_play *self, double now) {
    if (self->hold.some)
        return self->hold.value;
    return (self->pending.some ? self->pending.value : now) - self->start;
}

// animate.rs:51-53
double animation_play_end_at(const struct animation_play *self, double now) {
    return self->start + animation_end_time(&self->animation)
           + (self->pending.some ? fmax(now - self->pending.value, 0.0) : 0.0);
}

// animate.rs:55-57
bool animation_play_live(const struct animation_play *self, double now) {
    return !self->hold.some && animation_play_local(self, now) <= animation_end_time(&self->animation);
}

// animate.rs:60-64
bool animation_play_sampled(const struct animation_play *self, const struct bool_x29 *lowered, bool forced) {
    if (forced)
        return true;
    struct property_property_list props =
        animation_properties_in_mask(keyframes_property_mask(&self->animation.keyframes));
    EACH (p, props) {
        if (!lowered->at[*p])
            return true;
    }
    return false;
}

// animate.rs:78-223
bool engine_set_animations_full(struct engine *self, uint64_t node, const struct animations *animations,
                                struct engine_error *error) {
    struct animation_error invalid;
    if (!animations_validate(animations, &invalid)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_INVALID_ANIMATION};
        return false;
    }
    double now = engine_sample_time(self);
    struct f64_option pend = self->start_on_frame ? (struct f64_option){true, now} : (struct f64_option){};
    // A timeline-bound play keeps its held time: the timeline, not the
    // row's play state, holds it (LLP 1057.003 D2).
    bool bound = engine_timeline_bound(self, node);
    if (!animations->value.count) {
        struct animation_play_list old = {};
        if (u64_animation_play_list_map_remove(&self->animations, node, &old)) {
            engine_dirty_mask(self, node, animate_plays_mask(old, false));
            u64_set_remove(&self->animating, node);
        }
        return true;
    }
    bool on_clock = engine_animation_clock(self, node).some;
    bool culled = u64_set_has(self->culled, node);
    struct size_list started = {};
    struct size_list resumed = {};
    uint32_t mask = 0;
    struct animation_play_list *found = u64_animation_play_list_map_get(self->animations, node);
    if (found && animate_same_names(found, &animations->value)) {
        // With the same names in the same order, pairing from the end
        // matches every play to its own slot, even for repeated names.
        bool any_resumed = false;
        bool all_same = !bound;
        for (uint32_t i = 0; i < found->count; i++) {
            struct animation_play *prior = &found->at[i];
            const struct animation *a = &animations->value.at[i];
            double old_local = animation_play_local(prior, now);
            bool old_held = prior->hold.some;
            prior->animation.paused = a->paused;
            bool same = animation_equal(&prior->animation, a);
            mask |= keyframes_property_mask(&prior->animation.keyframes);
            struct f64_f64_option_f64_option_triple timing =
                animate_step_play_timing(prior, a->paused, now, pend, bound, on_clock);
            if (on_clock && !bound && old_held && !a->paused)
                PUSH(&resumed, (size_t)i);
            prior->start = timing.first;
            prior->hold = timing.second;
            prior->clock_wait = prior->clock_wait && timing.third.some;
            prior->pending = timing.third;
            if (!same) {
                struct animation *current = &prior->animation;
                current->duration = a->duration;
                current->delay = a->delay;
                current->iterations = a->iterations;
                current->direction = a->direction;
                current->fill = a->fill;
                if (!easing_equal(&current->easing, &a->easing))
                    current->easing = easing_clone(&a->easing);
                current->keyframes = keyframes_clone(&a->keyframes);
                if (!culled || isfinite(animation_end_time(a)))
                    mask |= keyframes_property_mask(&a->keyframes);
            }
            any_resumed |= old_held && !prior->hold.some;
            all_same &= same && old_local == animation_play_local(prior, now);
        }
        // Resuming at the held value needs no new presentation (LLP 1055 D13).
        if (any_resumed && all_same)
            mask = 0;
    } else {
        struct animation_play_list old = {};
        u64_animation_play_list_map_remove(&self->animations, node, &old);
        size_t used[MAX_ANIMATIONS] = {};
        uint32_t count = animations->value.count;
        struct animation_play_list next = {};
        // CSS Animations 2 §4.3: walk the new list from its end, pairing each
        // name with the last unmatched old animation of that name, so two
        // entries of one name are two animations and a reorder restarts none.
        // Exit plays can extend the old list, but each new entry matches at most once.
        for (uint32_t rev_i = 0; rev_i < count; rev_i++) {
            uint32_t idx = count - 1 - rev_i;
            const struct animation *a = &animations->value.at[idx];
            struct animation_play play;
            size_t i;
            if (animate_match_old(&old, a, used, next.count, &i)) {
                used[next.count] = i;
                const struct animation_play *prior = &old.at[i];
                struct f64_f64_option_f64_option_triple timing =
                    animate_step_play_timing(prior, a->paused, now, pend, bound, on_clock);
                if (on_clock && !bound && prior->hold.some && !a->paused)
                    PUSH(&resumed, (size_t)idx);
                play = (struct animation_play){
                    .animation = animation_clone(a),
                    .start = timing.first,
                    .hold = timing.second,
                    .dark = prior->dark,
                    .pending = timing.third,
                    .clock_wait = prior->clock_wait && timing.third.some,
                };
            } else {
                if (on_clock)
                    PUSH(&started, (size_t)idx);
                play = (struct animation_play){
                    .animation = animation_clone(a),
                    .start = now,
                    .hold = a->paused ? (struct f64_option){true, 0.0} : (struct f64_option){},
                    .dark = engine_dark_of(self, node),
                    .pending = (!a->paused && !bound && !on_clock) ? pend : (struct f64_option){},
                };
            }
            PUSH(&next, play);
        }
        REVERSE(&next);
        REVERSE(&started);
        REVERSE(&resumed);
        mask = animate_plays_mask(old, false) | animate_plays_mask(next, culled);
        u64_animation_play_list_map_put(&self->animations, node, next);
    }
    engine_dirty_mask(self, node, mask);
    engine_schedule_animations(self, node);
    engine_seek_bound(self, node);
    if (on_clock && (started.count > 0 || resumed.count > 0))
        engine_join_clock(self, node, started, resumed);
    return true;
}

// animate.rs:225-229
static void engine_dirty_mask(struct engine *self, uint64_t node, uint32_t mask) {
    EACH (property, animation_properties_in_mask(mask)) {
        u64_property_property_pair_set_add(&self->dirty,
                                           (struct u64_property_property_pair){node, *property});
    }
}

// animate.rs:233-252
void engine_schedule_animations(struct engine *self, uint64_t node) {
    double now = engine_sample_time(self);
    bool forced = u64_set_has(self->forced, node);
    bool culled = u64_set_has(self->culled, node);
    struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    // A pending play keeps the clock until the frame starts it, lowered
    // or not (LLP 1003.001 D1). Culled infinite plays request zero wakes
    // (LLP 1214.001 D3).
    bool wanted = false;
    if (plays) {
        EACH (p, *plays) {
            if (culled && !isfinite(animation_end_time(&p->animation)))
                continue;
            if (p->pending.some
                || (animation_play_live(p, now) && animation_play_sampled(p, &self->lowered, forced))) {
                wanted = true;
                break;
            }
        }
    }
    if (wanted)
        u64_set_add(&self->animating, node);
    else
        u64_set_remove(&self->animating, node);
}

// animate.rs:254-279
void engine_set_visible_full(struct engine *self, uint64_t node, bool visible) {
    if (visible) {
        if (!u64_set_remove(&self->culled, node))
            return;
        double now = engine_sample_time(self);
        bool forced = u64_set_has(self->forced, node);
        struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
        if (plays) {
            uint32_t mask = 0;
            EACH (play, *plays) {
                if (animation_play_live(play, now) || play->pending.some)
                    mask |= keyframes_property_mask(&play->animation.keyframes);
            }
            EACH (property, animation_properties_in_mask(mask)) {
                if (forced || !self->lowered.at[*property])
                    u64_property_property_pair_set_add(&self->dirty,
                                                       (struct u64_property_property_pair){node, *property});
            }
        }
        engine_schedule_animations(self, node);
    } else if (u64_set_add(&self->culled, node)) {
        engine_schedule_animations(self, node);
    }
}

// animate.rs:319-321
bool engine_lowered_for(const struct engine *self, uint64_t node, enum property_property property) {
    return self->lowered.at[property] && !u64_set_has(self->forced, node);
}

// animate.rs:346-348
struct motion_property_value_option engine_animated(const struct engine *self, uint64_t node,
                                                    enum property_property property,
                                                    struct motion_property_value underlying) {
    return self->links->animated(self, node, property, underlying);
}

// animate.rs:350-361
struct motion_property_value_option engine_animated_full(const struct engine *self, uint64_t node,
                                                         enum property_property property,
                                                         struct motion_property_value underlying) {
    struct motion_property_value_option out = {};
    const struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    if (!plays)
        return out;
    double now = engine_sample_time(self);
    for (uint32_t i = plays->count; i-- > 0;) {
        const struct animation_play *play = &plays->at[i];
        struct motion_property_value_option value = animation_sample_in(
            &play->animation, animation_play_local(play, now), property, underlying, play->dark);
        if (value.some)
            return value;
    }
    return out;
}

// animate.rs:373-398
bool engine_play_exit_full(struct engine *self, uint64_t node, const struct animations *exit, double *out,
                           struct engine_error *error) {
    struct animation_error invalid;
    if (!animations_validate_ending(exit, &invalid)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_INVALID_ANIMATION};
        return false;
    }
    double now = engine_sample_time(self);
    bool dark = engine_dark_of(self, node);
    struct f64_option pending = self->start_on_frame ? (struct f64_option){true, now} : (struct f64_option){};
    uint32_t mask = 0;
    EACH (a, exit->value)
        mask |= keyframes_property_mask(&a->keyframes);
    engine_dirty_mask(self, node, mask);
    struct animation_play_list *plays = u64_animation_play_list_map_entry(&self->animations, node, nullptr);
    EACH (a, exit->value) {
        struct animation_play play = {
            .animation = animation_clone(a),
            .start = now,
            .dark = dark,
            .pending = pending,
        };
        PUSH(plays, play);
    }
    u64_set_add(&self->animating, node);
    *out = now + animations_end_time(exit);
    return true;
}

// animate.rs:434-436
static bool engine_dark_of(const struct engine *self, uint64_t node) {
    const bool *dark = u64_bool_map_get(self->node_dark, node);
    return dark ? *dark : self->dark;
}

// animate.rs:440-472
void engine_advance_animations(struct engine *self) {
    double now = engine_sample_time(self);
    RETAIN(node, &self->animating, engine_advance_node(self, *node, now));
}

// animate.rs:476-484
struct f64_option engine_animations_settle_time(const struct engine *self) {
    double now = engine_sample_time(self);
    struct f64_option out = {};
    EACH (entry, self->animations) {
        EACH (p, entry->value) {
            if (p->hold.some || !isfinite(animation_end_time(&p->animation)))
                continue;
            double t = animation_play_end_at(p, now);
            if (!(t > now))
                continue;
            out.value = out.some ? fmax(out.value, t) : t;
            out.some = true;
        }
    }
    return out;
}

// animate.rs:487-502
static struct f64_f64_option_f64_option_triple animate_step_play_timing(const struct animation_play *prior,
                                                                        bool paused, double now,
                                                                        struct f64_option pend, bool bound,
                                                                        bool on_clock) {
    if (bound)
        return (struct f64_f64_option_f64_option_triple){prior->start, prior->hold, {}};
    if (!prior->hold.some && paused)
        return (struct f64_f64_option_f64_option_triple){
            prior->start, {true, animation_play_local(prior, now)}, {}};
    if (prior->hold.some && !paused && on_clock)
        return (struct f64_f64_option_f64_option_triple){now, {}, {}};
    if (prior->hold.some && !paused)
        return (struct f64_f64_option_f64_option_triple){now - prior->hold.value, {}, pend};
    return (struct f64_f64_option_f64_option_triple){prior->start, prior->hold, prior->pending};
}

// animate.rs:504-509
uint32_t animate_plays_mask(struct animation_play_list plays, bool culled) {
    uint32_t mask = 0;
    EACH (p, plays) {
        if (!(culled && !isfinite(animation_end_time(&p->animation))))
            mask |= keyframes_property_mask(&p->animation.keyframes);
    }
    return mask;
}

// Advances one node's plays by a frame; returns whether the node stays animating.
static bool engine_advance_node(struct engine *self, uint64_t node, double now) {
    const struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    bool forced = u64_set_has(self->forced, node);
    bool culled = u64_set_has(self->culled, node);
    uint32_t mask = 0;
    bool keep = false;
    EACH (play, *plays) {
        if (culled && !isfinite(animation_end_time(&play->animation)))
            continue;
        mask |= keyframes_property_mask(&play->animation.keyframes);
        if (!keep
            && (play->pending.some
                || (animation_play_live(play, now) && animation_play_sampled(play, &self->lowered, forced))))
            keep = true;
    }
    EACH (property, animation_properties_in_mask(mask)) {
        if (forced || !self->lowered.at[*property])
            u64_property_property_pair_set_add(&self->dirty,
                                               (struct u64_property_property_pair){node, *property});
    }
    return keep;
}

static bool animate_same_names(const struct animation_play_list *plays, const struct animation_list *list) {
    if (plays->count != list->count)
        return false;
    for (uint32_t i = 0; i < list->count; i++) {
        if (!slice_equal(plays->at[i].animation.name, list->at[i].name))
            return false;
    }
    return true;
}

// The last old play of the same name that no earlier new entry has matched.
static bool animate_match_old(const struct animation_play_list *old, const struct animation *a,
                              const size_t *used, uint32_t used_count, size_t *out) {
    for (size_t i = old->count; i-- > 0;) {
        if (!slice_equal(old->at[i].animation.name, a->name))
            continue;
        bool taken = false;
        for (uint32_t k = 0; k < used_count; k++)
            taken |= used[k] == i;
        if (!taken) {
            *out = i;
            return true;
        }
    }
    return false;
}
