// layout/grid/src/sizing.rs
#include "layout-grid.h"

static void find_fr_add_weight(struct find_fr *self, __int128 delta, bool definite);
static void sizing_merge_single(struct contribution *dst, struct contribution src);

// `Range::len`: zero when the range is empty.
static size_t sizing_span_len(struct size_range span) {
    return span.end > span.start ? span.end - span.start : 0;
}

// `weights.max(ONE_FR)`.
static __int128 max_one_fr(__int128 weights) {
    return weights > ONE_FR ? weights : ONE_FR;
}

// `resize(count, u32::MAX)` of a list that is empty.
static void sizing_fill_slots(struct u32_list *slots, size_t count) {
    for (size_t i = slots->count; i < count; i++)
        PUSH(slots, UINT32_MAX);
}

// sizing.rs:42-47
struct fraction fraction_new(int64_t numerator, __int128 denominator) {
    return (struct fraction){numerator, denominator};
}

// sizing.rs:49-55
void fraction_include(struct fraction *self, struct fraction other) {
    if ((__int128)other.numerator * self->denominator > (__int128)self->numerator * other.denominator)
        *self = other;
}

// sizing.rs:68-78
struct find_fr find_fr_new(struct size_range range, int64_t target, int64_t gaps) {
    int64_t remaining = target - gaps;
    return (struct find_fr){.range = range, .index = range.start, .remaining = remaining};
}

// sizing.rs:80-86
static void find_fr_add_weight(struct find_fr *self, __int128 delta, bool definite) {
    self->weights = definite ? tracks_add_fr_weight(self->weights, delta) : self->weights + delta;
}

// sizing.rs:88-158
struct fraction_option find_fr_step(struct find_fr *self, struct tracks_track_list *tracks, bool definite,
                                    struct u32_list *nonzero_flex) {
    if (self->fraction.some) {
        struct fraction fraction = self->fraction.value;
        if (self->index == nonzero_flex->count) {
            if (!self->changed)
                return (struct fraction_option){true, fraction};
            if (self->weights == 0 || self->remaining <= 0)
                return (struct fraction_option){true, fraction_new(0, ONE_FR)};
            self->fraction =
                (struct fraction_option){true, fraction_new(self->remaining, max_one_fr(self->weights))};
            self->index = 0;
            self->changed = false;
            return (struct fraction_option){};
        }
        size_t track_index = nonzero_flex->at[self->index];
        self->index++;
        struct tracks_track *track = &tracks->at[track_index];
        __int128 weight = tracks_track_weight(track);
        int64_t base = layout_unit_raw(track->base);
        bool exceeds = definite
                           ? tracks_exceeds_fr_share(base, weight, fraction.numerator, fraction.denominator)
                           : (__int128)base * fraction.denominator > (__int128)fraction.numerator * weight;
        if (!track->fr_frozen && exceeds) {
            track->fr_frozen = true;
            self->remaining -= base;
            find_fr_add_weight(self, -weight, definite);
            self->changed = true;
        }
        return (struct fraction_option){};
    }
    if (self->index == self->range.end) {
        if (self->weights == 0 || self->remaining <= 0)
            return (struct fraction_option){true, fraction_new(0, ONE_FR)};
        struct fraction fraction = fraction_new(self->remaining, max_one_fr(self->weights));
        if (!nonzero_flex->count)
            return (struct fraction_option){true, fraction};
        self->fraction = (struct fraction_option){true, fraction};
        self->index = 0;
        self->changed = false;
        return (struct fraction_option){};
    }
    size_t index = self->index;
    self->index++;
    struct tracks_track *track = &tracks->at[index];
    __int128 weight = tracks_track_weight(track);
    int64_t base = layout_unit_raw(track->base);
    if (weight != 0) {
        // Overlapping intrinsic spans start independent freeze searches.
        track->fr_frozen = false;
        find_fr_add_weight(self, weight, definite);
        if (base > 0)
            PUSH(nonzero_flex, (uint32_t)index);
    } else {
        self->remaining -= base;
    }
    return (struct fraction_option){};
}

