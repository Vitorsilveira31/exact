// layout/grid/src/sizing.rs
#include "layout-grid.h"

enum : uint8_t { FLAG_MIN_AUTO = 1 };
enum : uint8_t { FLAG_MIN_MIN_CONTENT = 2 };
enum : uint8_t { FLAG_MIN_MAX_CONTENT = 4 };
enum : uint8_t { FLAG_MAX_MIN_CONTENT = 8 };
enum : uint8_t { FLAG_MAX_AUTO_FIT_MAX = 16 };

static bool axis_sizing_stage_has_work(const struct axis_sizing *self, enum intrinsic_stage stage);
static int64_t track_fit_gap_sum(const struct track_fit *self);
static void track_fit_maximize(struct track_fit *self, struct tracks_track_list *tracks);
static void track_fit_intrinsic_flex(struct track_fit *self, struct tracks_track_list *tracks);
static void track_fit_apply_keyword_limits(struct track_fit *self, bool stretch);

// sizing.rs:821-839
static bool axis_sizing_stage_has_work(const struct axis_sizing *self, enum intrinsic_stage stage) {
    bool flexible = self->group_key.first;
    size_t span_len = self->group_key.second;
    bool may_span = span_len > 1 || flexible;
    uint8_t f = self->track_flags;
    switch (stage) {
    case INTRINSIC_STAGE_MINIMUM:
        return (f & FLAG_MIN_AUTO) != 0
               || (may_span && (f & (FLAG_MIN_MIN_CONTENT | FLAG_MIN_MAX_CONTENT)) != 0);
    case INTRINSIC_STAGE_MIN_CONTENT:
        return (f & (FLAG_MIN_MIN_CONTENT | FLAG_MIN_MAX_CONTENT)) != 0;
    case INTRINSIC_STAGE_MAX_CONTENT:
        return (f & FLAG_MIN_MAX_CONTENT) != 0;
    case INTRINSIC_STAGE_MIN_LIMIT:
        return !flexible
               && ((f & FLAG_MAX_MIN_CONTENT) != 0 || (span_len > 1 && (f & FLAG_MAX_AUTO_FIT_MAX) != 0));
    case INTRINSIC_STAGE_MAX_LIMIT:
        return !flexible && (f & FLAG_MAX_AUTO_FIT_MAX) != 0;
    }
    UNREACHABLE("intrinsic stage");
}

// sizing.rs:841-852
void axis_sizing_advance_to_active_stage(struct axis_sizing *self) {
    while (!axis_sizing_stage_has_work(self, self->intrinsic_stage)) {
        struct intrinsic_stage_option next = intrinsic_stage_next(self->intrinsic_stage);
        if (next.some) {
            self->intrinsic_stage = next.value;
        } else {
            self->phase = SIZING_PHASE_BEGIN_GROUP;
            return;
        }
    }
    self->group_index = 0;
    self->phase = SIZING_PHASE_INTRINSIC;
}

// sizing.rs:854-861
void axis_sizing_next_intrinsic_stage(struct axis_sizing *self) {
    struct intrinsic_stage_option next = intrinsic_stage_next(self->intrinsic_stage);
    if (next.some) {
        self->intrinsic_stage = next.value;
        axis_sizing_advance_to_active_stage(self);
    } else {
        self->phase = SIZING_PHASE_BEGIN_GROUP;
    }
}

// sizing.rs:865-880
struct track_fit track_fit_new(struct layout_unit gap, struct layout_unit_option basis,
                               struct layout_unit_x2 arg2, enum content_align align) {
    return (struct track_fit){
        .gap = gap,
        .basis = basis,
        .min = arg2.at[0],
        .max = arg2.at[1],
        .align = align,
        .fraction = fraction_new(0, ONE_FR),
    };
}

// sizing.rs:882-884
static int64_t track_fit_gap_sum(const struct track_fit *self) {
    size_t gaps = self->active_count > 0 ? self->active_count - 1 : 0;
    return (int64_t)layout_unit_raw(self->gap) * (int64_t)gaps;
}

// sizing.rs:886-888
int64_t track_fit_total(const struct track_fit *self) {
    return layout_sum_raw(self->base_sum) + track_fit_gap_sum(self);
}

