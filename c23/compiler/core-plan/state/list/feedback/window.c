// engine/core-plan/src/state/list/feedback/window.rs
#include "../../../core-plan.h"

static struct list_index_window list_list_trim_window(struct list_index_window wider, size_t skip,
                                                      size_t take);
static size_t list_list_jump_slots(struct list_list *self);

static size_t size_min(size_t a, size_t b) {
    return a < b ? a : b;
}

static size_t clamp_size(size_t x, size_t low, size_t high) {
    return x < low ? low : x > high ? high : x;
}

static double clamp_f64(double x, double low, double high) {
    return x < low ? low : x > high ? high : x;
}

// The length of a run of rows; a run whose end is before its start has none.
static size_t window_len(struct size_range r) {
    return r.end > r.start ? r.end - r.start : 0;
}

static bool window_has(struct size_range r, size_t i) {
    return r.start <= i && i < r.end;
}

// The rows that a window mounts, in order.
static struct size_list window_rows(const struct list_index_window *w) {
    struct size_list rows = {};
    EACH (r, w->segments)
        for (size_t i = r->start; i < r->end; i++)
            PUSH(&rows, i);
    return rows;
}

static size_t window_count(const struct list_index_window *w) {
    size_t count = 0;
    EACH (r, w->segments)
        count += window_len(*r);
    return count;
}

// The window at this offset with the given lead on each side of the port.
static bool row_window_led(const struct list_list *self, const struct size_index *index, double height,
                           struct f64_x2 lead, struct list_index_window *out, enum index_error *error) {
    return size_index_window_led(index, self->offset, height, lead, (struct slice_option_x2){}, out, error);
}

// The lead that moves each side by the shift which keeps the two sides balanced at a resting edge.
static struct f64_x2 row_window_balance(double head, double tail, struct f64_x2 pair) {
    double shift = fmax(pair.at[0] - head, 0.) - fmax(pair.at[1] - tail, 0.);
    return (struct f64_x2){{pair.at[0] - shift, pair.at[1] + shift}};
}

// How many leading items of `a` from `a_from` equal the items of `b` from `b_from`, in order, up to `limit`.
static size_t matching_pairs(struct size_list a, size_t a_from, struct size_list b, size_t b_from,
                             size_t limit) {
    size_t n = 0;
    while (n < limit && a_from + n < a.count && b_from + n < b.count && a.at[a_from + n] == b.at[b_from + n])
        n++;
    return n;
}

// One run of a window: the skip cuts its start, the take keeps at most what is left. A run that is
// left empty is dropped.
static bool trim_segment(struct size_range *r, size_t *skip, size_t *take) {
    size_t cut = size_min(*skip, window_len(*r));
    *skip -= cut;
    r->start += cut;
    r->end = r->start + size_min(*take, window_len(*r));
    *take -= window_len(*r);
    return r->start < r->end;
}