// sizing.rs:162-168
size_t sizing_sharing_track(struct size_range span, bool end) {
    return end ? span.end - 1 : span.start;
}

// sizing.rs:171-177
static void sizing_merge_single(struct contribution *dst, struct contribution src) {
    dst->minimum = MAX_OF(layout_unit_compare, dst->minimum, src.minimum);
    dst->authored_minimum = MAX_OF(layout_unit_compare, dst->authored_minimum, src.authored_minimum);
    dst->explicit_minimum = MAX_OF(layout_unit_compare, dst->explicit_minimum, src.explicit_minimum);
    dst->min_content = MAX_OF(layout_unit_compare, dst->min_content, src.min_content);
    dst->max_content = MAX_OF(layout_unit_compare, dst->max_content, src.max_content);
}

// sizing.rs:282-302
struct axis_sizing axis_sizing_new(struct i64_range bounds, struct layout_unit gap,
                                   struct layout_unit_option basis, struct layout_unit_x2 limits,
                                   bool min_content, enum content_align align) {
    struct axis_sizing self = {.first = bounds.start, .count = (size_t)(bounds.end - bounds.start)};
    self.fit = track_fit_new(gap, basis, limits, align);
    self.fit.min_content = min_content;
    return self;
}

// sizing.rs:304-306
size_t axis_sizing_count(const struct axis_sizing *self) {
    return self->count;
}

// The axis grid lanes stack items in, which has no tracks. One area as wide as the content box
// stands in for them until `fit_stack`.
// sizing.rs:310-334
struct axis_sizing axis_sizing_stack(struct layout_unit_option basis, struct layout_unit_x2 limits,
                                     enum content_align align) {
    struct layout_unit inner = basis.some ? basis.value : (struct layout_unit){};
    struct tracks_breadth auto_size = {.kind = TRACKS_BREADTH_AUTO};
    struct tracks_track area = tracks_track_simple(auto_size, auto_size);
    area.base = inner;
    struct track_prefix content = {.intrinsic = 1, .full_content = 1, .auto_min = 1, .unfixed_max = 1};
    struct axis_sizing self = {.count = 1, .index = 1};
    PUSH(&self.tracks, area);
    PUSH(&self.counts, {});
    PUSH(&self.counts, content);
    self.fit = track_fit_new(LAYOUT_UNIT_ZERO, basis, limits, align);
    self.fit.phase = FIT_PHASE_ALIGN;
    self.fit.index = 1;
    self.fit.inner = inner;
    return self;
}

// Fits the container to the extent of the stacked items and aligns it as one track.
// Chromium aligns nothing in a container whose block size is automatic, and centers the stack for
// `space-around` and `space-evenly` even if it overflows.
// sizing.rs:339-357
void axis_sizing_fit_stack(struct axis_sizing *self, struct layout_unit content) {
    struct layout_unit_option basis = self->fit.basis;
    struct layout_unit min = self->fit.min, max = self->fit.max;
    enum content_align align = self->fit.align;
    if (!basis.some)
        align = CONTENT_ALIGN_START;
    else if (align == CONTENT_ALIGN_AROUND || align == CONTENT_ALIGN_EVENLY)
        align = CONTENT_ALIGN_CENTER;
    struct track_fit fit = track_fit_new(LAYOUT_UNIT_ZERO, basis, (struct layout_unit_x2){{min, max}}, align);
    fit.ratio_minimum = self->fit.ratio_minimum;
    fit.intrinsic_bounds = self->fit.intrinsic_bounds;
    self->fit = fit;
    struct tracks_breadth fixed = {.kind = TRACKS_BREADTH_FIXED, .fixed = content};
    self->tracks.at[0] = tracks_track_simple(fixed, fixed);
    self->tracks.at[0].base = content;
    while (!track_fit_step(&self->fit, &self->tracks)) {
    }
}

