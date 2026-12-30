// layout/grid/src/tracks.rs
#include "layout-grid.h"

const __int128 ONE_FR = (__int128)8796093022208ull;

// `as i64` of a float: truncated, saturated at both ends, and 0 for NaN.
static int64_t f32_to_i64(float x) {
    if (x >= 0x1p63f)
        return INT64_MAX;
    if (x <= -0x1p63f)
        return INT64_MIN;
    if (!(x > -0x1p63f))
        return 0;
    return (int64_t)x;
}

// `as i128` of a float: truncated, saturated at both ends, and 0 for NaN.
static __int128 f32_to_i128(float x) {
    const __int128 largest = (__int128)(~(unsigned __int128)0 >> 1);
    if (x >= 0x1p127f)
        return largest;
    if (x <= -0x1p127f)
        return -largest - 1;
    if (!(x > -0x1p127f))
        return 0;
    return (__int128)x;
}

// tracks.rs:11-13
// A definite grid accumulates its flex factors in track order. The fixed
// weight scale is a power of two, so it can be kept across this conversion.
__int128 tracks_add_fr_weight(__int128 sum, __int128 weight) {
    return f32_to_i128((float)sum + (float)weight);
}

// tracks.rs:17-19
// Whether a flexible track's `base` size is more than its share of `space`, as Chromium finds
// it: at an exact tie the binary32 products decide.
bool tracks_exceeds_fr_share(int64_t base, __int128 weight, int64_t space, __int128 sum) {
    return (float)base * (float)sum > (float)space * (float)weight;
}

// tracks.rs:27-36
// The fraction and the carried sub-unit share have binary32 precision.
// A frozen minimum spends the carry only if the share reaches its base.
struct layout_unit fr_remainder_expand(struct fr_remainder *self, int64_t space, __int128 sum,
                                       __int128 weight, struct layout_unit base) {
    float fraction = (float)space / ((float)sum / (float)ONE_FR);
    // Separate statements keep the product from being fused with the sum.
    float pending = fraction * ((float)weight / (float)ONE_FR);
    pending += self->value;
    int64_t raw = f32_to_i64(pending + FLT_EPSILON);
    if (raw < (int64_t)layout_unit_raw(base))
        return base;
    self->value = pending - (float)raw;
    return tracks_unit(raw);
}

// tracks.rs:39-56
int64_t tracks_share(int64_t total, __int128 weight, __int128 denominator) {
    if (total <= INT32_MAX && denominator <= INT64_MAX && weight <= INT64_MAX) {
        struct layout_unit len = layout_unit_from_raw((int32_t)total);
        return layout_unit_raw(
            layout_unit_mul_div(len, (int64_t)weight, (int64_t)denominator, ROUNDING_FLOOR).first);
    }
    return (int64_t)((__int128)total * weight / denominator);
}

// tracks.rs:58-60
struct layout_unit tracks_unit(int64_t raw) {
    return layout_sum_saturate_to_unit(layout_sum_from_raw(raw));
}