// window.rs:6-148
bool list_list_row_window(struct list_list *self, const struct size_index *index, double height,
                          struct list_index_window *out, enum index_error *error) {
    double head = fmax(self->offset, 0.);
    double tail = fmax(size_index_total_height(index) - self->offset - height, 0.);
    struct f64_x2 compact = {{height * 0.25, height * 0.35}};
    struct f64_x2 lead = compact;
    if (!self->jump_buffer.some)
        lead = (struct f64_x2){{height * self->lead_mult.at[0], height * self->lead_mult.at[1]}};
    if (self->retain_rows) {
        struct f64_x2 held;
#if EXACT_HOST_APPKIT
        // AppKit trades only the clipped bottom padding.
        double clipped = fmin(self->offset + height + lead.at[1] - size_index_total_height(index),
                              size_index_trailing(index));
        held = (struct f64_x2){{lead.at[0] + clipped, lead.at[1]}};
#else
        // A tall row can keep several viewports of small steps quiet.
        // Keep the mounted overlap with the next ordinary refill.
        struct size_list rows = list_list_mounted_row_indices(self);
        if (!rows.count)
            return row_window_led(self, index, height, lead, out, error);
        size_t first = rows.at[0];
        size_t last = rows.count > 1 ? rows.at[rows.count - 1] : first;
        double above = self->offset - size_index_prefix(index, first).value;
        double below = size_index_prefix(index, last + 1).value - self->offset - height;
        if (above < 0. || below < 0.)
            return row_window_led(self, index, height, lead, out, error);
        struct f64_x2 up = row_window_balance(head, tail, (struct f64_x2){{height, height}});
        held = (struct f64_x2){
            {fmax(fmin(above, up.at[0]), lead.at[0]), fmax(fmin(below, up.at[1]), lead.at[1])}};
#endif
        if (held.at[0] > lead.at[0] || held.at[1] > lead.at[1]) {
            // Check whole positive rows so rounding or a measured gap
            // cannot turn retention into an extra mount.
            struct list_index_window candidate;
            if (!row_window_led(self, index, height, held, &candidate, error))
                return false;
            struct size_list mounted = list_list_mounted_row_indices(self);
            struct size_list kept = {};
            EACH (i, mounted)
                if (EXACT_HOST_APPKIT || window_has(candidate.overscan, *i))
                    PUSH(&kept, *i);
            if (size_list_equal(window_rows(&candidate), kept)) {
                *out = candidate;
                return true;
            }
        }
    }
    if (!self->jump_buffer.some) {
        struct size_f64_pair_option extension = list_list_opening_extension(self, index, height);
        if (extension.some) {
            struct list_index_window base;
            if (!row_window_led(self, index, height, lead, &base, error))
                return false;
            size_t limit = window_count(&base) + APPKIT_OPENING_ROWS;
            struct f64_x2 extended = lead;
            extended.at[extension.value.first] = extension.value.second;
            struct list_index_window wider;
            if (!row_window_led(self, index, height, extended, &wider, error))
                return false;
            size_t rows = window_count(&wider);
            if (rows > limit) {
                size_t skip = extension.value.first == 0 ? rows - limit : 0;
                *out = list_list_trim_window(wider, skip, limit);
                return true;
            }
            *out = wider;
            return true;
        }
        return row_window_led(self, index, height, lead, out, error);
    }
    struct jump_buffer jump = self->jump_buffer.value;
    if (jump.kind == JUMP_BUFFER_FIXED)
        return row_window_led(self, index, height, compact, out, error);
    // Try a jump threshold on each side when both extensions can fit a row.
    double side = height * JUMP_THRESHOLD;
    if (side - compact.at[1] >= self->options.estimate) {
        // A reveal can reuse the opening slots even in the middle of the list.
        double reach = jump.kind == JUMP_BUFFER_REVEAL || head == 0. || tail == 0.
                           ? height * (1. + APPKIT_OPENING_RESERVE) / 2.
                           : side;
        struct list_index_window wider;
        if (!row_window_led(self, index, height,
                            row_window_balance(head, tail, (struct f64_x2){{reach, reach}}), &wider, error))
            return false;
        size_t slots = list_list_jump_slots(self);
        size_t needed = window_count(&wider);
        if (jump.kind == JUMP_BUFFER_SHIFT_AT_EDGES && jump.shift_at_edges.retain
            && (head == 0. || tail == 0.) && needed > 0 && needed < slots) {
            // A jump can overlap rows already mounted on the return side.
            // Keep the adjacent ones within the ordinary three viewports.
            struct list_index_window full;
            if (!row_window_led(self, index, height,
                                row_window_balance(head, tail, (struct f64_x2){{height, height}}), &full,
                                error))
                return false;
            struct size_list rows = window_rows(&full);
            struct size_list old = list_list_mounted_row_indices(self);
            if (head != 0.) {
                REVERSE(&rows);
                REVERSE(&old);
            }
            size_t edge = head == 0. ? wider.overscan.end : wider.overscan.start;
            size_t from = 0;
            while (from < old.count && (head == 0. ? old.at[from] < edge : old.at[from] >= edge))
                from++;
            size_t spare = slots - needed;
            size_t extra = matching_pairs(rows, needed, old, from, spare);
            if (extra > 0) {
                size_t take = needed + extra;
                size_t skip = head == 0. ? 0 : window_count(&full) - take;
                *out = list_list_trim_window(full, skip, take);
                return true;
            }
        }
        if (needed <= slots) {
            *out = wider;
            return true;
        }
        // Crossing a partial row can put a jump one slot over budget.
        // Trim the outer rows evenly without cutting into the compact band.
        struct list_index_window base;
        if (!row_window_led(self, index, height, row_window_balance(head, tail, compact), &base, error))
            return false;
        size_t required = window_count(&base);
        if (required == 0 || required >= slots || base.overscan.start < wider.overscan.start
            || base.overscan.end > wider.overscan.end) {
            *out = base;
            return true;
        }
        // Count only positive rows. A measured gap spends no slots.
        size_t above = 0;
        EACH (r, wider.segments) {
            size_t end = size_min(r->end, base.overscan.start);
            above += end > r->start ? end - r->start : 0;
        }
        size_t spare = slots - required;
        size_t skip = clamp_size((needed - slots) / 2, above > spare ? above - spare : 0, above);
        *out = list_list_trim_window(wider, skip, slots);
        return true;
    }
    return row_window_led(self, index, height, row_window_balance(head, tail, compact), out, error);
}