// A definite grid can size a flexible track without measuring its items. The track still excludes
// cyclic baselines (CSS Grid 2 §11.5).
// sizing.rs:361-365
bool axis_sizing_intrinsic_or_flexible(const struct axis_sizing *self, struct size_range span) {
    struct track_prefix start = self->counts.at[span.start];
    struct track_prefix end = self->counts.at[span.end];
    return start.intrinsic != end.intrinsic || start.flexible != end.flexible;
}

// Whether an item has no automatic minimum because it spans several tracks of an axis of known size,
// one of them flexible (CSS Grid 2 §6.6), and none of the flexible ones, which alone it adds to, asks
// for its content.
// sizing.rs:370-379
bool axis_sizing_shares_flexible(const struct axis_sizing *self, struct size_range span) {
    if (!self->fit.basis.some || sizing_span_len(span) <= 1)
        return false;
    bool flexible = false;
    for (size_t i = span.start; i < span.end; i++) {
        const struct tracks_track *track = &self->tracks.at[i];
        if (track->max.kind != TRACKS_BREADTH_FLEX)
            continue;
        flexible = true;
        if (track->min.kind == TRACKS_BREADTH_MIN_CONTENT || track->min.kind == TRACKS_BREADTH_MAX_CONTENT)
            return false;
    }
    return flexible;
}

// sizing.rs:381-385
bool axis_sizing_prepared_for(const struct axis_sizing *self, struct layout_unit_option basis) {
    return layout_unit_option_equal(self->fit.basis, basis)
           && (self->phase == SIZING_PHASE_COLLECT || self->phase == SIZING_PHASE_FIT)
           && self->fit.phase == FIT_PHASE_SUMMARIZE;
}

// sizing.rs:387-392
struct layout_unit_option axis_sizing_fixed_maximum(const struct axis_sizing *self, struct size_range span) {
    struct track_prefix start = self->counts.at[span.start];
    struct track_prefix end = self->counts.at[span.end];
    size_t len = sizing_span_len(span);
    int64_t gaps = (int64_t)(len ? len - 1 : 0) * layout_unit_raw(self->fit.gap);
    if (start.unfixed_max != end.unfixed_max)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, tracks_unit(end.fixed_max - start.fixed_max + gaps)};
}

// sizing.rs:394-397
bool axis_sizing_depends_on_resolved_size(const struct axis_sizing *self) {
    return !self->fit.basis.some && (self->cyclic_percentages || self->counts.at[self->count].flexible > 0);
}

// Whether the only track of `span` grows to its items' max-content widths from a length.
// It never reads a min-content width (CSS Grid 2 §12.5).
// sizing.rs:401-410
bool axis_sizing_grows_from_length(const struct axis_sizing *self, struct size_range span) {
    if (sizing_span_len(span) != 1)
        return false;
    const struct tracks_track *track = &self->tracks.at[span.start];
    enum tracks_breadth_kind max = track->max.kind;
    return track->min.kind == TRACKS_BREADTH_FIXED
           && (max == TRACKS_BREADTH_AUTO || max == TRACKS_BREADTH_MAX_CONTENT || max == TRACKS_BREADTH_FLEX);
}

// sizing.rs:412-422
enum contribution_need axis_sizing_contribution_need(const struct axis_sizing *self, struct size_range span) {
    struct track_prefix start = self->counts.at[span.start];
    struct track_prefix end = self->counts.at[span.end];
    if (start.intrinsic == end.intrinsic)
        return CONTRIBUTION_NEED_NONE;
    if (start.full_content == end.full_content)
        return CONTRIBUTION_NEED_MIN_ONLY;
    return CONTRIBUTION_NEED_FULL;
}

