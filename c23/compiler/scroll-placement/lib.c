// engine/scroll-placement/src/lib.rs
#include "scroll-placement.h"

enum : uint16_t { F_LIVE = 1 };
enum : uint16_t { F_TOUCHED = 2 };
enum : uint16_t { F_OPENED = 4 };
enum : uint16_t { F_PINNED = 8 };
enum : uint16_t { F_END_WANTED = 16 };
enum : uint16_t { F_RETIRED = 32 };
enum : uint16_t { F_STAGED = 64 };
enum : uint16_t { F_END_MEASURED = 128 };
enum : uint16_t { F_HAS_POS = 256 };
enum : uint16_t { F_HAS_RUN = 512 };
enum : uint16_t { F_PENDING_END = 1024 };
enum : uint16_t { F_PENDING_DELTA = 2048 };

static void planner_hold_rows(struct planner *self);

// Compare shifts in layout units: `s * 64 + 0.5.copysign(s)`, truncated to an i64 that saturates.
static double shift_layout_units(double s) {
    double units = s * 64. + copysign(0.5, s);
    int64_t whole;
    if (isnan(units))
        whole = 0;
    else if (units >= 9223372036854775808.0)
        whole = INT64_MAX;
    else if (units < -9223372036854775808.0)
        whole = INT64_MIN;
    else
        whole = (int64_t)units;
    return (double)whole / 64.;
}

// lib.rs:19-37
double scroll_placement_visible_shift(struct f64_list shifts) {
    bool has_first = false;
    double first = 0., candidate = 0.;
    int64_t balance = 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i < shifts.count; i++) {
        double shift = shift_layout_units(shifts.at[i]);
        if (!has_first) {
            first = shift;
            has_first = true;
        }
        if (balance == 0)
            candidate = shift;
        balance += shift == candidate ? 1 : -1;
        count++;
    }
    if (balance > 0) {
        uint32_t same = 0;
        for (uint32_t i = 0; i < shifts.count; i++)
            same += shift_layout_units(shifts.at[i]) == candidate;
        if (same > count / 2)
            return candidate;
    }
    return first;
}

// lib.rs:143-148
bool ack_supersedes_end(struct ack self, struct scroll_placement_request_option pending) {
    return self.cancelled && pending.some && pending.value.payload.kind != SCROLL_PLACEMENT_PAYLOAD_DELTA
           && pending.value.sequence == self.sequence && pending.value.input_epoch == self.epoch;
}

// lib.rs:152-162
struct ack ack_restore_scene_total(struct ack self, struct scroll_placement_request_option pending) {
    bool current = pending.some && pending.value.sequence == self.sequence && !self.cancelled;
    if (!current)
        return self;
    const struct scroll_placement_payload *payload = &pending.value.payload;
    if (payload->kind == SCROLL_PLACEMENT_PAYLOAD_FOLLOW || payload->kind == SCROLL_PLACEMENT_PAYLOAD_DELTA) {
        uint32_t run =
            payload->kind == SCROLL_PLACEMENT_PAYLOAD_FOLLOW ? payload->follow.run : payload->delta.run;
        double total =
            payload->kind == SCROLL_PLACEMENT_PAYLOAD_FOLLOW ? payload->follow.total : payload->delta.total;
        if (self.run == run && self.applied == (double)(float)total)
            self.applied = total;
    }
    return self;
}

// lib.rs:199-201
bool planner_has(const struct planner *self, uint16_t bit) {
    return self->flags & bit;
}

// lib.rs:203-205
void planner_set(struct planner *self, uint16_t bit, bool on) {
    self->flags = (uint16_t)((self->flags & (uint16_t)~bit) | (on ? bit : 0));
}

// lib.rs:207-213
struct planner planner_new(struct policy policy, double pixel) {
    return (struct planner){.pixel = pixel, .policy = policy};
}

// lib.rs:216-218
double planner_published_viewport(const struct planner *self) {
    return self->geom.at[1];
}

// lib.rs:222-224
bool planner_moving(const struct planner *self) {
    return planner_has(self, F_LIVE);
}

// lib.rs:228-233
void planner_set_follow_end(struct planner *self, bool enabled, struct f64_option gap) {
    self->policy.follow_end = enabled;
    bool pinned = enabled && gap.some && gap.value <= self->pixel + 1e-6;
    planner_set(self, F_PINNED, pinned);
    planner_set(self, F_END_WANTED, planner_has(self, F_END_WANTED) && pinned);
}