// sizing.rs:890-901
bool track_fit_step(struct track_fit *self, struct tracks_track_list *tracks) {
    switch (self->phase) {
    case FIT_PHASE_SUMMARIZE:
        track_fit_summarize(self, tracks);
        break;
    case FIT_PHASE_MAXIMIZE:
        track_fit_maximize(self, tracks);
        break;
    case FIT_PHASE_FLEX:
        track_fit_flex(self, tracks);
        break;
    case FIT_PHASE_INTRINSIC_FLEX:
        track_fit_intrinsic_flex(self, tracks);
        break;
    case FIT_PHASE_EXPAND:
        track_fit_expand(self, tracks);
        break;
    case FIT_PHASE_ALIGN:
        if (self->index == tracks->count)
            return true;
        track_fit_position(self, tracks);
        break;
    }
    return false;
}

// sizing.rs:903-929
void track_fit_summarize(struct track_fit *self, struct tracks_track_list *tracks) {
    if (self->index < tracks->count) {
        struct tracks_track *t = &tracks->at[self->index];
        if (!self->basis.some && !self->min_content)
            t->base = tracks_track_limit(t);
        if (!t->collapsed)
            self->active_count++;
        if (self->active_count == 0)
            self->leading_collapsed++;
        self->base_sum = layout_sum_add_unit(self->base_sum, t->base);
        if (layout_unit_compare(tracks_track_limit(t), t->base) > 0)
            self->growth_count++;
        if (t->max.kind == TRACKS_BREADTH_AUTO)
            self->auto_count++;
        __int128 weight = tracks_track_weight(t);
        if (weight > 0) {
            // Only the full sizing pass collects intrinsic flex contributions.
            self->flexible |= self->basis.some;
            __int128 denominator = weight > ONE_FR ? weight : ONE_FR;
            fraction_include(&self->fraction, fraction_new(layout_unit_raw(t->base), denominator));
        }
        self->index++;
        return;
    }
    int64_t space = 0;
    if (self->basis.some) {
        space = (int64_t)layout_unit_raw(self->basis.value) - track_fit_total(self);
        space = space > 0 ? space : 0;
    }
    self->free = space;
    self->index = 0;
    self->phase = FIT_PHASE_MAXIMIZE;
}

// sizing.rs:931-977
static void track_fit_maximize(struct track_fit *self, struct tracks_track_list *tracks) {
    if (self->free == 0 || self->growth_count == 0) {
        if (!self->flexible) {
            self->index = tracks->count;
            self->phase = FIT_PHASE_EXPAND;
            return;
        }
        self->index = 0;
        if (self->basis.some) {
            self->nonzero_flex.count = 0;
            struct size_range all = {0, tracks->count};
            self->find_fr = (struct find_fr_option){
                true, find_fr_new(all, layout_unit_raw(self->basis.value), track_fit_gap_sum(self))};
            self->phase = FIT_PHASE_FLEX;
        } else if (self->min_content) {
            self->fraction = fraction_new(0, ONE_FR);
            self->phase = FIT_PHASE_EXPAND;
        } else {
            self->phase = FIT_PHASE_INTRINSIC_FLEX;
        }
        return;
    }
    if (self->index == tracks->count) {
        self->free -= self->grown;
        self->grown = 0;
        self->prefix = 0;
        self->distributed = 0;
        self->index = 0;
        self->growth_count = TAKE(&self->next_growth_count);
        return;
    }
    struct tracks_track *t = &tracks->at[self->index];
    self->index++;
    struct layout_unit room = layout_unit_sub_sub(tracks_track_limit(t), t->base);
    if (layout_unit_compare(room, LAYOUT_UNIT_ZERO) > 0) {
        self->prefix++;
        int64_t end = tracks_share(self->free, self->prefix, (__int128)self->growth_count);
        struct layout_unit increase = MIN_OF(layout_unit_compare, tracks_unit(end - self->distributed), room);
        self->distributed = end;
        t->base = layout_unit_add_add(t->base, increase);
        self->base_sum = layout_sum_add_unit(self->base_sum, increase);
        self->grown += layout_unit_raw(increase);
        if (layout_unit_compare(tracks_track_limit(t), t->base) > 0)
            self->next_growth_count++;
    }
}

