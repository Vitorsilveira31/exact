// engine/core-plan/src/state/list/placement.rs
#include "../../core-plan.h"

// A row's shift in an edit, and whether the row is on screen.
struct placement_shift {
    double by;
    bool visible;
};
LIST(placement_shift_list, struct placement_shift);

// The shift of a row that the index still holds: how far its top moved since it was remembered.
static bool placement_shift_of(const struct size_index *index, const struct slice_f64_bool_triple *row,
                               struct placement_shift *out) {
    struct size_option at = size_index_position(index, row->first);
    if (!at.some)
        return false;
    struct f64_option prefix = size_index_prefix(index, at.value);
    if (!prefix.some)
        return false;
    *out = (struct placement_shift){prefix.value - row->second, row->third};
    return true;
}

static double placement_clamp(double x, double low, double high) {
    if (x < low)
        return low;
    if (x > high)
        return high;
    return x;
}

// The one-shot window read of a follow reader: nothing observes it.
static void placement_ignore_read(void *context, struct window_read read) {
    (void)context;
    (void)read;
}

struct placement_follow_run {
    const struct follow_reader *reader;
    const struct plan *plan;
};

static bool placement_run_follow(void *context, struct core_eval_scope *scope, struct plan_value *out,
                                 struct trap *error) {
    const struct placement_follow_run *run = context;
    return core_eval_run(run->reader->body, run->plan, scope, out, error);
}

// placement.rs:71-77
struct placement_restored placement_restored_moved(double offset, double by) {
    return (struct placement_restored){offset, by, by};
}

// placement.rs:82-84
bool core_plan_placement_placement_counts(struct core_plan_placement_placement *self) {
    return self->inside;
}

// placement.rs:87-98
void core_plan_placement_placement_move_section(struct core_plan_placement_placement *self, double by) {
    if (fabs(by) > 1. / 64.) {
        self->moves = true;
        self->inside = true;
    }
    if (!self->shown.some)
        return;
    if (self->shown.value.at && is_shared(self->shown.value.at))
        self->shown.value = slice_f64_bool_triple_list_clone(self->shown.value);
    for (uint32_t i = 0; i < self->shown.value.count; i++) {
        struct slice_f64_bool_triple *row = &self->shown.value.at[i];
        if (self->section.some && slice_equal(row->first, self->section.value))
            row->second -= by;
    }
}

// placement.rs:100-113
struct core_plan_placement_placement core_plan_placement_placement_new(const struct lists_options *options) {
    struct policy policy = {options->start_end ? SCROLL_PLACEMENT_START_END : SCROLL_PLACEMENT_START_START,
                            options->follow_end};
    return (struct core_plan_placement_placement){.planner = planner_new(policy, PIXEL)};
}

// placement.rs:120-126
double core_plan_placement_placement_staged(struct core_plan_placement_placement *self) {
    return planner_staged(&self->planner) ? self->displacement : 0.;
}

// placement.rs:128-131
void core_plan_placement_placement_displace(struct core_plan_placement_placement *self, double by) {
    self->displacement = core_plan_placement_placement_staged(self) + by;
    planner_stage(&self->planner, self->displacement);
}

// placement.rs:133-139
double core_plan_placement_placement_unapplied(struct core_plan_placement_placement *self) {
    if (planner_follows(&self->planner))
        return 0.;
    return planner_unapplied(&self->planner) + core_plan_placement_placement_staged(self);
}

// placement.rs:141-150
void core_plan_placement_placement_reveal(struct core_plan_placement_placement *self, bool nearest) {
    self->shown = (struct slice_f64_bool_triple_list_option){};
    self->moves = false;
    self->other = 0.;
    self->inside = false;
    self->revealed = true;
    self->directed = true;
    self->goal = (struct slice_option){};
    self->gliding = false;
    self->nearest = EXACT_HOST_APPKIT && nearest;
}

// placement.rs:154-156
bool list_list_follow_anchor(struct list_list *self) {
    return self->options.follow_end && !planner_moving(&self->placement.planner);
}

