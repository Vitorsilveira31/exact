// motion/src/engine.rs
#include "motion.h"

static bool engine_advance_keep(struct engine *self, struct u64_property_property_pair *key, double now);
static struct f64_option engine_settle_end(const struct engine *self, struct u64_property_property_pair key,
                                           double now);
static struct f64_option engine_settle_max(struct f64_option acc, double t);
static int engine_presentation_order(const void *a, const void *b);

// engine.rs:605-823
bool engine_observe_slot(struct engine *self, struct change change, enum layout_cause cause,
                         struct engine_error *error) {
    if (!engine_validate_value(change.property, change.value, error))
        return false;
    if (change.velocity.some && !engine_validate_value(change.property, change.velocity.value, error))
        return false;
    struct u64_property_property_pair key = {change.node, change.property};
    double now = engine_sample_time(self);
    struct f64_option pend = self->start_on_frame ? (struct f64_option){true, now} : (struct f64_option){};
    // Environment cause snaps idle targets immediately and shifts running
    // `Property::Layout` curves by the environment delta (LLP 1214.001 D2).
    if (cause == LAYOUT_CAUSE_ENVIRONMENT && !self->still) {
        const struct engine_slot *known = slots_slots_get(&self->slots, key);
        if (known && motion_property_value_equal(&known->target, &change.value))
            return true;
        struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
        if (!slot) {
            engine_keep(self, key, engine_slot_settled(change.value));
            u64_property_property_pair_set_add(&self->dirty, key);
            return true;
        }
        struct engine_owner_option owner = engine_slot_owner(slot);
        if (owner.some && owner.value.kind == ENGINE_OWNER_HELD) {
            engine_slot_set_target(slot, change.value);
            return true;
        }
        struct motion_property_value after = change.value;
        if (self->played.count)
            u64_property_property_pair_set_remove(&self->played, key);
        if (change.property == PROPERTY_PROPERTY_LAYOUT) {
            struct running_option taken = engine_slot_take_running(slot);
            if (taken.some) {
                struct running running = taken.value;
                struct motion_property_value delta = motion_property_value_sub(after, slot->target);
                struct motion_property_value from = motion_property_value_add(running.from, delta);
                struct motion_property_value rev =
                    motion_property_value_add(running.reversing_adjusted_start, delta);
                if (motion_property_value_is_finite(from) && motion_property_value_is_finite(rev)) {
                    running.from = from;
                    running.to = after;
                    running.reversing_adjusted_start = rev;
                    struct motion_property_value_bool_pair sampled = running_sample_value(&running, now);
                    if (!sampled.second) {
                        engine_slot_set_target(slot, after);
                        engine_slot_set_running(slot, (struct running_option){true, running});
                        engine_slot_set_presented(slot, sampled.first);
                        u64_property_property_pair_set_add(&self->running, key);
                        const struct running *current = engine_slot_running(slot);
                        if (current && current->pending.some)
                            u64_property_property_pair_set_add(&self->pending, key);
                        u64_property_property_pair_set_add(&self->dirty, key);
                        return true;
                    }
                }
                engine_slot_set_owner(slot, (struct engine_owner_option){});
                engine_slot_set_target(slot, after);
                engine_slot_set_presented(slot, after);
                u64_property_property_pair_set_remove(&self->running, key);
                u64_property_property_pair_set_remove(&self->pending, key);
                u64_property_property_pair_set_add(&self->dirty, key);
                return true;
            }
        } else {
            engine_slot_take_running(slot);
            engine_slot_set_owner(slot, (struct engine_owner_option){});
            u64_property_property_pair_set_remove(&self->running, key);
            u64_property_property_pair_set_remove(&self->pending, key);
        }
        engine_slot_set_target(slot, after);
        engine_slot_set_presented(slot, after);
        u64_property_property_pair_set_add(&self->dirty, key);
        return true;
    }
    // Layout moves only under `-exact-layout-transition`; a spring on a property no spring drives as
    // physics is its curve from rest (LLP 1062 D3).
    const struct transition *matching = nullptr;
    bool covered = true;
    if (change.property == PROPERTY_PROPERTY_LAYOUT) {
        matching = u64_transition_map_get(self->layout, change.node);
        covered = matching != nullptr;
    } else if (self->transitions.count) {
        const struct transitions *row = u64_transitions_map_get(self->transitions, change.node);
        if (row) {
            matching = transitions_matching(row, change.property);
            covered = matching != nullptr;
        }
    }
    struct transition declaration = {};
    bool has_declaration = matching && transition_starts(matching) && !self->still;
    if (has_declaration)
        declaration = transition_governing(matching, change.property);

    // An unchanged settled slot (most of a touched node's) changes nothing; asking for it mutably
    // would make an entry of a bit.
    bool is_spring = has_declaration && declaration.timing.kind == TIMING_FUNCTION_SPRING;
    bool released = change.velocity.some
                    && !motion_property_value_equal(&change.velocity.value, &MOTION_PROPERTY_VALUE_ZERO)
                    && is_spring;
    const struct engine_slot *settled = slots_slots_get(&self->slots, key);
    if (settled && !released && !settled->live
        && motion_property_value_equal(&settled->target, &change.value)) {
        if (self->played.count)
            u64_property_property_pair_set_remove(&self->played, key);
        return true;
    }
    struct f64_f64_pair_option basis =
        is_spring ? engine_translate_box(self, change.node, change.property) : (struct f64_f64_pair_option){};
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    if (!slot) {
        engine_keep(self, key, engine_slot_settled(change.value));
        u64_property_property_pair_set_add(&self->dirty, key);
        return true;
    }

    struct motion_property_value after = change.value;
    // A played transition comes back to be sampled (or played again): a retarget measures from its
    // curve, as for a running one.
    bool played = self->played.count && u64_property_property_pair_set_remove(&self->played, key);
    struct engine_owner_option owner = engine_slot_owner(slot);
    if (owner.some && owner.value.kind == ENGINE_OWNER_HELD) {
        engine_slot_set_target(slot, after);
        return true;
    }
    struct running_option taken = engine_slot_take_running(slot);
    if (!taken.some) {
        if (motion_property_value_equal(&after, &slot->target) && !released)
            return true;
        engine_slot_set_owner(slot, (struct engine_owner_option){});
        struct motion_property_value before = engine_slot_presented(slot);
        engine_slot_set_target(slot, after);
        if (has_declaration) {
            struct motion_property_value velocity =
                change.velocity.some ? change.velocity.value : MOTION_PROPERTY_VALUE_ZERO;
            struct running running = running_start(
                &declaration, (struct motion_property_value_motion_property_value_pair){before, velocity},
                after, now, before, 1.0, basis);
            running.pending = pend;
            struct motion_property_value presented = running_sample_value(&running, now).first;
            engine_slot_set_running(slot, (struct running_option){true, running});
            engine_slot_set_presented(slot, presented);
        } else {
            engine_slot_set_presented(slot, after);
        }
    } else {
        struct running running = taken.value;
        // Coverage survives a zero duration; timing changes do not rewrite a running curve (CSS
        // Transitions §3). Compared as changes state it (the slot's target): a curve between colour
        // spaces ends in Oklab.
        if (motion_property_value_equal(&after, &slot->target) && covered) {
            engine_slot_set_running(slot, (struct running_option){true, running});
            if (played)
                u64_property_property_pair_set_add(&self->played, key);
            return true;
        }
        engine_slot_set_owner(slot, (struct engine_owner_option){});
        struct running_sample current = running_sample(&running, now);
        engine_slot_set_target(slot, after);
        struct motion_property_value inherited =
            change.velocity.some ? change.velocity.value : current.velocity;
        bool restart = has_declaration
                       && (!motion_property_value_equal(&current.value, &after)
                           || (!motion_property_value_equal(&inherited, &MOTION_PROPERTY_VALUE_ZERO)
                               && declaration.timing.kind == TIMING_FUNCTION_SPRING));
        if (!restart) {
            engine_slot_set_presented(slot, after);
            u64_property_property_pair_set_remove(&self->running, key);
            u64_property_property_pair_set_remove(&self->pending, key);
            u64_property_property_pair_set_add(&self->dirty, key);
            return true;
        }
        bool is_easing = declaration.timing.kind == TIMING_FUNCTION_EASING;
        struct motion_property_value rev_start = current.value;
        double factor = 1.0;
        if (is_easing && motion_property_value_same(after, running.reversing_adjusted_start)) {
            // CSS §3.2, the reversing case.
            double progress = running_easing_progress(&running, now);
            rev_start = running.to;
            factor = fabs(progress * running.reversing_shortening + (1.0 - running.reversing_shortening));
            factor = factor < 0.0 ? 0.0 : factor > 1.0 ? 1.0 : factor;
        }
        struct running next = running_start(
            &declaration, (struct motion_property_value_motion_property_value_pair){current.value, inherited},
            after, now, rev_start, factor, basis);
        next.pending = pend;
        struct motion_property_value presented = running_sample_value(&next, now).first;
        engine_slot_set_running(slot, (struct running_option){true, next});
        engine_slot_set_presented(slot, presented);
    }
    if (engine_slot_running(slot)) {
        u64_property_property_pair_set_add(&self->running, key);
        if (pend.some)
            u64_property_property_pair_set_add(&self->pending, key);
    }
    u64_property_property_pair_set_add(&self->dirty, key);
    return true;
}