// window.rs:150-161
static struct list_index_window list_list_trim_window(struct list_index_window wider, size_t skip,
                                                      size_t take) {
    RETAIN(run, &wider.segments, trim_segment(run, &skip, &take));
    if (!wider.segments.count)
        UNREACHABLE("a window with no rows has no overscan");
    wider.overscan =
        (struct size_range){wider.segments.at[0].start, wider.segments.at[wider.segments.count - 1].end};
    return wider;
}

// window.rs:166-175
static size_t list_list_jump_slots(struct list_list *self) {
    // A deferred placement can leave two bands separated by a spacer.
    // Only one band can lend its slots. A zero-height row leaves no
    // spacer, so its neighbors still count even when their indices skip.
    size_t bands = 0, band_len = 0, run = 0;
    for (size_t i = 0; i <= self->mounted->count; i++) {
        if (i < self->mounted->count && self->mounted->at[i].child.kind != CORE_PLAN_LIST_CHILD_SPACE) {
            run++;
            continue;
        }
        if (run) {
            bands++;
            band_len = run;
        }
        run = 0;
    }
    return bands == 1 ? band_len : 0;
}

// window.rs:178-183
// A gap between indices cannot extend the loaded scroll buffer.
struct size_size_pair_option list_list_contiguous_rows(struct list_list *self) {
    struct size_list rows = list_list_mounted_row_indices(self);
    if (!rows.count)
        return (struct size_size_pair_option){};
    size_t first = rows.at[0];
    size_t last = rows.count > 1 ? rows.at[rows.count - 1] : first;
    // The rows between the first and the last, which the middle of `rows` must hold in order.
    size_t middle = rows.count > 2 ? rows.count - 2 : 0;
    size_t expected = last > first + 1 ? last - first - 1 : 0;
    if (middle != expected)
        return (struct size_size_pair_option){};
    for (size_t k = 0; k < middle; k++)
        if (rows.at[1 + k] != first + 1 + k)
            return (struct size_size_pair_option){};
    return (struct size_size_pair_option){true, {first, last}};
}

// window.rs:187-205
// Whether mounted rows, and no spacer, fill the port at this scroll offset. The margin
// covers a host that aligns the row inside its own insets.
bool list_list_fills_port_at(struct list_list *self, const struct size_index *index, double offset) {
    if (!self->port.some)
        return true;
    double height = self->port.value.first;
    struct f64_x2 lead = {{height * 0.25, height * 0.25}};
    double at = offset - size_index_leading(index);
    struct size_range band;
    enum index_error error;
    if (!size_index_window_band(index, at, height, lead, &band, &error))
        return false;
    struct f64_x2_list unbuilt = list_list_unbuilt(self, index);
    EACH (pair, unbuilt) {
        bool shows = pair->at[0] < at + height + lead.at[1] && at - lead.at[0] < pair->at[1];
        if (shows)
            return false;
    }
    struct size_list rows = list_list_mounted_row_indices(self);
    size_t next = 0;
    for (size_t row = band.start; row < band.end; row++) {
        while (next < rows.count && rows.at[next] < row)
            next++;
        if (next < rows.count && rows.at[next] == row) {
            next++;
            continue;
        }
        struct f64_option h = size_index_height(index, row);
        if (!(h.some && h.value == 0.))
            return false;
    }
    return true;
}

// window.rs:207-214
struct size_list list_list_mounted_row_indices(struct list_list *self) {
    struct size_list rows = {};
    EACH (m, *self->mounted)
        if (m->child.kind == CORE_PLAN_LIST_CHILD_ROW)
            PUSH(&rows, m->child.row);
    return rows;
}

// window.rs:218-227
// A wider opening is not evidence of a fling. Only extend the normal
// window by the unspent distance from the original edge.
struct size_f64_pair_option list_list_opening_extension(struct list_list *self,
                                                        const struct size_index *index, double height) {
    if (!self->opening_reserve.some)
        return (struct size_f64_pair_option){};
    size_t side = self->opening_reserve.value;
    double travelled = side == 1 ? self->offset : size_index_total_height(index) - height - self->offset;
    double reach = fmin(2. * height, APPKIT_OPENING_TRAVEL) - fmax(travelled, 0.);
    if (!(reach > height * self->lead_mult.at[side]))
        return (struct size_f64_pair_option){};
    return (struct size_f64_pair_option){true, {side, reach}};
}

