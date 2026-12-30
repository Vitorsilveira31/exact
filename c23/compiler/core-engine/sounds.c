// engine/core-engine/src/sounds.rs
#include "core-engine.h"

static void voices_check_waiting(struct voices *self, double now, struct core_engine_sounds_op_list *ops);

// A clip that waits for its start, with the order `check_waiting` visits it in.
struct sounds_waiting {
    double at;
    uint64_t id;
};
LIST(sounds_waiting_list, struct sounds_waiting);

// A change that `setSounds` and `stopSounds` make to each voice of the group.
struct sounds_set {
    double now;
    bool stop;
    struct slice_option group;
    struct f64_option gain, rate, pan;
    // The `ramp` argument, when given.
    struct f64_option ramp;
    struct core_engine_sounds_op_list *ops;
};

static struct core_engine_sounds_op sounds_end(uint64_t id, double at) {
    return (struct core_engine_sounds_op){CORE_ENGINE_SOUNDS_OP_END, .end = {id, at}};
}

static struct core_engine_sounds_op sounds_dropped(struct slice reason) {
    return (struct core_engine_sounds_op){CORE_ENGINE_SOUNDS_OP_DROPPED, .dropped = reason};
}

static double sounds_clamp(double n, double low, double high) {
    return n < low ? low : n > high ? high : n;
}

static bool sounds_shown(struct u64_list shown, uint64_t page) {
    for (uint32_t i = 0; i < shown.count; i++)
        if (shown.at[i] == page)
            return true;
    return false;
}

// Whether a voice belongs to `group`; an empty group has no voices.
static bool sounds_same_group(const struct voice *w, struct slice group) {
    return group.length && slice_equal(w->group, group);
}

// `args.get(i).and_then(Value::as_number)`
static struct f64_option sounds_number(struct plan_value_list args, uint32_t i) {
    return i < args.count ? plan_value_as_number(&args.at[i]) : (struct f64_option){};
}

// `args.get(i).and_then(Value::as_number).map(|n| n.clamp(low, high))`
static struct f64_option sounds_number_in(struct plan_value_list args, uint32_t i, double low, double high) {
    struct f64_option n = sounds_number(args, i);
    if (n.some)
        n.value = sounds_clamp(n.value, low, high);
    return n;
}

// `args.get(i).and_then(Value::as_str)`
static struct slice_option sounds_text(struct plan_value_list args, uint32_t i) {
    return i < args.count ? plan_value_as_str(&args.at[i]) : (struct slice_option){};
}

static int sounds_waiting_order(const void *a, const void *b) {
    const struct sounds_waiting *x = a, *y = b;
    if (x->at != y->at)
        return x->at < y->at ? -1 : 1;
    return (x->id > y->id) - (x->id < y->id);
}

static struct core_route_routes_ref_plan_value_ref_pair_option sounds_route(struct state_session *session) {
    return state_session_route(session);
}

static struct stack_presentation_option sounds_presentation(void *context, uint64_t visit) {
    return state_session_presentation_request(context, visit);
}

static bool sounds_is_command(void *context, struct slice name) {
    (void)context;
    return slice_list_has(SOUND_COMMANDS, name);
}

// A loop whose page is no longer shown ends; returns whether the voice stays.
static bool voice_keeps_page(struct voice *v, double now, struct u64_list shown,
                             struct core_engine_sounds_op_list *ops) {
    bool stays = !v->page.some || sounds_shown(shown, v->page.value);
    if (!stays)
        PUSH(ops, sounds_end(v->id, now));
    return stays;
}

// A voice of `setSounds` or `stopSounds`: returns whether it is kept.
static bool voice_change(struct voice *v, struct sounds_set *set) {
    if (set->group.some && !slice_equal(set->group.value, v->group))
        return true;
    uint64_t id = v->id;
    if (set->stop) {
        PUSH(set->ops, sounds_end(id, set->now));
        return false;
    }
    double ramp = v->start > set->now ? 0. : fmax(set->ramp.some ? set->ramp.value : 20., 0.);
    if (set->rate.some) {
        double t = fmax(set->now, v->start);
        struct f64_f64_pair position = voice_position(v, t);
        v->left = position.first;
        v->from = position.second;
        v->anchor = t;
        v->rate = set->rate.value;
        v->ramp = ramp;
    }
    struct core_engine_sounds_op change = {
        CORE_ENGINE_SOUNDS_OP_SET,
        .set = {id, set->gain, set->rate, set->pan, ramp},
    };
    PUSH(set->ops, change);
    return true;
}