// lib.rs:236-238
void planner_set_pixel(struct planner *self, double pixel) {
    self->pixel = pixel;
}

// lib.rs:241-259
struct scroll_placement_request_option planner_pending(const struct planner *self) {
    struct scroll_placement_payload payload;
    switch (self->flags & (F_PENDING_END | F_PENDING_DELTA)) {
    case F_PENDING_END:
        if (planner_has(self, F_HAS_RUN))
            payload = (struct scroll_placement_payload){.kind = SCROLL_PLACEMENT_PAYLOAD_FOLLOW,
                                                        .follow = {self->seq.third, self->run.at[0]}};
        else
            payload = (struct scroll_placement_payload){.kind = SCROLL_PLACEMENT_PAYLOAD_END};
        break;
    case F_PENDING_DELTA:
        payload = (struct scroll_placement_payload){.kind = SCROLL_PLACEMENT_PAYLOAD_DELTA,
                                                    .delta = {self->seq.third, self->run.at[0]}};
        break;
    default:
        return (struct scroll_placement_request_option){};
    }
    return (struct scroll_placement_request_option){true, {self->seq.first, self->epochs.second, payload}};
}

// lib.rs:266-268
struct u32_option planner_gesture_epoch(const struct planner *self) {
    if (planner_has(self, F_LIVE | F_TOUCHED))
        return (struct u32_option){true, self->epochs.first};
    return (struct u32_option){};
}

// lib.rs:272-276
bool planner_accepts(const struct planner *self, struct ack ack) {
    return !planner_has(self, F_RETIRED)
           && ((ack.sequence == 0 && ack.epoch >= self->epochs.first)
               || (self->seq.second < ack.sequence && ack.sequence <= self->seq.first));
}

// lib.rs:279-284
bool planner_from_end(const struct planner *self) {
    return !planner_has(self, F_RETIRED)
           && (planner_has(self, F_PINNED | F_END_WANTED)
               || (self->policy.start == SCROLL_PLACEMENT_START_END
                   && (!planner_has(self, F_OPENED) || planner_has(self, F_PENDING_END))));
}

// lib.rs:287-293
double planner_unapplied(const struct planner *self) {
    return planner_follows(self) ? 0. : planner_carried(self);
}

// lib.rs:296-299
double planner_carried(const struct planner *self) {
    double total = self->run.at[0], applied = self->run.at[1];
    return planner_has(self, F_HAS_RUN) ? total - applied : 0.;
}

// lib.rs:303-306
bool planner_follows(const struct planner *self) {
    return !planner_has(self, F_LIVE)
           && (planner_has(self, F_PENDING_END)
               || (!planner_has(self, F_PENDING_DELTA) && planner_from_end(self)));
}

// The host cancels an end from before this gesture, but keeps the rows.
// lib.rs:309-314
static void planner_hold_rows(struct planner *self) {
    uint16_t both = F_PENDING_END | F_HAS_RUN;
    if ((self->flags & both) == both)
        self->flags = (uint16_t)((self->flags & (uint16_t)~F_PENDING_END) | F_PENDING_DELTA | F_END_WANTED);
}

// lib.rs:317-319
struct f64_option planner_host_offset(const struct planner *self) {
    if (planner_has(self, F_HAS_POS))
        return (struct f64_option){true, self->pos.at[0]};
    return (struct f64_option){};
}

// lib.rs:329-335
void planner_stage(struct planner *self, double displacement) {
    bool staged = displacement != 0. && planner_has(self, F_OPENED) && !planner_has(self, F_RETIRED);
    planner_set(self, F_STAGED, staged);
    if (!staged && !planner_has(self, F_PENDING_DELTA | F_PENDING_END) && planner_unapplied(self) == 0.)
        self->flags = (uint16_t)(self->flags & (uint16_t)~F_HAS_RUN);
}

// lib.rs:338-340
bool planner_staged(const struct planner *self) {
    return planner_has(self, F_STAGED);
}