// window.rs:230-235
// Row coordinates can run into either padding band at a resting clip edge.
struct size_option list_list_opening_side(struct list_list *self, const struct size_index *index,
                                          double height) {
    if (self->offset <= 0.)
        return (struct size_option){true, 1};
    if (self->offset + height >= size_index_total_height(index))
        return (struct size_option){true, 0};
    return (struct size_option){};
}

// The loaded distance beyond the clip on one side, in points.
static double scroll_loaded(const struct size_index *index, size_t side, size_t first, size_t last,
                            double start, double end) {
    return side == 0 ? start - size_index_prefix(index, first).value
                     : size_index_prefix(index, last + 1).value - end;
}

// window.rs:237-383
void list_list_appkit_scroll_lead(struct list_list *self, const struct size_index *index,
                                  struct list_list *old, double step, bool reports) {
    double h = self->port.value.first;
    double total = size_index_total_height(index);
    if (self->offset >= total || self->offset + h <= 0.)
        return;
    // Match window_led's row bounds even when the clip enters the padding.
    // Room and loaded distances are in points, leads in viewports.
    double start = fmax(self->offset, 0.);
    double end = fmin(start + h, total);
    double room[2] = {start, total - end};
    struct size_size_pair_option contiguous = list_list_contiguous_rows(old);
    if (!contiguous.some)
        return;
    size_t first = contiguous.value.first;
    size_t last = contiguous.value.second;
    size_t ahead = step > 0. ? 1 : 0;
    size_t back = 1 - ahead;
    double *lead = self->lead_mult.at;
    double previous = old->lead_mult.at[ahead];
    double distance = fabs(step) / h;
    double remaining = room[ahead] / h;
    bool dense = self->options.estimate <= h * APPKIT_OPENING_RESERVE;
    double burst = fmin(3. * distance, 3.2);
    // Two accelerating movements can travel farther than twice the
    // reported step. Allow three steps within the ordinary fast lead.
    if (dense)
        lead[ahead] = fmax(lead[ahead], fmin(burst, 1.5));
    bool fast = fabs(step) > h;
    double shortfall = 2. * fabs(step) - h * lead[ahead];
    bool grow = fast || (dense && shortfall >= self->options.estimate);
    if ((grow && (old->lead_mult.at[0] >= 1.5 || old->lead_mult.at[1] >= 1.5)) || (dense && previous > 1.5)) {
        // Spread growth across two refills away from the edges. Leave
        // the last viewport to the normal refill to record the approach.
        double target = grow ? burst : fmin(previous, burst);
        double two = 2. * distance;
        if (dense && old->lead_mult.at[back] <= 1. && previous < fmax(two, (1.5 + target) / 2.)
            && remaining >= 1. + target)
            target = fmin(target, fmax(two, (previous + target) / 2.));
        lead[ahead] = fmax(lead[ahead], fmin(target, remaining - 1.));
        if (fast && !(dense && reports)) {
            double clipped = fmax(target - fmin(lead[ahead], remaining), 0.);
            lead[back] = clamp_f64(scroll_loaded(index, back, first, last, start, end) / h, 1., 1. + clipped);
            return;
        }
    }
    if (dense && reports) {
        // A scroll handler sees even small movements. Carry the far row
        // through a turn and grow gradually. Three movements can follow
        // a report at three quarters of final speed before a reply.
        double target = clamp_f64(4. * distance, 2., 3.2);
        // Two more steps can arrive before the first refill catches up.
        double reserve = fmin(fmax(previous + fmin(distance, 0.25), 2. * fmin(distance, 1.)), target);
        lead[ahead] = fmax(fmax(lead[ahead], previous - distance), reserve);
        double behind = scroll_loaded(index, back, first, last, start, end) / h;
        // A report already in flight can land after a reversal. Keep
        // two steps of mounted rows for the return within the same budget.
        if (!fast)
            lead[ahead] = fmin(lead[ahead], 4.2 - fmin(behind, 2. * distance));
        // Spend clipped space on mounted rows. An edit can move the
        // anchor before another report, so also bound the saved pair.
        double limit = 4.2 - fmin(lead[ahead], remaining);
        lead[back] = fmin(fmax(behind, 1.), limit);
        // A partial front row already extends the buffer. Count its
        // overhang when a refill is needed, so the rear row can leave
        // in the same update. Keep at least two viewports for a turn.
        if (lead[ahead] == 2. && remaining >= 2. && behind > 2. && distance <= 0.5
            && scroll_loaded(index, ahead, first, last, start, end) < 2. * h) {
            double edge = ahead == 0 ? start - 2. * h : end + 2. * h;
            struct size_option row;
            enum index_error error;
            if (size_index_row_at(index, edge, &row, &error) && row.some) {
                double left = size_index_prefix(index, row.value).value;
                double extra = ahead == 0    ? edge - left
                               : left < edge ? size_index_prefix(index, row.value + 1).value - edge
                                             : 0.;
                lead[back] = fmin(lead[back], limit - fmin(extra / h, 0.125));
            }
        }
        lead[ahead] = fmin(lead[ahead], 4.2 - lead[back]);
        self->retain_rows =
            size_index_trailing(index) > 0. && lead[1] <= 1. && start + h * (1. + lead[1]) > total;
        return;
    }
    // Spend the clipped part of the buffer on rows already mounted
    // across the clip. A slowing approach can still reach the edge.
    if (lead[0] * h > room[0] || lead[1] * h > room[1]) {
        size_t side = lead[1] * h > room[1] ? 1 : 0;
        size_t other = 1 - side;
        if (lead[other] * h < room[other]) {
            double travel = dense && previous >= 1.5 && side == ahead ? 3. * fabs(step) : 0.;
            double clipped = fmin(fmax(travel, lead[side] * h) - room[side], h);
            double extra = scroll_loaded(index, other, first, last, start, end) - lead[other] * h;
            lead[other] += clamp_f64(extra, 0., clipped) / h;
        }
        return;
    }
    // AppKit can turn around inside the quiet interval. A small report
    // away from a mounted edge can hide an entire clip movement.
    double incoming = fmin(old->lead_mult.at[back], 1.5);
    bool at_edge[2] = {first == 0, last + 1 == size_index_len(index)};
    if (incoming <= lead[ahead] || !at_edge[back] || first == last)
        return;
    double span = size_index_prefix(index, last + 1).value - size_index_prefix(index, first).value;
    lead[ahead] = fmax(lead[ahead], fmin(incoming, span / h - 2.));
    if (room[back] - fabs(step) > h) {
        if (dense) {
            double far = (span - room[back] - h) / h;
            lead[ahead] = fmax(lead[ahead], fmin(far, 3.2));
        }
    } else if (room[back] <= h * incoming && room[back] + h * (1. + incoming) <= span) {
        // A second turn still fits inside the measured span.
        lead[back] = incoming;
    }
}

