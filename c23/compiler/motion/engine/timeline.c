// motion/src/engine/timeline.rs
#include "../motion.h"

static void engine_seek_timeline(struct engine *self, size_t i);

// timeline.rs:61-63
bool timelines_is_empty(const struct timelines *self) {
    return !self->bound.count;
}

// timeline.rs:72-74
bool timelines_is_bound(const struct timelines *self, uint64_t node) {
    EACH (b, self->bound) {
        if (b->first == node)
            return true;
    }
    return false;
}

// timeline.rs:84-99
void engine_set_drag_timeline_full(struct engine *self, uint64_t node, struct bool_option x) {
    struct u64_bool_pair_list *sources = &self->timelines.sources;
    size_t at = sources->count;
    for (size_t i = 0; i < sources->count; i++) {
        if (sources->at[i].first == node) {
            at = i;
            break;
        }
    }
    bool found = at < sources->count;
    if (x.some && found)
        sources->at[at].second = x.value;
    else if (x.some)
        PUSH(sources, {node, x.value});
    else if (found)
        REMOVE(sources, at, 1);
    else
        return;
    for (size_t i = 0; i < self->timelines.bound.count; i++) {
        struct named_timeline timeline = self->timelines.bound.at[i].second;
        if (timeline.kind == NAMED_TIMELINE_SOURCE && timeline.source == node)
            engine_seek_timeline(self, i);
    }
}

// timeline.rs:109-124
void engine_set_scroll_offset_full(struct engine *self, uint64_t scroller, double x, double y) {
    if (!(isfinite(x) && isfinite(y)))
        return;
    struct u64_f64_x2_pair *found = nullptr;
    EACH (s, self->timelines.scrolls) {
        if (s->first == scroller) {
            found = s;
            break;
        }
    }
    if (!found)
        PUSH(&self->timelines.scrolls, {scroller, {{x, y}}});
    else if (found->second.at[0] == x && found->second.at[1] == y)
        return;
    else
        found->second = (struct f64_x2){{x, y}};
    for (size_t i = 0; i < self->timelines.bound.count; i++) {
        struct named_timeline timeline = self->timelines.bound.at[i].second;
        if (timeline.kind == NAMED_TIMELINE_SCROLL && timeline.scroll.scroller == scroller)
            engine_seek_timeline(self, i);
    }
}

// timeline.rs:137-177
void engine_set_animation_timeline_full(struct engine *self, uint64_t node,
                                        struct named_timeline_f64_x2_pair_option binding) {
    struct u64_named_timeline_f64_x2_triple_list *bound = &self->timelines.bound;
    size_t at = bound->count;
    for (size_t i = 0; i < bound->count; i++) {
        if (bound->at[i].first == node) {
            at = i;
            break;
        }
    }
    bool found = at < bound->count;
    if (binding.some) {
        struct u64_named_timeline_f64_x2_triple entry = {node, binding.value.first, binding.value.second};
        if (found) {
            bound->at[at] = entry;
            engine_seek_timeline(self, at);
        } else {
            PUSH(bound, entry);
            engine_seek_timeline(self, bound->count - 1);
        }
    } else if (found) {
        REMOVE(bound, at, 1);
        // Back on the clock from where the timeline left it; from
        // an inactive one, from its start.
        // With the first-frame rule on, that resume waits for the
        // frame (LLP 1003.001 D3); a clock's join below decides for
        // its own.
        double now = engine_sample_time(self);
        struct f64_option pending = {self->start_on_frame, now};
        struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
        if (plays) {
            EACH (play, *plays) {
                if (play->animation.paused)
                    continue;
                struct f64_option held = TAKE(&play->hold);
                if (held.some) {
                    play->start = now - (isnan(held.value) ? 0.0 : held.value);
                    play->pending = pending;
                }
            }
        }
        // Binding took the node off the clock's list; a live play
        // goes back on it, waiting for the frame or not.
        engine_schedule_animations(self, node);
        // Onto a clock timeline: in its phase (LLP 1055.002).
        engine_join_clock_node(self, node);
    }
}

// timeline.rs:180-182
bool engine_timeline_bound(const struct engine *self, uint64_t node) {
    return timelines_is_bound(&self->timelines, node);
}

// timeline.rs:184-188
void engine_forget_timelines(struct engine *self, uint64_t node) {
    RETAIN(s, &self->timelines.sources, s->first != node);
    RETAIN(b, &self->timelines.bound, b->first != node);
    RETAIN(s, &self->timelines.scrolls, s->first != node);
}

// timeline.rs:191-193
void engine_seek_timelines(struct engine *self) {
    self->links->seek_timelines(self);
}