// lib.rs:349-394
struct scroll_placement_request_option planner_turn_with_vote(struct planner *self,
                                                              struct scroll_placement_turn turn, bool vote) {
    self->flags = (uint16_t)(self->flags & (uint16_t)~F_STAGED);
    if (planner_has(self, F_RETIRED))
        return (struct scroll_placement_request_option){};
    struct scroll_placement_geometry g = turn.geometry;
    struct f64_x4 next = {{g.extent, g.viewport, g.insets.at[0], g.insets.at[1]}};
    bool moved = self->geom_count != g.count;
    for (uint32_t i = 0; i < 4; i++)
        moved |= self->geom.at[i] != next.at[i];
    self->geom_count = g.count;
    self->geom = next;
    planner_set(self, F_END_MEASURED, g.end_measured);
    if (turn.reveal) {
        self->flags =
            (uint16_t)((self->flags | F_OPENED)
                       & (uint16_t)~(F_PINNED | F_PENDING_END | F_PENDING_DELTA | F_HAS_RUN | F_END_WANTED));
        return (struct scroll_placement_request_option){};
    }
    // A measured page that fits, even an empty one, needs no report to pin the end.
    if (self->policy.follow_end && g.end_measured && g.extent <= g.viewport + self->pixel)
        self->flags |= F_PINNED;
    if (!planner_has(self, F_OPENED)) {
        bool end = self->policy.start == SCROLL_PLACEMENT_START_END;
        if (g.count == 0 || (end && !g.end_measured))
            return (struct scroll_placement_request_option){};
        self->flags |= F_OPENED | (uint16_t)((self->policy.follow_end && end) ? F_PINNED : 0);
        planner_set(self, F_END_WANTED, end || planner_has(self, F_PINNED));
        return planner_publish_end(self, false);
    }
    if (planner_from_end(self)) {
        bool carries = turn.displacement != 0.;
        if (moved || carries)
            self->flags |= F_END_WANTED;
        // Keep the end as an intention until lift. If the reader leaves it, the rows under the
        // finger still need their displacement.
        if (!planner_moving(self)) {
            if (carries && planner_measured_end_wanted(self))
                planner_displace(self, turn.displacement);
            return planner_publish_end(self, false);
        }
    }
    if (turn.displacement == 0. && !vote)
        return (struct scroll_placement_request_option){};
    planner_displace(self, turn.displacement);
    return planner_issue(self, F_PENDING_DELTA);
}

// lib.rs:396-403
void planner_displace(struct planner *self, double by) {
    if (!planner_has(self, F_HAS_RUN)) {
        uint32_t next = self->seq.third + 1;
        self->seq.third = next > 1 ? next : 1;
        self->run = (struct f64_x2){{0., 0.}};
        self->flags |= F_HAS_RUN;
    }
    self->run.at[0] += by;
}

// lib.rs:406-447
struct scroll_placement_request_option planner_report(struct planner *self, struct report report) {
    if (planner_has(self, F_RETIRED))
        return (struct scroll_placement_request_option){};
    // Within a physical pixel of the end, allowing for its rounding in points.
    bool near = report.maximum - report.offset <= self->pixel + 1e-6;
    bool had_pos = planner_has(self, F_HAS_POS);
    struct f64_x2 prev = self->pos;
    self->pos = (struct f64_x2){{report.offset, report.maximum}};
    self->flags |= F_HAS_POS;
    self->epochs.first = self->epochs.first > report.epoch ? self->epochs.first : report.epoch;
    // An epoch notice has its own matching rest. A range update between them says nothing about
    // the lifetime of the gesture.
    bool live = report.live || planner_has(self, F_TOUCHED);
    planner_set(self, F_LIVE, live);
    planner_set(self, F_TOUCHED, planner_has(self, F_TOUCHED) && live);
    if (live || report.origin == ORIGIN_USER)
        planner_hold_rows(self);
    switch (report.origin) {
    case ORIGIN_USER:
        // A reader who moved away from the end leaves it; one whose rows grew under a still finger
        // keeps it.
        if (near || !had_pos || fabs(report.offset - prev.at[0]) > 1e-6)
            planner_set(self, F_PINNED, self->policy.follow_end && near);
        break;
    case ORIGIN_DIRECTED:
        planner_set(self, F_PINNED, self->policy.follow_end && near);
        break;
    case ORIGIN_LAYOUT:
        if (had_pos && prev.at[1] != report.maximum && planner_has(self, F_PINNED))
            self->flags |= F_END_WANTED;
        break;
    case ORIGIN_PLACEMENT:
        break;
    }
    if (!planner_has(self, F_PINNED) && (report.origin == ORIGIN_USER || report.origin == ORIGIN_DIRECTED)) {
        // The reader left the end: an initial or deferred end request lapses.
        if (planner_has(self, F_PENDING_END))
            self->flags = (uint16_t)(self->flags & (uint16_t)~F_HAS_RUN);
        self->flags = (uint16_t)(self->flags & (uint16_t)~(F_END_WANTED | F_PENDING_END));
    }
    return planner_publish_end(self, false);
}