// sizing.rs:979-986
void track_fit_flex(struct track_fit *self, struct tracks_track_list *tracks) {
    struct fraction_option fraction = find_fr_step(&self->find_fr.value, tracks, true, &self->nonzero_flex);
    if (fraction.some) {
        self->find_fr = (struct find_fr_option){};
        self->fraction = fraction.value;
        self->phase = FIT_PHASE_EXPAND;
    }
}

// sizing.rs:988-1001
static void track_fit_intrinsic_flex(struct track_fit *self, struct tracks_track_list *tracks) {
    if (self->find_fr.some) {
        struct fraction_option fraction =
            find_fr_step(&self->find_fr.value, tracks, false, &self->nonzero_flex);
        if (fraction.some) {
            fraction_include(&self->fraction, fraction.value);
            self->find_fr = (struct find_fr_option){};
        }
        return;
    }
    struct size_range_layout_unit_pair *item = POP(&self->flex_items);
    if (item) {
        size_t span = item->first.end > item->first.start ? item->first.end - item->first.start : 0;
        int64_t gaps = (int64_t)layout_unit_raw(self->gap) * (int64_t)(span > 0 ? span - 1 : 0);
        self->nonzero_flex.count = 0;
        self->find_fr =
            (struct find_fr_option){true, find_fr_new(item->first, layout_unit_raw(item->second), gaps)};
    } else {
        self->phase = FIT_PHASE_EXPAND;
    }
}

// sizing.rs:1003-1044
void track_fit_expand(struct track_fit *self, struct tracks_track_list *tracks) {
    if (self->index < tracks->count) {
        struct tracks_track *t = &tracks->at[self->index];
        __int128 weight = tracks_track_weight(t);
        struct fraction fraction = self->fraction;
        if (weight > 0) {
            struct layout_unit base = fr_remainder_expand(&self->fr_remainder, fraction.numerator,
                                                          fraction.denominator, weight, t->base);
            self->base_sum = layout_sum_add_unit(self->base_sum, layout_unit_sub_sub(base, t->base));
            t->base = base;
        }
        self->index++;
        return;
    }
    struct layout_unit used = tracks_unit(track_fit_total(self));
    struct layout_unit preferred = self->basis.some ? self->basis.value : used;
    // An automatic track absorbs the remaining space during alignment.
    // Its stretched extent already includes the preferred block size.
    bool stretch = self->align == CONTENT_ALIGN_STRETCH && self->auto_count > 0;
    if (!self->basis.some && self->intrinsic_bounds.at[0])
        self->min = MAX_OF(layout_unit_compare, self->min, used);
    struct layout_unit inner = self->ratio_minimum ? MAX_OF(layout_unit_compare, preferred, used) : preferred;
    inner = MIN_OF(layout_unit_compare, inner, self->max);
    self->inner = MAX_OF(layout_unit_compare, inner, self->min);
    self->free = (int64_t)layout_unit_raw(self->inner) - track_fit_total(self);
    if (self->intrinsic_bounds.at[0] || self->intrinsic_bounds.at[1])
        track_fit_apply_keyword_limits(self, stretch);
    self->index = 0;
    self->offset = 0;
    self->prefix = 0;
    self->distributed = 0;
    self->phase = FIT_PHASE_ALIGN;
}

// sizing.rs:1049-1059
// Chromium aligns the tracks in a definite height before its keyword limits apply. The content
// height these refer to then includes the space put between the tracks.
static void track_fit_apply_keyword_limits(struct track_fit *self, bool stretch) {
    int64_t between = track_fit_alignment(self).second - (int64_t)layout_unit_raw(self->gap);
    int64_t gutters = (int64_t)self->active_count - 1;
    gutters = gutters > 0 ? gutters : 0;
    struct layout_unit content = tracks_unit(track_fit_total(self) + between * gutters);
    if (self->intrinsic_bounds.at[1] && !stretch)
        self->inner =
            MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, self->inner, content), self->min);
    if (self->intrinsic_bounds.at[0])
        self->inner = MAX_OF(layout_unit_compare, self->inner, content);
}

