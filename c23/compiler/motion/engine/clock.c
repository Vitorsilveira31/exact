// motion/src/engine/clock.rs
#include "../motion.h"

static void engine_join_clocks_unless_held(struct engine *self);

// clock.rs:59-71
void engine_set_animation_clock_full(struct engine *self, uint64_t node, struct slice_option clock) {
    if (clock.some) {
        const struct slice *name = u64_slice_map_get(self->clocks.of, node);
        if (!name || !slice_equal(*name, clock.value)) {
            u64_slice_map_put(&self->clocks.of, node, clock.value);
            engine_join_clock_node(self, node);
        }
    } else {
        u64_slice_map_remove(&self->clocks.of, node, nullptr);
        u64_joining_map_remove(&self->clocks.joining, node, nullptr);
    }
}

// clock.rs:74-76
struct slice_option engine_animation_clock(const struct engine *self, uint64_t node) {
    const struct slice *name = u64_slice_map_get(self->clocks.of, node);
    return name ? (struct slice_option){true, *name} : (struct slice_option){};
}

// clock.rs:84-86
void engine_hold_clock_joins_full(struct engine *self) {
    self->clocks.held = true;
}

// clock.rs:90-92
void engine_join_clocks(struct engine *self) {
    self->links->join_clocks(self);
}

// Whether a play of `node` at `index` joins now, and so is not yet a member.
static bool clock_joins(const struct u64_joining_map *joining, uint64_t node, size_t index) {
    const struct joining *what = u64_joining_map_get(*joining, node);
    if (!what)
        return false;
    if (what->kind == JOINING_NODE)
        return true;
    return size_set_has(what->plays.started, index);
}

// Whether a play of `node` that does not join now is still live: paused, or not yet ended.
static bool clock_node_busy(const struct engine *self, const struct u64_joining_map *joining, uint64_t node,
                            double now) {
    const struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    if (!plays)
        return false;
    for (size_t i = 0; i < plays->count; i++) {
        const struct animation_play *play = &plays->at[i];
        if (!clock_joins(joining, node, i) && !play->pending.some
            && (play->hold.some || animation_play_local(play, now) < animation_end_time(&play->animation)))
            return true;
    }
    return false;
}

// Whether a node on the clock `name`, not following a timeline, is busy.
static bool clock_busy(const struct engine *self, const struct u64_joining_map *joining, struct slice name,
                       double now) {
    EACH (e, self->clocks.of) {
        if (slice_equal(e->value, name) && !engine_timeline_bound(self, e->key)
            && clock_node_busy(self, joining, e->key, now))
            return true;
    }
    return false;
}

// clock.rs:94-182
void engine_join_clocks_full(struct engine *self) {
    self->clocks.held = false;
    struct u64_joining_map joining = TAKE(&self->clocks.joining);
    if (!joining.count)
        return;
    double now = engine_sample_time(self);
    // Each joining clock's origin: kept while a member is live (paused,
    // or not yet ended; a drag-bound play follows its drag, not the
    // clock), else now.
    struct slice_set names = {};
    EACH (e, joining) {
        const struct slice *name = u64_slice_map_get(self->clocks.of, e->key);
        if (name)
            slice_set_add(&names, *name);
    }
    EACH (name, names) {
        bool busy = clock_busy(self, &joining, *name, now);
        if (slice_f64_map_has(self->clocks.pending, *name))
            continue;
        if (!busy || !slice_f64_map_has(self->clocks.origins, *name)) {
            if (self->start_on_frame)
                slice_f64_map_put(&self->clocks.pending, *name, now);
            slice_f64_map_put(&self->clocks.origins, *name, now);
        }
    }
    EACH (e, joining) {
        uint64_t node = e->key;
        const struct joining *what = &e->value;
        const struct slice *name = u64_slice_map_get(self->clocks.of, node);
        if (!name)
            continue;
        const double *origin_at = slice_f64_map_get(self->clocks.origins, *name);
        if (!origin_at)
            continue;
        double origin = *origin_at;
        const double *waiting = slice_f64_map_get(self->clocks.pending, *name);
        struct f64_option waits = waiting ? (struct f64_option){true, *waiting} : (struct f64_option){};
        if (engine_timeline_bound(self, node))
            continue;
        struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
        if (!plays)
            continue;
        for (size_t i = 0; i < plays->count; i++) {
            struct animation_play *play = &plays->at[i];
            // A held play rejoins when it resumes (D6); an ended one
            // stays ended, not restarted by the move.
            bool picked = what->kind == JOINING_NODE || size_set_has(what->plays.started, i)
                          || size_set_has(what->plays.resumed, i);
            if (!picked || play->hold.some
                || animation_play_local(play, now) >= animation_end_time(&play->animation))
                continue;
            // Joining an origin that waits: the member waits too, from
            // its own birth, and the frame gives it the origin's phase.
            play->start = waits.some ? now : clock_boundary(&play->animation, now, origin);
            play->pending = waits.some ? (struct f64_option){true, now} : (struct f64_option){};
            play->clock_wait = waits.some;
            struct property_property_list properties =
                animation_properties_in_mask(keyframes_property_mask(&play->animation.keyframes));
            EACH (p, properties)
                u64_property_property_pair_set_add(&self->dirty,
                                                   (struct u64_property_property_pair){node, *p});
        }
        engine_schedule_animations(self, node);
    }
}

// clock.rs:186-203
void engine_join_clock(struct engine *self, uint64_t node, struct size_list started,
                       struct size_list resumed) {
    if (!u64_slice_map_has(self->clocks.of, node) || started.count + resumed.count == 0)
        return;
    struct joining *entry = u64_joining_map_entry(&self->clocks.joining, node, nullptr);
    if (entry->kind == JOINING_PLAYS) {
        EACH (i, started)
            size_set_add(&entry->plays.started, *i);
        EACH (i, resumed)
            size_set_add(&entry->plays.resumed, *i);
    }
    engine_join_clocks_unless_held(self);
}

// clock.rs:207-212
void engine_join_clock_node(struct engine *self, uint64_t node) {
    if (u64_slice_map_has(self->clocks.of, node)) {
        u64_joining_map_put(&self->clocks.joining, node, (struct joining){.kind = JOINING_NODE});
        engine_join_clocks_unless_held(self);
    }
}

// clock.rs:214-218
static void engine_join_clocks_unless_held(struct engine *self) {
    if (!self->clocks.held)
        engine_join_clocks(self);
}

// clock.rs:221-223
bool engine_clock_pending(const struct engine *self) {
    return self->clocks.pending.count > 0;
}

// clock.rs:241-244
void engine_forget_clock(struct engine *self, uint64_t node) {
    u64_slice_map_remove(&self->clocks.of, node, nullptr);
    u64_joining_map_remove(&self->clocks.joining, node, nullptr);
}

// clock.rs:267-281
double clock_boundary(const struct animation *animation, double now, double origin) {
    bool alternates = animation->direction == ANIMATION_DIRECTION_ALTERNATE
                      || animation->direction == ANIMATION_DIRECTION_ALTERNATE_REVERSE;
    double period = animation->duration * (alternates ? 2.0 : 1.0);
    if (!(period > 0.0 && __builtin_isfinite(period)))
        return now;
    // A join on a boundary, in float, can land a hair before it and take
    // the cycle before: one whole period early, which can end a finite
    // joiner before it shows. Within a nanosecond is on it.
    double into = fmod(now - origin, period);
    if (into < 0.0)
        into += fabs(period);
    return now - (period - into < 1e-9 ? 0.0 : into);
}