// window.rs:385-423
bool list_list_feedback(struct list_list *self, double height, struct f64_f64_pair before,
                        struct size_range_x4 bands, bool handles_start, bool handles_end,
                        struct window_feedback *out, struct core_fault *error) {
    const struct size_index *index = self->index;
    bool measured = size_index_bands_measured(index, bands) && list_list_sections_measured(self);
    // Preparation can rearm a consumed edge even when it cannot fire one.
    struct event_kind_option edge = {};
    if (handles_start || handles_end || !self->start_armed || !self->edge_armed) {
        struct f64_x2 band_lead = margin_resolve(self->options.margin, height);
        struct size_range rows;
        enum index_error band_error;
        if (!size_index_window_band(index, self->offset, height, band_lead, &rows, &band_error)) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        bool start = rows.start == 0 && rows.end > 0;
        bool end = rows.start < rows.end && rows.end == size_index_len(index);
        self->start_armed |= measured && !start;
        self->edge_armed |= measured && !end;
        if (handles_start && start && self->start_armed) {
            self->start_armed = false;
            edge = (struct event_kind_option){true, EVENT_KIND_REACHSTART};
        } else if (handles_end && end && self->edge_armed) {
            self->edge_armed = false;
            edge = (struct event_kind_option){true, EVENT_KIND_REACHEND};
        }
    }
    // Trading top padding for bottom padding can keep the total
    // height unchanged while moving every row.
    double leading = size_index_leading(index);
    double extent = size_index_scroll_extent(index);
    *out = (struct window_feedback){
        .offset = fmax(self->offset + leading, 0.0),
        .maximum = size_index_max_offset(index, height) + leading,
        .measured = measured && leading == before.first && extent == before.second,
        .edge = edge,
    };
    return true;
}