// placement.rs:160-185
void list_list_remember_rows(struct list_list *self, const struct size_index *index, double at) {
    if (!PLACEMENT_PLACES || self->placement.shown.some || self->placement.revealed
        || !planner_host_offset(&self->placement.planner).some)
        return;
    if (!self->port.some)
        return;
    double port = self->port.value.first;
    struct size_f64_pair_option reading = list_list_read_section(self, index, at);
    self->placement.section =
        reading.some ? size_index_held_key(index, reading.value.first) : (struct slice_option){};
    struct size_range visible = size_index_band(index, at, at + port);
    struct size_range near = size_index_band(index, fmax(at - port, 0.), at + 2. * port);
    struct slice_f64_bool_triple_list rows = {};
    for (size_t i = near.start; i < near.end; i++) {
        struct f64_option height = size_index_height(index, i);
        if (!height.some || height.value == 0.)
            continue;
        struct f64_option prefix = size_index_prefix(index, i);
        struct slice_option key = size_index_held_key(index, i);
        if (!prefix.some || !key.some)
            continue;
        double top = prefix.value - core_plan_placement_placement_staged(&self->placement);
        PUSH(&rows, ((struct slice_f64_bool_triple){key.value, top, i >= visible.start && i < visible.end}));
    }
    bool paging = !self->start_armed && at <= 0. && size_index_max_offset(index, port) > 0.;
    self->placement.paging = (struct size_option){};
    if (paging && rows.count)
        self->placement.paging = size_index_position(index, rows.at[0].first);
    self->placement.shown = (struct slice_f64_bool_triple_list_option){true, rows};
}

// placement.rs:187-242
bool list_list_restore_edit(struct list_list *self, const struct size_index *index, double at, double port,
                            const struct anchor *anchor, struct size_option (*resolve)(void *context, size_t),
                            void *context, struct placement_restored *out, enum index_error *error) {
    if (!self->placement.shown.some) {
        struct f64_f64_pair restored = {};
        if (!size_index_restore_anchor(index, anchor, port, resolve, context, &restored, error))
            return false;
        *out = (struct placement_restored){restored.first, restored.second, restored.second};
        return true;
    }
    const struct slice_f64_bool_triple_list rows = self->placement.shown.value;
    struct placement_shift_list shifts = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        struct placement_shift shift = {};
        if (placement_shift_of(index, &rows.at[i], &shift))
            PUSH(&shifts, shift);
    }
    const struct slice_f64_bool_triple *section = nullptr;
    for (uint32_t i = 0; i < rows.count && !section; i++)
        if (self->placement.section.some && slice_equal(rows.at[i].first, self->placement.section.value))
            section = &rows.at[i];
    double staged = core_plan_placement_placement_staged(&self->placement);
    // `reachstart` brings rows in front of the reader's, or behind one that leads the list.
    bool paged = false;
    if (self->placement.paging.some) {
        uint32_t lead = rows.count < 2 ? rows.count : 2;
        for (uint32_t i = 0; i < lead && !paged; i++) {
            struct size_option pos = size_index_position(index, rows.at[i].first);
            paged = pos.some && pos.value > self->placement.paging.value + i;
        }
    }
    // A reader at the start stays there otherwise. The host decides for one who left.
    double common = 0.;
    struct placement_shift section_shift = {};
    if (at <= 0. && !paged) {
        common = staged;
    } else if (section && placement_shift_of(index, section, &section_shift)) {
        common = section_shift.by;
    } else {
        struct f64_list visible = {};
        for (uint32_t i = 0; i < shifts.count; i++)
            if (shifts.at[i].visible)
                PUSH(&visible, shifts.at[i].by);
        common = scroll_placement_visible_shift(visible);
    }
    bool moved = false;
    for (uint32_t i = 0; i < shifts.count; i++)
        moved = moved || fabs(shifts.at[i].by) > 1. / 64.;
    if (moved || shifts.count < rows.count)
        self->placement.moves = true;
    // A plain edit keeps the other shift of an unanswered mixed edit.
    for (uint32_t i = 0; i < shifts.count; i++) {
        double other = shifts.at[i].by - common;
        if (fabs(other) > 1. / 64.) {
            self->placement.other = other;
            break;
        }
    }
    double shift = common - staged;
    if (anchor->follows_end) {
        struct f64_f64_pair restored = {};
        if (!size_index_restore_anchor(index, anchor, port, resolve, context, &restored, error))
            return false;
        *out = (struct placement_restored){restored.first, restored.second, shift};
        return true;
    }
    double offset =
        placement_clamp(at + shift, -size_index_leading(index), size_index_max_offset(index, port));
    *out = placement_restored_moved(offset, shift);
    return true;
}