// tracks.rs:72-108
bool tracks_breadth(const struct grid_track_size *track, struct layout_unit_option basis,
                    const struct calc_table *calc, struct tracks_breadth *out, enum unit_diagnostic *error) {
    switch (track->kind) {
    case GRID_TRACK_SIZE_AUTO:
    case GRID_TRACK_SIZE_MIN_MAX:
        *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
        return true;
    case GRID_TRACK_SIZE_MIN_CONTENT:
        *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_MIN_CONTENT};
        return true;
    case GRID_TRACK_SIZE_MAX_CONTENT:
        *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_MAX_CONTENT};
        return true;
    case GRID_TRACK_SIZE_FR: {
        float f = track->fr;
        if (isnan(f)) {
            *error = UNIT_DIAGNOSTIC_NAN_INPUT;
            return false;
        }
        if (isinf(f)) {
            *error = UNIT_DIAGNOSTIC_SATURATED;
            return false;
        }
        float factor = 0.f;
        if (f > 0.f)
            factor = f < 1.f / 1048576.f ? 1.f / 1048576.f : f > 1048576.f ? 1048576.f : f;
        *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_FLEX,
                                       .flex = (uint64_t)((double)factor * (double)ONE_FR)};
        return true;
    }
    case GRID_TRACK_SIZE_FIT_CONTENT: {
        struct layout_unit_option length = {};
        if (!resolve_length(track->fit_content, basis, calc, &length, error))
            return false;
        if (!length.some) {
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
        } else {
            struct layout_unit size = MAX_OF(layout_unit_compare, length.value, LAYOUT_UNIT_ZERO);
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_FIT, .fit = size};
        }
        return true;
    }
    case GRID_TRACK_SIZE_LENGTH: {
        struct layout_unit_option length = {};
        if (!resolve_length(track->length, basis, calc, &length, error))
            return false;
        if (!length.some) {
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
        } else {
            struct layout_unit size = MAX_OF(layout_unit_compare, length.value, LAYOUT_UNIT_ZERO);
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_FIXED, .fixed = size};
        }
        return true;
    }
    case GRID_TRACK_SIZE_MIN_LENGTH: {
        struct layout_unit_option_x2 lengths = {};
        struct layout_unit_option_x2 bases = {.at = {basis, basis}};
        if (!resolve_lengths_2(track->min_length, bases, calc, &lengths, error))
            return false;
        if (lengths.at[0].some && lengths.at[1].some) {
            struct layout_unit low = MIN_OF(layout_unit_compare, lengths.at[0].value, lengths.at[1].value);
            struct layout_unit size = MAX_OF(layout_unit_compare, low, LAYOUT_UNIT_ZERO);
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_FIXED, .fixed = size};
        } else {
            *out = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
        }
        return true;
    }
    }
    UNREACHABLE("grid track size kind");
}

// Whether one length of a track reads the percentage basis.
static bool track_length_reads_basis(const struct grid_track_size *track, const struct calc_table *calc) {
    switch (track->kind) {
    case GRID_TRACK_SIZE_LENGTH:
        return length_value_reads_basis(track->length, calc);
    case GRID_TRACK_SIZE_FIT_CONTENT:
        return length_value_reads_basis(track->fit_content, calc);
    case GRID_TRACK_SIZE_MIN_LENGTH:
        for (size_t i = 0; i < 2; i++)
            if (length_value_reads_basis(track->min_length.at[i], calc))
                return true;
        return false;
    default:
        return false;
    }
}

// tracks.rs:110-123
bool tracks_track_reads_basis(const struct grid_track_size *track, const struct calc_table *calc) {
    if (track->kind == GRID_TRACK_SIZE_MIN_MAX)
        return track_length_reads_basis(&track->min_max->first, calc)
               || track_length_reads_basis(&track->min_max->second, calc);
    return track_length_reads_basis(track, calc);
}

// The raw size of one side of a track when it is fixed, and 0 otherwise.
static bool counting_fixed(const struct grid_track_size *track, struct layout_unit_option basis,
                           const struct calc_table *calc, int64_t *out, enum unit_diagnostic *error) {
    struct tracks_breadth breadth = {};
    if (!tracks_breadth(track, basis, calc, &breadth, error))
        return false;
    *out = breadth.kind == TRACKS_BREADTH_FIXED ? layout_unit_raw(breadth.fixed) : 0;
    return true;
}

// tracks.rs:125-140
bool tracks_counting_breadth(const struct grid_track_size *track, struct layout_unit_option basis,
                             const struct calc_table *calc, int64_t *out, enum unit_diagnostic *error) {
    if (track->kind != GRID_TRACK_SIZE_MIN_MAX)
        return counting_fixed(track, basis, calc, out, error);
    int64_t first = 0, second = 0;
    if (!counting_fixed(&track->min_max->first, basis, calc, &first, error))
        return false;
    if (!counting_fixed(&track->min_max->second, basis, calc, &second, error))
        return false;
    *out = first > second ? first : second;
    return true;
}