// engine.rs:848-866
bool engine_snap(struct engine *self, uint64_t node, enum property_property property,
                 struct motion_property_value value, struct engine_error *error) {
    if (!engine_validate_value(property, value, error))
        return false;
    struct u64_property_property_pair key = {node, property};
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, key);
    if (slot) {
        struct engine_owner_option owner = engine_slot_owner(slot);
        if (owner.some && owner.value.kind == ENGINE_OWNER_HELD)
            return true;
        engine_slot_set_owner(slot, (struct engine_owner_option){});
        engine_slot_set_running(slot, (struct running_option){});
        engine_slot_set_target(slot, value);
        engine_slot_set_presented(slot, value);
        u64_property_property_pair_set_remove(&self->running, key);
        u64_property_property_pair_set_remove(&self->pending, key);
        u64_property_property_pair_set_remove(&self->played, key);
        u64_property_property_pair_set_add(&self->dirty, key);
        slots_slots_compact(&self->slots, key);
    }
    return true;
}

// engine.rs:871-873
bool engine_advance(struct engine *self, double now, struct engine_error *error) {
    return self->links->advance(self, now, error);
}

// engine.rs:875-905
bool engine_advance_full(struct engine *self, double now, struct engine_error *error) {
    if (!engine_validate_time(self, now, error))
        return false;
    self->now = now;
    now = engine_sample_time(self);
    if (self->running.count)
        RETAIN(key, &self->running, engine_advance_keep(self, key, now));
    if (self->played.count)
        engine_retire_played(self, now);
    if (self->animating.count)
        engine_advance_animations(self);
    return true;
}