// Record a host's answer. Only the outstanding sequence retires; a late answer still records what
// the host applied for its run, and one older than an answer already recorded changes nothing.
// Sequence 0 reports the input epoch: a newer one begins a gesture, the same one ends it.
// lib.rs:454-504
struct scroll_placement_request_option planner_acknowledge(struct planner *self, struct ack ack) {
    if (!planner_accepts(self, ack))
        return (struct scroll_placement_request_option){};
    if (ack.sequence == 0) {
        bool live = ack.epoch > self->epochs.first;
        planner_set(self, F_LIVE, live);
        planner_set(self, F_TOUCHED, live);
        self->epochs.first = ack.epoch;
        if (live) {
            planner_hold_rows(self);
            // A host can skip every report before a list's first drag.
            if (!planner_has(self, F_HAS_POS)) {
                self->pos = (struct f64_x2){{ack.offset, ack.offset}};
                self->flags |= F_HAS_POS;
            }
        }
        return planner_publish_end(self, false);
    }
    self->epochs.first = self->epochs.first > ack.epoch ? self->epochs.first : ack.epoch;
    self->seq.second = ack.sequence;
    struct scroll_placement_request_option pending = planner_pending(self);
    bool revealed = ack_supersedes_end(ack, pending);
    if (!ack.cancelled || revealed) {
        // The answer observed where the reader now is.
        if (!planner_has(self, F_HAS_POS)) {
            self->pos.at[1] = ack.offset;
            self->flags |= F_HAS_POS;
        }
        self->pos.at[0] = ack.offset;
    }
    if (planner_has(self, F_HAS_RUN) && self->seq.third == ack.run)
        self->run.at[1] = ack.applied;
    if (!pending.some || pending.value.sequence != ack.sequence)
        return (struct scroll_placement_request_option){};
    const struct scroll_placement_payload *payload = &pending.value.payload;
    self->flags = (uint16_t)(self->flags & (uint16_t)~(F_PENDING_END | F_PENDING_DELTA));
    if (payload->kind == SCROLL_PLACEMENT_PAYLOAD_DELTA) {
        bool applied = ack.run == payload->delta.run && ack.applied == payload->delta.total;
        if (ack.cancelled || (applied && !planner_staged(self)))
            self->flags = (uint16_t)(self->flags & (uint16_t)~(F_HAS_RUN | F_STAGED));
    } else if (revealed) {
        self->flags = (uint16_t)(self->flags & (uint16_t)~(F_PINNED | F_END_WANTED | F_HAS_RUN));
    } else if (ack.cancelled && planner_has(self, F_PINNED)) {
        self->flags |= F_END_WANTED;
        return planner_publish_end(self, false);
    } else if (!planner_staged(self)) {
        self->flags = (uint16_t)(self->flags & (uint16_t)~F_HAS_RUN);
    }
    return (struct scroll_placement_request_option){};
}

// lib.rs:512-515
bool planner_measured_end_wanted(const struct planner *self) {
    uint16_t need = F_END_WANTED | F_END_MEASURED;
    return (self->flags & need) == need;
}

// A host resolving a reveal can take the measured end early and defer it locally.
// lib.rs:518-524
struct scroll_placement_request_option planner_publish_end(struct planner *self, bool allow_live) {
    if ((planner_has(self, F_LIVE) && !allow_live) || !planner_measured_end_wanted(self))
        return (struct scroll_placement_request_option){};
    self->flags = (uint16_t)(self->flags & (uint16_t)~F_END_WANTED);
    return planner_issue(self, F_PENDING_END);
}

// lib.rs:526-531
struct scroll_placement_request_option planner_issue(struct planner *self, uint16_t kind) {
    self->seq.first += 1;
    self->epochs.second = self->epochs.first;
    self->flags = (uint16_t)((self->flags & (uint16_t)~(F_PENDING_END | F_PENDING_DELTA)) | kind);
    return planner_pending(self);
}
