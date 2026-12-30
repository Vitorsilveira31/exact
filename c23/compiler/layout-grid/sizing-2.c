// layout/grid/src/sizing.rs
#include "layout-grid.h"

enum : uint8_t { FLAG_MIN_AUTO = 1 };
enum : uint8_t { FLAG_MIN_MIN_CONTENT = 2 };
enum : uint8_t { FLAG_MIN_MAX_CONTENT = 4 };
enum : uint8_t { FLAG_MAX_MIN_CONTENT = 8 };
enum : uint8_t { FLAG_MAX_AUTO_FIT_MAX = 16 };

// sizing.rs:525-527
struct layout_unit axis_sizing_gap(const struct axis_sizing *self) {
    return self->fit.gap;
}

// sizing.rs:529-533
struct layout_unit_option axis_sizing_reviewed_basis(const struct axis_sizing *self) {
    bool from_content = !self->fit.basis.some || self->fit.ratio_minimum;
    if (axis_sizing_depends_on_resolved_size(self) || (from_content && self->used_by_columns))
        return (struct layout_unit_option){true, self->fit.inner};
    return (struct layout_unit_option){};
}

// sizing.rs:537-543
bool axis_sizing_needs_definite_pass(const struct axis_sizing *self) {
    if (!axis_sizing_reviewed_basis(self).some)
        return false;
    if (self->cyclic_percentages)
        return true;
    if (layout_unit_compare(tracks_unit(track_fit_total(&self->fit)), self->fit.inner) != 0)
        return true;
    for (uint32_t i = 0; i < self->tracks.count; i++) {
        __int128 weight = tracks_track_weight(&self->tracks.at[i]);
        if (weight >= 1 && weight < ONE_FR)
            return true;
    }
    return false;
}

// sizing.rs:545-549
struct i64_layout_unit_pair axis_sizing_area(const struct axis_sizing *self, struct size_range range) {
    int64_t start = self->tracks.at[range.start].start;
    const struct tracks_track *last = &self->tracks.at[range.end - 1];
    return (struct i64_layout_unit_pair){start,
                                         tracks_unit(last->start - start + layout_unit_raw(last->base))};
}

// sizing.rs:553-561
struct layout_unit axis_sizing_review_extent(const struct axis_sizing *self, struct size_range range) {
    if (self->fit.basis.some)
        return axis_sizing_area(self, range).second;
    int64_t gap = layout_unit_raw(self->fit.gap);
    int64_t sum = 0;
    for (size_t i = range.start; i < range.end; i++) {
        const struct tracks_track *track = &self->tracks.at[i];
        if (!track->collapsed)
            sum += layout_unit_raw(track->base) + gap;
    }
    return tracks_unit(sum - gap > 0 ? sum - gap : 0);
}

// sizing.rs:565-570
struct i64_x2 axis_sizing_track_span(const struct axis_sizing *self) {
    if (!self->tracks.count) {
        int64_t edge = track_fit_alignment(&self->fit).first;
        return (struct i64_x2){{edge, edge}};
    }
    const struct tracks_track *first = &self->tracks.at[0];
    const struct tracks_track *last = &self->tracks.at[self->tracks.count - 1];
    return (struct i64_x2){{first->start, last->start + layout_unit_raw(last->base)}};
}

// sizing.rs:572-586
struct layout_unit_option axis_sizing_positioned_edge(const struct axis_sizing *self, int64_t line,
                                                      bool start) {
    int64_t offset = line - self->first;
    if (offset < 0)
        return (struct layout_unit_option){};
    size_t index = offset;
    // An empty axis still has one aligned line (CSS Grid 2 §7.1).
    if (index == 0)
        return (struct layout_unit_option){true, tracks_unit(track_fit_alignment(&self->fit).first)};
    if (index - 1 >= self->tracks.count)
        return (struct layout_unit_option){};
    const struct tracks_track *previous = &self->tracks.at[index - 1];
    int64_t edge = previous->start + layout_unit_raw(previous->base);
    // Across collapsed tracks, end lines stay at the previous track.
    // Interior start lines include one gutter, even after the last item.
    if (start && index < self->tracks.count && index > self->fit.leading_collapsed)
        edge += track_fit_alignment(&self->fit).second;
    return (struct layout_unit_option){true, tracks_unit(edge)};
}

static int span_groups_descending(void *context, const void *a, const void *b) {
    (void)context;
    const struct bool_size_pair_size_range_contribution_pair_list_pair *left = a;
    const struct bool_size_pair_size_range_contribution_pair_list_pair *right = b;
    return bool_size_pair_compare(right->first, left->first);
}