// placement.rs:244-247
struct f64_window_target_pair list_list_prepare_current(struct list_list *self,
                                                        const struct size_index *index) {
    double offset = fmax(self->offset + size_index_leading(index), 0.);
    return (struct f64_window_target_pair){offset, {.kind = WINDOW_TARGET_PREPARE, .prepare = {}}};
}

// placement.rs:251-263
struct f64_option list_list_deferred_offset(struct list_list *self) {
    if (!PLACEMENT_PLACES || self->placement.revealed)
        return (struct f64_option){};
    const struct planner *planner = &self->placement.planner;
    struct f64_option at = planner_host_offset(planner);
    if (!at.some)
        return (struct f64_option){};
    bool end = planner_from_end(planner)
               && (planner_gesture_epoch(planner).some || planner_pending(planner).some
                   || at.value != fmax(self->offset + size_index_leading(self->index), 0.));
    bool moves =
        core_plan_placement_placement_unapplied(&self->placement) != 0. || self->placement.other != 0.;
    if (end || moves)
        return at;
    return (struct f64_option){};
}

// placement.rs:268-289
bool list_list_deferred_bands(struct list_list *self, const struct size_index *index, double height,
                              struct size_range_x3 *out, enum index_error *error) {
    struct f64_option deferred = list_list_deferred_offset(self);
    if (!deferred.some) {
        *out = (struct size_range_x3){};
        return true;
    }
    double at = deferred.value;
    const struct planner *planner = &self->placement.planner;
    double shift = planner_carried(planner) + core_plan_placement_placement_staged(&self->placement);
    double travel = fmax(height, planner_published_viewport(planner));
    struct size_range shown = {};
    if (travel > height || (shift != 0. && planner_from_end(planner))) {
        if (!size_index_window_band(index, at + shift - size_index_leading(index), height,
                                    (struct f64_x2){.at = {travel, travel}}, &shown, error))
            return false;
    }
    struct size_range other = {};
    if (self->placement.other != 0.) {
        if (!size_index_host_band(index, at + shift + self->placement.other, height, &other, error))
            return false;
    }
    struct size_range first = {};
    if (!size_index_host_band(index, at, height, &first, error))
        return false;
    out->at[0] = first;
    out->at[1] = shown;
    out->at[2] = other;
    return true;
}

// placement.rs:293-321
bool list_list_read_follow(struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
                           struct trap *error) {
    struct follow_reader *reader = self->options.follow_reader;
    if (!reader)
        return true;
    struct size_set_option earlier = {};
    struct size_set *cells = scope->reads(scope->self);
    if (cells)
        earlier = (struct size_set_option){true, TAKE(cells)};
    struct plan_value value = {};
    struct placement_follow_run run = {reader, p};
    if (!template_window_inputs_plan_value_trap_result(&self->site->context, scope, placement_ignore_read,
                                                       nullptr, placement_run_follow, &run, &value, error))
        return false;
    struct bool_option follow = plan_value_as_bool(&value);
    if (!follow.some) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    cells = scope->reads(scope->self);
    if (earlier.some && cells) {
        struct size_set reads = REPLACE(cells, earlier.value);
        if (!size_set_equal(reads, reader->reads))
            self->options.follow_reader =
                BOX((struct follow_reader){core_eval_step_list_clone(reader->body), reads});
    }
    if (follow.value != self->options.follow_end) {
        self->options.follow_end = follow.value;
        if (PLACEMENT_PLACES) {
            struct f64_option gap = {};
            if (self->port.some)
                gap = (struct f64_option){true, size_index_max_offset(self->index, self->port.value.first)
                                                    - self->offset};
            planner_set_follow_end(&self->placement.planner, follow.value, gap);
        }
    }
    return true;
}