// A voice of the group that a new clip at `at` cuts: one that started before `at` ends there, and
// one that starts at `at` is dropped. Returns whether the voice stays.
static bool voice_cut_by(struct voice *w, struct slice group, double at,
                         struct core_engine_sounds_op_list *ops) {
    if (sounds_same_group(w, group) && w->start <= at && at < w->cut) {
        w->cut = at;
        PUSH(ops, sounds_end(w->id, at));
        return w->start < at;
    }
    return true;
}

// Voices of other groups that are sounding at `t`.
static uint32_t voices_sounding_other(struct voices *self, struct slice group, double t) {
    uint32_t count = 0;
    EACH (w, self->voices)
        if (!sounds_same_group(w, group) && voice_active(w, t))
            count++;
    return count;
}

// sounds.rs:53-63
struct f64_f64_pair voice_position(const struct voice *self, double t) {
    double elapsed = t - self->anchor;
    // The area under the rate curve is elapsed file time, including a partial glide.
    double linear = fmin(elapsed, self->ramp);
    double rate =
        self->ramp > 0. ? self->from + (self->rate - self->from) * (linear / self->ramp) : self->rate;
    double used = linear * (rate + self->from) / 2. + (elapsed - linear) * self->rate;
    return (struct f64_f64_pair){self->left - used, rate};
}

// sounds.rs:65-67
bool voice_active(const struct voice *self, double t) {
    return self->start <= t && t < self->cut && voice_position(self, t).first > 0.;
}

// sounds.rs:74-93
struct core_engine_sounds_op_list core_engine_core_engine_take_sounds(struct core_engine_core_engine *self,
                                                                      struct voices *voices) {
    struct core_engine_sounds_op_list ops = {};
    if (!self->session.some)
        return ops;
    struct state_session *session = &self->session.value;
    double now = state_session_now(session);
    bool has_page = false;
    EACH (v, voices->voices)
        has_page |= v->page.some;
    if (has_page) {
        struct core_route_routes_ref_plan_value_ref_pair_option route = sounds_route(session);
        if (route.some) {
            struct u64_list shown = core_route_routes_shown_visits(route.value.first, route.value.second,
                                                                   sounds_presentation, session);
            voices_leave(voices, now, shown, &ops);
        }
    }
    struct slice_plan_value_list_pair_list commands =
        state_session_drain_matching_commands(session, sounds_is_command, nullptr);
    EACH (command, commands) {
        struct u64_option page = {};
        struct core_route_routes_ref_plan_value_ref_pair_option route = sounds_route(session);
        if (route.some)
            page = core_route_routes_top_visit(route.value.first, route.value.second);
        voices_apply(voices, self->plan, now, page, command->first, command->second, &ops);
    }
    return ops;
}

// sounds.rs:106-114
void voices_leave(struct voices *self, double now, struct u64_list shown,
                  struct core_engine_sounds_op_list *ops) {
    RETAIN(v, &self->voices, voice_keeps_page(v, now, shown, ops));
}

// sounds.rs:117-141
static void voices_check_waiting(struct voices *self, double now, struct core_engine_sounds_op_list *ops) {
    // Slowing a clip can fill a slot previously free at a scheduled start.
    if (self->voices.count <= 32)
        return;
    struct sounds_waiting_list waiting = {};
    EACH (v, self->voices)
        if (v->start > now) {
            struct sounds_waiting entry = {v->start, v->id};
            PUSH(&waiting, entry);
        }
    SORT(&waiting, sounds_waiting_order);
    EACH (w, waiting) {
        uint32_t crowd = 0;
        EACH (v, self->voices)
            if ((v->start < w->at || v->id < w->id) && voice_active(v, w->at))
                crowd++;
        if (crowd >= 32) {
            uint64_t id = w->id;
            RETAIN(v, &self->voices, v->id != id);
            PUSH(ops, sounds_end(id, now));
            PUSH(ops, sounds_dropped(TEXT("32 voices sounding")));
        }
    }
}