// sizing.rs:1062-1075
// Quantize the alignment share once per gutter (CSS Grid 2 §11.1).
struct i64_i64_pair track_fit_alignment(const struct track_fit *self) {
    int64_t count = (int64_t)self->active_count;
    int64_t positive = self->free > 0 ? self->free : 0;
    int64_t start = 0;
    int64_t extra = 0;
    switch (self->align) {
    case CONTENT_ALIGN_END:
        start = self->free;
        break;
    case CONTENT_ALIGN_CENTER:
        start = self->free / 2;
        break;
    case CONTENT_ALIGN_BETWEEN:
        if (count > 1)
            extra = positive / (count - 1);
        break;
    case CONTENT_ALIGN_AROUND:
        if (count > 0) {
            start = positive / (2 * count);
            extra = positive / count;
        } else {
            start = positive / 2;
        }
        break;
    case CONTENT_ALIGN_EVENLY:
        start = positive / (count + 1);
        extra = start;
        break;
    default:
        break;
    }
    return (struct i64_i64_pair){start, (int64_t)layout_unit_raw(self->gap) + extra};
}

// sizing.rs:1077-1094
void track_fit_position(struct track_fit *self, struct tracks_track_list *tracks) {
    struct i64_i64_pair alignment = track_fit_alignment(self);
    struct tracks_track *track = &tracks->at[self->index];
    if (!track->collapsed && self->index > self->leading_collapsed)
        self->offset += alignment.second;
    track->start = self->offset + alignment.first;
    int64_t positive = self->free > 0 ? self->free : 0;
    if (self->align == CONTENT_ALIGN_STRETCH && track->max.kind == TRACKS_BREADTH_AUTO && positive > 0) {
        int64_t remaining = (int64_t)((__int128)self->auto_count - self->prefix);
        int64_t increase = (positive - self->distributed) / remaining;
        track->base = layout_unit_add_add(track->base, tracks_unit(increase));
        self->distributed += increase;
        self->prefix++;
    }
    self->offset += (int64_t)layout_unit_raw(track->base);
    self->index++;
}

// sizing.rs:1097-1142
struct layout_unit sizing_finalize_simple_tracks(struct tracks_track_list *tracks, struct layout_unit gap,
                                                 const struct box_geometry *geometry, size_t axis) {
    if (tracks->count == 1) {
        struct tracks_track *t = &tracks->at[0];
        if (!t->collapsed && tracks_track_weight(t) == 0) {
            struct layout_unit_option basis = geometry->basis.at[axis];
            if (!basis.some) {
                t->base = tracks_track_limit(t);
            } else {
                int64_t space = (int64_t)layout_unit_raw(basis.value) - (int64_t)layout_unit_raw(t->base);
                space = space > 0 ? space : 0;
                struct layout_unit room = layout_unit_sub_sub(tracks_track_limit(t), t->base);
                if (space > 0 && layout_unit_compare(room, LAYOUT_UNIT_ZERO) > 0)
                    t->base =
                        layout_unit_add_add(t->base, MIN_OF(layout_unit_compare, tracks_unit(space), room));
            }
            struct layout_unit_x2 limits = geometry->limits.at[axis];
            struct layout_unit inner = basis.some ? basis.value : t->base;
            inner = MIN_OF(layout_unit_compare, inner, limits.at[1]);
            inner = MAX_OF(layout_unit_compare, inner, limits.at[0]);
            int64_t free = (int64_t)layout_unit_raw(inner) - (int64_t)layout_unit_raw(t->base);
            int64_t positive = free > 0 ? free : 0;
            switch (geometry->align.at[axis]) {
            case CONTENT_ALIGN_END:
                t->start = free;
                break;
            case CONTENT_ALIGN_CENTER:
                t->start = free / 2;
                break;
            case CONTENT_ALIGN_AROUND:
            case CONTENT_ALIGN_EVENLY:
                t->start = positive / 2;
                break;
            default:
                t->start = 0;
                break;
            }
            if (geometry->align.at[axis] == CONTENT_ALIGN_STRETCH && t->max.kind == TRACKS_BREADTH_AUTO
                && positive > 0)
                t->base = layout_unit_add_add(t->base, tracks_unit(positive));
            return inner;
        }
    }
    struct track_fit fit =
        track_fit_new(gap, geometry->basis.at[axis], geometry->limits.at[axis], geometry->align.at[axis]);
    while (!track_fit_step(&fit, tracks)) {
    }
    return fit.inner;
}