// timeline.rs:195-199
void engine_seek_timelines_full(struct engine *self) {
    for (size_t i = 0; i < self->timelines.bound.count; i++)
        engine_seek_timeline(self, i);
}

// timeline.rs:202-206
void engine_seek_bound(struct engine *self, uint64_t node) {
    for (size_t i = 0; i < self->timelines.bound.count; i++) {
        if (self->timelines.bound.at[i].first == node) {
            engine_seek_timeline(self, i);
            return;
        }
    }
}

// The step of a zero-length or inverted range: short of its start the animation is before its
// interval, and from the start on it is after.
static double timeline_step(double at, double a) {
    return at < a ? -1.0 : 1.0;
}

// timeline.rs:208-291
static void engine_seek_timeline(struct engine *self, size_t i) {
    struct u64_named_timeline_f64_x2_triple entry = self->timelines.bound.at[i];
    uint64_t node = entry.first;
    struct named_timeline timeline = entry.second;
    double a = entry.third.at[0], b = entry.third.at[1];
    // The source's presented translate on its axis, as progress through
    // the range; `None` for no timeline, NaN for an inactive one. A
    // source the engine has not heard of yet is no timeline until it is.
    struct f64_option progress = {};
    if (timeline.kind == NAMED_TIMELINE_SOURCE) {
        uint64_t source = timeline.source;
        struct u64_bool_pair *drag = nullptr;
        EACH (s, self->timelines.sources) {
            if (s->first == source) {
                drag = s;
                break;
            }
        }
        struct motion_property_value_option v = {};
        if (drag)
            v = engine_value(self, source, PROPERTY_PROPERTY_TRANSLATE);
        if (drag && v.some) {
            // Unclamped: outside the range the animation is before or
            // after its interval, and its fill decides, as on a CSS
            // scroll timeline.
            double at = drag->second ? v.value.x : v.value.y;
            if (a == b) {
                progress = (struct f64_option){true, timeline_step(at, a)};
            } else {
                double p = (at - a) / (b - a);
                progress = (struct f64_option){true, isfinite(p) ? p : 0.0};
            }
        }
    } else if (timeline.kind == NAMED_TIMELINE_SCROLL) {
        // Unclamped, as a drag's: the rubber band past either end moves
        // the consumer on, and its fill decides outside the range. A
        // zero-length or inverted range has no positive duration: short
        // of its start the animation is before its interval, and from
        // the start on after it, as Chrome 158 shows it.
        double at = 0.0;
        EACH (s, self->timelines.scrolls) {
            if (s->first == timeline.scroll.scroller) {
                at = s->second.at[timeline.scroll.x ? 0 : 1];
                break;
            }
        }
        progress = (struct f64_option){true, b > a ? (at - a) / (b - a) : timeline_step(at, a)};
    } else if (timeline.kind == NAMED_TIMELINE_INACTIVE) {
        progress = (struct f64_option){true, NAN};
    }
    struct animation_play_list *plays = u64_animation_play_list_map_get(self->animations, node);
    if (!plays)
        return;
    bool moved = false;
    EACH (play, *plays) {
        // The range spans the delay and the active interval together, as
        // Web Animations 2 converts an animation's times on a
        // progress-based timeline (Chrome agrees: the parity fixture's
        // `tl-delay`). An endless animation has no end to span and holds
        // its start, a declared deviation: CSS gives it no duration and
        // shows its end. An unresolved time stays unresolved.
        double end = animation_end_time(&play->animation);
        double local;
        if (progress.some && isnan(progress.value))
            local = progress.value;
        else if (progress.some && isfinite(end))
            local = progress.value * end;
        else if (progress.some)
            local = fmax(play->animation.delay, 0.0);
        else
            local = play->hold.some ? play->hold.value : 0.0;
        // The source owns its time: nothing waits for a frame.
        play->pending = (struct f64_option){};
        // A later switch to the clock needs the actual time, even during fill.
        struct f64_option previous = play->hold;
        play->hold = (struct f64_option){true, local};
        moved |= !previous.some
                 || (double_bits(previous.value) != double_bits(local)
                     && !phase_f64_pair_equal(animation_sample_time(&play->animation, previous.value),
                                              animation_sample_time(&play->animation, local)));
    }
    u64_set_remove(&self->animating, node);
    if (!moved)
        return;
    // A lowering host's executor seeks its own copy (the web's glue); only
    // what the engine samples is painted from here.
    uint32_t mask = 0;
    EACH (play, *plays) {
        mask |= keyframes_property_mask(&play->animation.keyframes);
    }
    EACH (property, animation_properties_in_mask(mask)) {
        if (!engine_lowered_for(self, node, *property))
            u64_property_property_pair_set_add(&self->dirty,
                                               (struct u64_property_property_pair){node, *property});
    }
}