// tracks.rs:156-167
struct tracks_track tracks_track_simple(struct tracks_breadth min, struct tracks_breadth max) {
    return (struct tracks_track){.min = min,
                                 .max = max,
                                 .base = LAYOUT_UNIT_ZERO,
                                 .limit = {},
                                 .start = 0,
                                 .collapsed = false,
                                 .fr_frozen = false,
                                 .growing_limit_group = 0};
}

// tracks.rs:169-226
bool tracks_track_new(int64_t index, struct size_grid_track_size_ref_pair explicit,
                      struct grid_track_size_list implicit, struct layout_unit_option basis,
                      const struct calc_table *calc, struct tracks_track_bool_pair *out,
                      enum unit_diagnostic *error) {
    const struct grid_track_size *value = explicit.second;
    struct grid_track_size automatic = {.kind = GRID_TRACK_SIZE_AUTO};
    if (!value && implicit.count) {
        int64_t position = index < 0 ? index : index - (int64_t)explicit.first;
        int64_t slot = position % (int64_t)implicit.count;
        if (slot < 0)
            slot += (int64_t)implicit.count;
        value = &implicit.at[slot];
    }
    if (!value)
        value = &automatic;
    struct tracks_breadth min = {}, max = {};
    if (value->kind == GRID_TRACK_SIZE_MIN_MAX) {
        if (!tracks_breadth(&value->min_max->first, basis, calc, &min, error))
            return false;
        if (!tracks_breadth(&value->min_max->second, basis, calc, &max, error))
            return false;
    } else {
        if (!tracks_breadth(value, basis, calc, &min, error))
            return false;
        max = min;
    }
    if (min.kind == TRACKS_BREADTH_FLEX || min.kind == TRACKS_BREADTH_FIT)
        min = (struct tracks_breadth){.kind = TRACKS_BREADTH_AUTO};
    struct layout_unit base = min.kind == TRACKS_BREADTH_FIXED ? min.fixed : LAYOUT_UNIT_ZERO;
    struct layout_unit_option limit = {};
    if (max.kind == TRACKS_BREADTH_FIXED)
        limit = (struct layout_unit_option){true, MAX_OF(layout_unit_compare, max.fixed, base)};
    struct tracks_track made = {.min = min,
                                .max = max,
                                .base = base,
                                .limit = limit,
                                .start = 0,
                                .collapsed = false,
                                .fr_frozen = false,
                                .growing_limit_group = 0};
    *out = (struct tracks_track_bool_pair){
        .first = made,
        .second = !basis.some && tracks_track_reads_basis(value, calc),
    };
    return true;
}

// tracks.rs:228-240
struct tracks_track tracks_track_collapsed(void) {
    struct tracks_breadth zero = {.kind = TRACKS_BREADTH_FIXED, .fixed = LAYOUT_UNIT_ZERO};
    return (struct tracks_track){.min = zero,
                                 .max = zero,
                                 .base = LAYOUT_UNIT_ZERO,
                                 .limit = {true, LAYOUT_UNIT_ZERO},
                                 .start = 0,
                                 .collapsed = true,
                                 .fr_frozen = false,
                                 .growing_limit_group = 0};
}

// tracks.rs:243-246
// Fix the used size of a table's column or row.
void tracks_track_set_size(struct tracks_track *self, struct layout_unit size) {
    self->base = size;
    self->limit = (struct layout_unit_option){true, size};
}

// tracks.rs:248-254
__int128 tracks_track_weight(const struct tracks_track *self) {
    if (self->max.kind == TRACKS_BREADTH_FLEX)
        return (__int128)self->max.flex;
    return 0;
}

// tracks.rs:256-258
struct layout_unit tracks_track_limit(const struct tracks_track *self) {
    struct layout_unit limit = self->limit.some ? self->limit.value : self->base;
    return MAX_OF(layout_unit_compare, limit, self->base);
}