// sounds.rs:144-286
void voices_apply(struct voices *self, const struct plan *plan, double now, struct u64_option page,
                  struct slice name, struct plan_value_list args, struct core_engine_sounds_op_list *ops) {
    if (slice_is(name, "playSounds") && args.count == 1 && args.at[0].kind == PLAN_VALUE_LIST) {
        EACH (hit, args.at[0].list)
            if (hit->kind == PLAN_VALUE_RECORD)
                voices_apply(self, plan, now, page, TEXT("playSound"), hit->record, ops);
        return;
    }
    for (uint32_t i = 0; i < args.count; i++)
        if (args.at[i].kind == PLAN_VALUE_NUMBER && !isfinite(args.at[i].number)) {
            PUSH(ops, sounds_dropped(TEXT("Nonfinite sound parameter")));
            return;
        }
    bool play = slice_is(name, "playSound");
    struct slice_option group = sounds_text(args, play ? 3 : 0);
    struct f64_option gain = sounds_number_in(args, play ? 2 : 1, 0., 1.);
    struct f64_option rate = sounds_number_in(args, play ? 4 : 2, 0.25, 4.);
    struct f64_option pan = sounds_number_in(args, play ? 5 : 3, -1., 1.);
    RETAIN(v, &self->voices, v->start > now || voice_active(v, now));
    if (!play) {
        struct sounds_set set = {
            .now = now,
            .stop = slice_is(name, "stopSounds"),
            .group = group,
            .gain = gain,
            .rate = rate,
            .pan = pan,
            .ramp = sounds_number(args, 4),
            .ops = ops,
        };
        RETAIN(v, &self->voices, voice_change(v, &set));
        if (rate.some)
            voices_check_waiting(self, now, ops);
        return;
    }
    struct slice src = sounds_text(args, 0).value;
    const struct sounds_row *file = nullptr;
    EACH (row, plan->sounds)
        if (slice_equal(plan_str(plan, row->src), src)) {
            file = row;
            break;
        }
    if (!file) {
        PUSH(ops, sounds_dropped(TEXT("Undeclared sound")));
        return;
    }
    struct f64_option start = sounds_number(args, 1);
    double at = fmax(start.some ? start.value : now, now);
    struct slice group_name = group.value;
    uint32_t waiting = 0;
    EACH (w, self->voices)
        if (w->start > now)
            waiting++;
    if (at > now && waiting >= 256) {
        PUSH(ops, sounds_dropped(TEXT("256 voices waiting")));
        return;
    }
    double cut = INFINITY;
    EACH (w, self->voices)
        if (sounds_same_group(w, group_name) && w->start > at)
            cut = fmin(cut, w->start);
    bool looped = args.count > 6 && args.at[6].kind == PLAN_VALUE_BOOL && args.at[6].bool_;
    uint64_t id = self->next + 1;
    double rate_value = rate.some ? rate.value : 1.;
    struct voice v = {
        .id = id,
        .group = group_name,
        .start = at,
        .cut = cut,
        .anchor = at,
        // A loop never runs out, so it keeps its place until it is ended.
        .left = looped ? INFINITY : 1000. * (double)file->frames / (double)file->rate,
        .from = rate_value,
        .rate = rate_value,
        .ramp = 0.,
        .page = looped ? page : (struct u64_option){},
    };
    // Check every start the new clip spans before committing any group cuts.
    for (uint32_t i = 0; i <= self->voices.count; i++) {
        double t = i ? self->voices.at[i - 1].start : at;
        if (voice_active(&v, t) && voices_sounding_other(self, group_name, t) >= 32) {
            PUSH(ops, sounds_dropped(TEXT("32 voices sounding")));
            return;
        }
    }
    RETAIN(w, &self->voices, voice_cut_by(w, group_name, at, ops));
    self->next = id;
    struct core_engine_sounds_op play_op = {
        CORE_ENGINE_SOUNDS_OP_PLAY,
        .play =
            {
                .id = id,
                .src = src,
                .at = at,
                .gain = gain.some ? gain.value : 1.,
                .rate = rate_value,
                .pan = pan.some ? pan.value : 0.,
                .looped = looped,
            },
    };
    PUSH(ops, play_op);
    if (isfinite(cut))
        PUSH(ops, sounds_end(id, cut));
    PUSH(&self->voices, v);
}