// sizing.rs:588-819
struct sizing_progress axis_sizing_step(struct axis_sizing *self, const struct step_context *ctx, size_t axis,
                                        size_t item_count, const struct repeat_plan *repeat,
                                        struct i64_i64_map_option coverage, struct job_budget *budget) {
    switch (self->phase) {
    case SIZING_PHASE_INITIALIZE: {
        if (!self->counts.count)
            PUSH(&self->counts, (struct track_prefix){});
        if (self->index == self->count) {
            self->index = 0;
            self->fit.flexible = self->counts.at[self->count].flexible > 0;
            self->phase =
                self->counts.at[self->count].intrinsic == 0 ? SIZING_PHASE_FIT : SIZING_PHASE_COLLECT;
            return (struct sizing_progress){.kind = SIZING_PROGRESS_INITIALIZED};
        }
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
        struct grid_track_size_list shared = axis ? style->grid.rows : style->grid.columns;
        int64_t index = self->first + (int64_t)self->index;
        if (coverage.some) {
            int64_t *covered = i64_i64_map_get(coverage.value, index);
            self->covered += covered ? *covered : 0;
        }
        const struct grid_auto_repeat *auto_repeat = style->grid_container.auto_repeat.at[axis].some
                                                         ? &style->grid_container.auto_repeat.at[axis].value
                                                         : nullptr;
        const struct grid_track_size *explicit_track = repeat_plan_track(repeat, index, shared, auto_repeat);
        struct size_grid_track_size_ref_pair explicit_pair = {repeat_plan_count(repeat, shared.count),
                                                              explicit_track};
        struct tracks_track_bool_pair built;
        enum unit_diagnostic error;
        if (!tracks_track_new(index, explicit_pair, style->grid_container.auto_tracks.at[axis],
                              self->fit.basis, ctx->tree->calc_table(ctx->tree->self), &built, &error))
            return (struct sizing_progress){
                .kind = SIZING_PROGRESS_REFUSED,
                .refused = {.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = error}};
        struct tracks_track track = built.first;
        bool cyclic_percentage = built.second;
        if (self->covered == 0 && self->fit_range.some && index >= self->fit_range.value.start
            && index < self->fit_range.value.end) {
            track = tracks_track_collapsed();
            cyclic_percentage = false;
        }
        self->cyclic_percentages |= cyclic_percentage;
        struct track_prefix prefix = self->counts.at[self->index];
        bool no_content = track.min.kind == TRACKS_BREADTH_FIXED
                          && (track.max.kind == TRACKS_BREADTH_FIXED
                              || (self->fit.basis.some && track.max.kind == TRACKS_BREADTH_FLEX));
        bool min_only = self->fit.basis.some && track.min.kind == TRACKS_BREADTH_AUTO
                        && (track.max.kind == TRACKS_BREADTH_FIXED || track.max.kind == TRACKS_BREADTH_FLEX);
        prefix.intrinsic += !no_content;
        prefix.full_content += !no_content && !min_only;
        prefix.flexible += track.max.kind == TRACKS_BREADTH_FLEX;
        if (track.max.kind == TRACKS_BREADTH_FIXED)
            prefix.fixed_max += layout_unit_raw(tracks_track_limit(&track));
        else
            prefix.unfixed_max += 1;
        switch (track.min.kind) {
        case TRACKS_BREADTH_AUTO:
            prefix.auto_min += 1;
            self->track_flags |= FLAG_MIN_AUTO;
            break;
        case TRACKS_BREADTH_MIN_CONTENT:
            self->track_flags |= FLAG_MIN_MIN_CONTENT;
            break;
        case TRACKS_BREADTH_MAX_CONTENT:
            self->track_flags |= FLAG_MIN_MAX_CONTENT;
            break;
        default:
            break;
        }
        switch (track.max.kind) {
        case TRACKS_BREADTH_MIN_CONTENT:
            self->track_flags |= FLAG_MAX_MIN_CONTENT;
            break;
        case TRACKS_BREADTH_AUTO:
        case TRACKS_BREADTH_MAX_CONTENT:
        case TRACKS_BREADTH_FIT:
            self->track_flags |= FLAG_MAX_AUTO_FIT_MAX;
            break;
        default:
            break;
        }
        PUSH(&self->counts, prefix);
        PUSH(&self->tracks, track);
        self->index += 1;
        break;
    }
    case SIZING_PHASE_COLLECT: {
        if (self->index < item_count) {
            size_t index = self->index;
            self->index += 1;
            return (struct sizing_progress){.kind = SIZING_PROGRESS_COLLECT, .collect = index};
        }
        self->phase = SIZING_PHASE_BASELINE_CONTRIBUTIONS;
        break;
    }
    case SIZING_PHASE_BASELINE_CONTRIBUTIONS: {
        struct size_range_contribution_pair *popped = POP(&self->baselines);
        if (!popped) {
            self->phase = SIZING_PHASE_BEGIN_GROUP;
            break;
        }
        // CSS Grid 2 §12.5 applies the baseline adjustment before
        // capping a content-based automatic minimum.
        struct size_range span = popped->first;
        struct contribution item = popped->second;
        struct bool_layout_unit_x2_pair baseline = TAKE(&item.baseline).value;
        bool end = baseline.first;
        struct layout_unit min_distance = baseline.second.at[0];
        struct layout_unit max_distance = baseline.second.at[1];
        struct layout_unit shared = self->baseline_groups.at[sizing_sharing_track(span, end)].at[end];
        struct layout_unit shim = layout_unit_sub_sub(shared, min_distance);
        if (item.specified_size || item.cap_automatic_minimum) {
            item.minimum = layout_unit_add_add(item.minimum, shim);
            item.authored_minimum = layout_unit_add_add(item.authored_minimum, shim);
            item.explicit_minimum = layout_unit_add_add(item.explicit_minimum, shim);
        }
        item.min_content = layout_unit_add_add(item.min_content, shim);
        item.max_content = layout_unit_add_add(item.max_content, layout_unit_sub_sub(shared, max_distance));
        axis_sizing_contribution(self, span, item);
        break;
    }
    case SIZING_PHASE_BEGIN_GROUP: {
        if (self->table) {
            if (table_tracks_step(self->table, &self->fit, &self->tracks)) {
                self->index = 0;
                self->phase = SIZING_PHASE_FIT;
            }
            break;
        }
        if (!self->groups_sorted) {
            self->groups_sorted = true;
            if (self->span_groups.count > 1)
                SORT_WITH(&self->span_groups, span_groups_descending, nullptr);
        }
        struct bool_size_pair key = {};
        struct size_range_contribution_pair_list group = {};
        struct bool_size_pair_size_range_contribution_pair_list_pair *span_group = nullptr;
        bool found = true;
        if (self->single_nonflex.count) {
            key = (struct bool_size_pair){false, 1};
            group = TAKE(&self->single_nonflex);
        } else if ((span_group = POP(&self->span_groups))) {
            key = span_group->first;
            group = span_group->second;
        } else if (self->single_flex.count) {
            key = (struct bool_size_pair){true, 0};
            group = TAKE(&self->single_flex);
        } else {
            found = false;
        }
        if (found) {
            self->group_key = key;
            self->group_serial += 1;
            self->group = group;
            self->group_index = 0;
            self->intrinsic_stage = INTRINSIC_STAGE_MINIMUM;
            axis_sizing_advance_to_active_stage(self);
        } else {
            self->index = 0;
            self->phase = SIZING_PHASE_FIT;
        }
        break;
    }
    case SIZING_PHASE_INTRINSIC: {
        if (self->spread.some) {
            planned_tracks_ensure_len(&self->planned, self->count);
            if (spread_step(&self->spread.value, self->tracks, &self->planned, budget))
                self->spread.some = false;
            break;
        }
        if (self->group_index < self->group.count) {
            struct size_range range = self->group.at[self->group_index].first;
            struct contribution c = self->group.at[self->group_index].second;
            self->group_index += 1;
            bool flexible = self->group_key.first;
            bool spanning = range.end - range.start > 1;
            struct layout_unit target = intrinsic_stage_value(self->intrinsic_stage, c, spanning, flexible);
            if (!spanning && !(flexible && self->has_spanning_flex)) {
                size_t index = range.start;
                if (intrinsic_stage_grows_base(self->intrinsic_stage)) {
                    intrinsic_stage_apply_single_track_base(self->intrinsic_stage, &self->tracks.at[index],
                                                            target, flexible);
                } else {
                    struct i64_option limit = intrinsic_stage_single_track_limit(
                        self->intrinsic_stage, &self->tracks.at[index], target, flexible);
                    if (limit.some)
                        intrinsic_stage_apply(self->intrinsic_stage, &self->tracks.at[index], limit.value,
                                              self->group_serial);
                }
                return (struct sizing_progress){.kind = SIZING_PROGRESS_CONTINUE};
            }
            if (layout_unit_compare(target, LAYOUT_UNIT_ZERO) > 0
                || (!flexible && !intrinsic_stage_grows_base(self->intrinsic_stage))) {
                planned_tracks_clear_entries(&self->planned);
                self->spread =
                    (struct spread_option){true, spread_new(range, self->intrinsic_stage, target,
                                                            self->fit.gap, flexible, self->group_serial)};
            }
            break;
        }
        if (planned_tracks_is_empty(&self->planned))
            axis_sizing_next_intrinsic_stage(self);
        else
            self->phase = SIZING_PHASE_COMMIT;
        break;
    }
    case SIZING_PHASE_COMMIT: {
        struct size_i64_pair_option popped = planned_tracks_pop(&self->planned);
        if (popped.some)
            intrinsic_stage_apply(self->intrinsic_stage, &self->tracks.at[popped.value.first],
                                  popped.value.second, self->group_serial);
        else
            axis_sizing_next_intrinsic_stage(self);
        break;
    }
    case SIZING_PHASE_FIT:
        if (track_fit_step(&self->fit, &self->tracks))
            return (struct sizing_progress){.kind = SIZING_PROGRESS_DONE};
        break;
    }
    return (struct sizing_progress){.kind = SIZING_PROGRESS_CONTINUE};
}