// The running curve of `key` takes its next sample: it presents its value, or its target once it is
// done. Returns whether it keeps running.
static bool engine_advance_keep(struct engine *self, struct u64_property_property_pair *key, double now) {
    struct engine_slot *slot = slots_slots_get_mut(&self->slots, *key);
    struct motion_property_value_bool_pair sampled = running_sample_value(engine_slot_running(slot), now);
    engine_slot_set_presented(slot, sampled.second ? slot->target : sampled.first);
    if (sampled.second) {
        engine_slot_set_running(slot, (struct running_option){});
        engine_slot_set_owner(slot, (struct engine_owner_option){});
        if (self->pending.count)
            u64_property_property_pair_set_remove(&self->pending, *key);
        slots_slots_compact(&self->slots, *key);
    }
    u64_property_property_pair_set_add(&self->dirty, *key);
    return !sampled.second;
}

// engine.rs:907-915
bool engine_validate_time(const struct engine *self, double now, struct engine_error *error) {
    if (!isfinite(now)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_NON_FINITE};
        return false;
    }
    if (now < self->now) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_CLOCK_WENT_BACKWARDS};
        return false;
    }
    return true;
}

static int engine_presentation_order(const void *a, const void *b) {
    const struct engine_presentation *x = a, *y = b;
    if (x->node != y->node)
        return x->node < y->node ? -1 : 1;
    if (x->property != y->property)
        return x->property < y->property ? -1 : 1;
    return 0;
}

// engine.rs:919-963
struct engine_presentation_list engine_frame(struct engine *self) {
    // A timeline's consumers are held where its source now is, so this frame carries both (LLP 1057.003
    // D2).
    if (!timelines_is_empty(&self->timelines))
        engine_seek_timelines(self);
    struct engine_presentation_list out = {};
    if (!self->dirty.count)
        return out;
    struct u64_property_property_pair_set dirty = TAKE(&self->dirty);
    bool has_animations = self->animations.count;
    EACH (key, dirty) {
        const struct engine_slot *slot = slots_slots_get(&self->slots, *key);
        struct motion_property_value_option underlying =
            slot ? (struct motion_property_value_option){true, engine_slot_presented(slot)}
                 : (struct motion_property_value_option){};
        const struct running *running = slot ? engine_slot_running(slot) : nullptr;
        // A sampling host paints an animation over the property's own value; a running transition is
        // above animations in the CSS cascade, so it wins while it runs (LLP 1055 D5).
        struct motion_property_value_option animated = {};
        if (has_animations && !engine_lowered_for(self, key->first, key->second) && !running) {
            struct motion_property_value_option base_value =
                underlying.some ? underlying : engine_base(key->second);
            if (base_value.some)
                animated = engine_animated(self, key->first, key->second, base_value.value);
        }
        struct motion_property_value_option chosen = animated.some ? animated : underlying;
        if (chosen.some)
            PUSH(&out, {key->first, key->second, chosen.value});
    }
    dirty.count = 0;
    self->dirty = dirty;
    if (out.count > 1)
        SORT(&out, engine_presentation_order);
    return out;
}

