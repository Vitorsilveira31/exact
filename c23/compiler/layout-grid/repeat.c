// layout/grid/src/repeat.rs
#include "layout-grid.h"
#include "../style/style.h"

static struct layout_refusal repeat_invalid_length(enum unit_diagnostic diagnostic) {
    return (struct layout_refusal){.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = diagnostic};
}

// `x * 64` saturated to the range of `int64_t`.
static int64_t repeat_saturating_mul_64(int64_t x) {
    if (x > INT64_MAX / 64)
        return INT64_MAX;
    if (x < INT64_MIN / 64)
        return INT64_MIN;
    return x * 64;
}

static const struct grid_track_size *repeat_fixed_track(struct grid_track_size_list fixed, size_t index) {
    return index < fixed.count ? &fixed.at[index] : nullptr;
}

// repeat.rs:36-95
bool repeat_plan_step(struct repeat_plan *self, const struct style_box_style *style, size_t axis,
                      const struct box_geometry *geometry, const struct calc_table *calc, bool *out,
                      struct layout_refusal *error) {
    const struct grid_auto_repeat_option *auto_repeat = &style->grid_container.auto_repeat.at[axis];
    if (!auto_repeat->some) {
        *out = true;
        return true;
    }
    const struct grid_auto_repeat *repeat = &auto_repeat->value;
    struct grid_track_size_list fixed = axis == 0 ? style->grid.columns : style->grid.rows;
    if (repeat->at > fixed.count || repeat->tracks.count == 0) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNSUPPORTED_SPACE};
        return false;
    }
    if (fixed.count > MAX_GRID_TRACKS) {
        *error = placement_track_limit();
        return false;
    }
    size_t room = MAX_GRID_TRACKS - fixed.count;
    if (repeat->tracks.count > room) {
        *error = placement_track_limit();
        return false;
    }

    struct layout_unit min = geometry->repeat_limits.at[axis].at[0];
    struct layout_unit max = geometry->repeat_limits.at[axis].at[1];
    struct layout_unit_option ceiling = geometry->basis.at[axis];
    if (!ceiling.some)
        ceiling = (struct layout_unit_option){layout_unit_compare(max, LAYOUT_UNIT_MAX) != 0, max};
    struct layout_unit_option limit = ceiling;
    if (!limit.some)
        limit = (struct layout_unit_option){layout_unit_compare(min, LAYOUT_UNIT_ZERO) != 0, min};
    // A maximum is no basis for a percentage. Chromium takes a minimum as one for tracks, where
    // Firefox has none, and neither takes it for gaps (CSS Align 3 §8.3).
    struct layout_unit_option basis = {true,
                                       geometry->basis.at[axis].some ? geometry->basis.at[axis].value : min};
    struct layout_unit gap_unit;
    enum unit_diagnostic diagnostic;
    if (!layout_grid_geometry_used_gap(style->gap.at[axis], geometry->basis.at[axis], calc, &gap_unit,
                                       &diagnostic)) {
        *error = repeat_invalid_length(diagnostic);
        return false;
    }
    int64_t gap = layout_unit_raw(gap_unit);
    if (!limit.some) {
        self->expanded = repeat->tracks.count;
        *out = true;
        return true;
    }

    const struct grid_track_size *track = repeat_fixed_track(fixed, self->index);
    if (track) {
        int64_t pixels;
        if (!tracks_counting_breadth(track, basis, calc, &pixels, &diagnostic)) {
            *error = repeat_invalid_length(diagnostic);
            return false;
        }
        self->explicit_size += pixels + gap;
    } else if (self->index - fixed.count < repeat->tracks.count) {
        int64_t pixels;
        if (!tracks_counting_breadth(&repeat->tracks.at[self->index - fixed.count], basis, calc, &pixels,
                                     &diagnostic)) {
            *error = repeat_invalid_length(diagnostic);
            return false;
        }
        self->repeat_size += (pixels > 64 ? pixels : 64) + gap;
    } else {
        int64_t spare = layout_unit_raw(limit.value) + gap - self->explicit_size;
        int64_t repetitions;
        if (ceiling.some) {
            repetitions = spare / self->repeat_size;
        } else {
            // Chromium counts copies in units of 1/64, and rounds a smaller remainder off.
            int64_t copies = repeat_saturating_mul_64(spare) / self->repeat_size;
            repetitions = (copies + 63) / 64;
        }
        // Copies past the limit are left out (CSS Grid 2 §5.4).
        size_t most = room / repeat->tracks.count;
        int64_t at_least_one = repetitions > 1 ? repetitions : 1;
        size_t count = (size_t)at_least_one;
        if (count > most)
            count = most;
        self->expanded = count * repeat->tracks.count;
        *out = true;
        return true;
    }
    self->index++;
    *out = false;
    return true;
}

// repeat.rs:97-99
size_t repeat_plan_count(const struct repeat_plan *self, size_t fixed) {
    return fixed + self->expanded;
}

// repeat.rs:101-104
struct i64_range_option repeat_plan_fit_range(const struct repeat_plan *self,
                                              const struct grid_auto_repeat *repeat) {
    if (!repeat || !repeat->fit)
        return (struct i64_range_option){};
    return (struct i64_range_option){
        true,
        {(int64_t)repeat->at, (int64_t)(repeat->at + self->expanded)},
    };
}

// repeat.rs:106-122
const struct grid_track_size *repeat_plan_track(const struct repeat_plan *self, int64_t index,
                                                struct grid_track_size_list fixed,
                                                const struct grid_auto_repeat *repeat) {
    if (index < 0)
        return nullptr;
    size_t at = (size_t)index;
    if (repeat && at >= repeat->at) {
        size_t repeated = at - repeat->at;
        if (repeated < self->expanded)
            return &repeat->tracks.at[repeated % repeat->tracks.count];
        return repeat_fixed_track(fixed, at - self->expanded);
    }
    return repeat_fixed_track(fixed, at);
}