// sizing.rs:424-523
void axis_sizing_contribution(struct axis_sizing *self, struct size_range span,
                              struct contribution contribution) {
    if (contribution.baseline.some) {
        bool end = contribution.baseline.value.first;
        struct layout_unit distance = contribution.baseline.value.second.at[0];
        if (!self->baseline_groups.count) {
            for (size_t i = 0; i < self->count; i++) {
                PUSH(&self->baseline_groups, {{LAYOUT_UNIT_MIN, LAYOUT_UNIT_MIN}});
            }
        }
        struct layout_unit *shared = &self->baseline_groups.at[sizing_sharing_track(span, end)].at[end];
        *shared = MAX_OF(layout_unit_compare, *shared, distance);
        if (axis_sizing_contribution_need(self, span) != CONTRIBUTION_NEED_NONE)
            PUSH(&self->baselines, {span, contribution});
        return;
    }
    if (self->table && self->table->kind == TABLE_TRACKS_ROWS) {
        table_rows_add(&self->table->rows, span, contribution.min_content);
        return;
    }
    struct track_prefix start = self->counts.at[span.start];
    struct track_prefix end = self->counts.at[span.end];
    bool flexible = start.flexible != end.flexible;
    bool single = sizing_span_len(span) == 1;
    // CSS Grid 2 §6.6 gives an item over no automatic track no automatic minimum, and
    // limits it by the maximum of the spanned tracks and intervening gaps otherwise.
    // Authored minima still win.
    struct layout_unit_option max = start.auto_min != end.auto_min
                                        ? axis_sizing_fixed_maximum(self, span)
                                        : (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    if (max.some && contribution.cap_automatic_minimum)
        contribution.minimum =
            MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, contribution.minimum, max.value),
                   contribution.authored_minimum);
    if (flexible && !self->fit.min_content && !self->fit.basis.some) {
        if (single) {
            sizing_fill_slots(&self->single_flex_item_slot, self->count);
            uint32_t *slot = &self->single_flex_item_slot.at[span.start];
            if (*slot == UINT32_MAX) {
                *slot = (uint32_t)self->fit.flex_items.count;
                PUSH(&self->fit.flex_items, {span, contribution.max_content});
            } else {
                struct layout_unit *entry = &self->fit.flex_items.at[*slot].second;
                *entry = MAX_OF(layout_unit_compare, *entry, contribution.max_content);
            }
        } else {
            PUSH(&self->fit.flex_items, {span, contribution.max_content});
        }
    }
    if (single && !flexible) {
        sizing_fill_slots(&self->single_nonflex_slot, self->count);
        uint32_t *slot = &self->single_nonflex_slot.at[span.start];
        if (*slot == UINT32_MAX) {
            *slot = (uint32_t)self->single_nonflex.count;
            PUSH(&self->single_nonflex, {span, contribution});
        } else {
            sizing_merge_single(&self->single_nonflex.at[*slot].second, contribution);
        }
        return;
    }
    if (flexible) {
        if (single) {
            sizing_fill_slots(&self->single_flex_slot, self->count);
            uint32_t *slot = &self->single_flex_slot.at[span.start];
            if (*slot == UINT32_MAX) {
                *slot = (uint32_t)self->single_flex.count;
                PUSH(&self->single_flex, {span, contribution});
            } else {
                sizing_merge_single(&self->single_flex.at[*slot].second, contribution);
            }
            return;
        }
        self->has_spanning_flex = true;
        PUSH(&self->single_flex, {span, contribution});
        return;
    }
    size_t len = sizing_span_len(span);
    struct bool_size_pair_size_range_contribution_pair_list_pair *group = nullptr;
    EACH (g, self->span_groups) {
        if (!g->first.first && g->first.second == len) {
            group = g;
            break;
        }
    }
    if (group) {
        if (self->count > PLACEMENT_MAX_GRID_TRACKS) {
            uint32_t n = group->second.count;
            for (uint32_t k = 0; k < n && k < 4; k++) {
                struct size_range_contribution_pair *last = &group->second.at[n - 1 - k];
                if (last->first.start == span.start && last->first.end == span.end) {
                    sizing_merge_single(&last->second, contribution);
                    return;
                }
            }
        }
        PUSH(&group->second, {span, contribution});
    } else {
        struct size_range_contribution_pair_list members = {};
        PUSH(&members, {span, contribution});
        PUSH(&self->span_groups, {{false, len}, members});
    }
}