// tracks.rs:285-299
struct i64_option intrinsic_stage_single_track_limit(enum intrinsic_stage self,
                                                     const struct tracks_track *track,
                                                     struct layout_unit target, bool flexible) {
    if (intrinsic_stage_grows_base(self) || !intrinsic_stage_affected(self, track, flexible, false))
        return (struct i64_option){};
    struct layout_unit cap = track->max.kind == TRACKS_BREADTH_FIT ? track->max.fit : LAYOUT_UNIT_MAX;
    struct layout_unit limit =
        MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, target, cap), tracks_track_limit(track));
    return (struct i64_option){true, layout_unit_raw(limit)};
}

// tracks.rs:303-307
// Direct single-track update for the stages that grow the base.
void intrinsic_stage_apply_single_track_base(enum intrinsic_stage self, struct tracks_track *track,
                                             struct layout_unit target, bool flexible) {
    if (intrinsic_stage_affected(self, track, flexible, false))
        track->base = MAX_OF(layout_unit_compare, track->base, target);
}

// tracks.rs:309-317
struct intrinsic_stage_option intrinsic_stage_next(enum intrinsic_stage self) {
    switch (self) {
    case INTRINSIC_STAGE_MINIMUM:
        return (struct intrinsic_stage_option){true, INTRINSIC_STAGE_MIN_CONTENT};
    case INTRINSIC_STAGE_MIN_CONTENT:
        return (struct intrinsic_stage_option){true, INTRINSIC_STAGE_MAX_CONTENT};
    case INTRINSIC_STAGE_MAX_CONTENT:
        return (struct intrinsic_stage_option){true, INTRINSIC_STAGE_MIN_LIMIT};
    case INTRINSIC_STAGE_MIN_LIMIT:
        return (struct intrinsic_stage_option){true, INTRINSIC_STAGE_MAX_LIMIT};
    case INTRINSIC_STAGE_MAX_LIMIT:
        return (struct intrinsic_stage_option){};
    }
    UNREACHABLE("intrinsic stage");
}

// tracks.rs:319-321
bool intrinsic_stage_grows_base(enum intrinsic_stage self) {
    return self != INTRINSIC_STAGE_MIN_LIMIT && self != INTRINSIC_STAGE_MAX_LIMIT;
}

// tracks.rs:323-341
bool intrinsic_stage_affected(enum intrinsic_stage self, const struct tracks_track *t, bool flexible,
                              bool spanning) {
    if (flexible && t->max.kind != TRACKS_BREADTH_FLEX)
        return false;
    enum tracks_breadth_kind min = t->min.kind, max = t->max.kind;
    switch (self) {
    case INTRINSIC_STAGE_MINIMUM:
        return min == TRACKS_BREADTH_AUTO
               || (spanning && (min == TRACKS_BREADTH_MIN_CONTENT || min == TRACKS_BREADTH_MAX_CONTENT));
    case INTRINSIC_STAGE_MIN_CONTENT:
        return min == TRACKS_BREADTH_MIN_CONTENT || min == TRACKS_BREADTH_MAX_CONTENT;
    case INTRINSIC_STAGE_MAX_CONTENT:
        return min == TRACKS_BREADTH_MAX_CONTENT;
    case INTRINSIC_STAGE_MIN_LIMIT:
        return !flexible
               && (max == TRACKS_BREADTH_MIN_CONTENT
                   || (spanning
                       && (max == TRACKS_BREADTH_AUTO || max == TRACKS_BREADTH_MAX_CONTENT
                           || max == TRACKS_BREADTH_FIT)));
    case INTRINSIC_STAGE_MAX_LIMIT:
        return !flexible
               && (max == TRACKS_BREADTH_AUTO || max == TRACKS_BREADTH_MAX_CONTENT
                   || max == TRACKS_BREADTH_FIT);
    }
    UNREACHABLE("intrinsic stage");
}