// engine.rs:973-992
struct spring_descriptor_option engine_spring_descriptor_full(const struct engine *self, uint64_t node,
                                                              enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    const struct running *running = slot ? engine_slot_running(slot) : nullptr;
    if (!running || running->curve.kind != CURVE_SPRING)
        return (struct spring_descriptor_option){};
    return (struct spring_descriptor_option){true,
                                             {
                                                 .start = running_start_at(running, engine_sample_time(self)),
                                                 .from = running->from,
                                                 .target = running->to,
                                                 .velocity = running->curve.spring.velocity,
                                                 .config = running->curve.spring.config,
                                             }};
}

// engine.rs:1000-1010
struct spring_frames_option engine_spring_frames_full(const struct engine *self, uint64_t node,
                                                      enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    const struct running *running = slot ? engine_slot_running(slot) : nullptr;
    if (!running)
        return (struct spring_frames_option){};
    struct f64_motion_property_value_list_pair_option frames = running_spring_frames(running);
    if (!frames.some)
        return (struct spring_frames_option){};
    return (struct spring_frames_option){true,
                                         {
                                             .node = node,
                                             .property = property,
                                             .start = running_start_at(running, engine_sample_time(self)),
                                             .duration = frames.value.first,
                                             .values = frames.value.second,
                                         }};
}

// engine.rs:1013-1015
struct motion_property_value_option engine_value(const struct engine *self, uint64_t node,
                                                 enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    if (!slot)
        return (struct motion_property_value_option){};
    return (struct motion_property_value_option){true, engine_slot_presented(slot)};
}

// engine.rs:1032-1034
struct motion_property_value_option engine_target(const struct engine *self, uint64_t node,
                                                  enum property_property property) {
    const struct engine_slot *slot =
        slots_slots_get(&self->slots, (struct u64_property_property_pair){node, property});
    if (!slot)
        return (struct motion_property_value_option){};
    return (struct motion_property_value_option){true, slot->target};
}

// engine.rs:1037-1039
bool engine_quiescent(const struct engine *self) {
    return !self->running.count && !self->animating.count && !engine_clock_pending(self);
}

// The clock time at which one running or played curve of `key` ends, if it has one.
static struct f64_option engine_settle_end(const struct engine *self, struct u64_property_property_pair key,
                                           double now) {
    const struct engine_slot *slot = slots_slots_get(&self->slots, key);
    const struct running *running = slot ? engine_slot_running(slot) : nullptr;
    if (!running)
        return (struct f64_option){};
    return (struct f64_option){true, running_end_at(running, now)};
}

static struct f64_option engine_settle_max(struct f64_option acc, double t) {
    return (struct f64_option){true, acc.some ? fmax(acc.value, t) : t};
}

// engine.rs:1068-1077
struct f64_option engine_settle_time(const struct engine *self) {
    double now = engine_sample_time(self);
    struct f64_option acc = {};
    EACH (key, self->running) {
        struct f64_option end = engine_settle_end(self, *key, now);
        if (end.some)
            acc = engine_settle_max(acc, end.value);
    }
    EACH (key, self->played) {
        struct f64_option end = engine_settle_end(self, *key, now);
        if (end.some)
            acc = engine_settle_max(acc, end.value);
    }
    struct f64_option animations = engine_animations_settle_time(self);
    if (animations.some)
        acc = engine_settle_max(acc, animations.value);
    return acc;
}

// engine.rs:1084-1090
struct motion_property_value_option engine_base(enum property_property property) {
    // What an animation samples over when the property has no value of its own: its numeric initial
    // value, or for a colour with none (paint `none`) transparent, so keyframes that give both ends
    // still play. Keyframes read both factors of a scale, of which the identity has one.
    if (property == PROPERTY_PROPERTY_SCALE)
        return (struct motion_property_value_option){true, motion_property_value_new(1.0, 1.0)};
    if (property_property_is_color(property))
        return (struct motion_property_value_option){true, MOTION_PROPERTY_VALUE_ZERO};
    return property_property_identity(property);
}

// engine.rs:1092-1100
bool engine_validate_value(enum property_property property, struct motion_property_value value,
                           struct engine_error *error) {
    if (!motion_property_value_is_finite(value)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_NON_FINITE};
        return false;
    }
    if (!motion_property_value_fits(value, property)) {
        *error = (struct engine_error){.kind = ENGINE_ERROR_INVALID_VALUE_SHAPE};
        return false;
    }
    return true;
}
