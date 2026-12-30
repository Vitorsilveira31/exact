// engine/core-plan/src/state/list/feedback.rs
#include "../../core-plan.h"

static struct core_fault feedback_fault(const struct plan *plan, struct rows_failure failure,
                                        struct action_fault_u32_event_error_trap_option *diagnostic);

// feedback.rs:11-12 APPKIT_OPENING_RESERVE is a macro of core-plan.h.

// feedback.rs:51-53
static double row_width(const struct scroll_port *port) {
    return fmax((double)port->width - (double)port->padding.at[1] - (double)port->padding.at[3], 0.0);
}

// What a `measure` closure refuses with: `ActionError::Core(CoreVerdict::Refused(RefusalCause::Fault(f)))`.
static struct action_fault_u32_event_error_trap feedback_core_fault(struct core_fault fault) {
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
        .core = {.kind = CORE_VERDICT_REFUSED, .refused = {.kind = REFUSAL_CAUSE_FAULT, .fault = fault}},
    };
}

static struct rows_failure feedback_trap_failure(struct trap trap) {
    return (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = trap};
}

static struct rows_failure feedback_fault_failure(struct core_fault fault) {
    return (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
}

// `Option<(f64, f64, BodyFont)>` equality.
static bool feedback_port_equal(struct f64_f64_body_font_triple_option a,
                                struct f64_f64_body_font_triple_option b) {
    if (!a.some || !b.some)
        return a.some == b.some;
    return a.value.first == b.value.first && a.value.second == b.value.second
           && body_font_equal(a.value.third, b.value.third);
}

// `port == Some((height, width, body))`.
static bool feedback_port_is(struct f64_f64_body_font_triple_option port, double height, double width,
                             struct body_font body) {
    return port.some && port.value.first == height && port.value.second == width
           && body_font_equal(port.value.third, body);
}

static bool feedback_child_equal(struct core_plan_list_child a, struct core_plan_list_child b) {
    if (a.kind != b.kind)
        return false;
    if (a.kind == CORE_PLAN_LIST_CHILD_ROW)
        return a.row == b.row;
    return a.space.first == b.space.first && a.space.second == b.space.second;
}

static bool feedback_same_children(struct core_plan_list_child_list window,
                                   struct list_mounted_list mounted) {
    if (window.count != mounted.count)
        return false;
    for (uint32_t i = 0; i < window.count; i++)
        if (!feedback_child_equal(window.at[i], mounted.at[i].child))
            return false;
    return true;
}

// `f64::clamp`.
static double feedback_clamp(double value, double low, double high) {
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

// The `Some` that a restore resolves with: the row is its own index.
static struct size_option feedback_resolve_some(void *context, size_t index) {
    (void)context;
    return (struct size_option){true, index};
}

// The values that the staged turn reads and writes, as the Rust closures capture them.
struct feedback_stage {
    struct state_session *self;
    struct state_state *state;
    struct slot_id id;
    struct list_list *old;
    struct list_list next;
    struct index_turn armed;
    const struct instances_instances_plan_value *live;
    double height;
    struct f64_f64_pair before;
    bool handles_start;
    bool handles_end;
    struct rows_program program;
    struct mounted_region *region;
    const struct windows *windows;
    struct literal_baked *baked;
    struct image image;
    struct size_set changed;
    struct slice_u32_plan_value_map_map writes;
    struct action_fault_u32_event_error_trap_option diagnostic;
    struct size_slice_pair_timers_instance_map_option tasks;
    bool has_times;
    struct live_times *times;
    struct scene_names_names times_names;
    struct core_plan_list_child_list window;
    struct size_range_x4 bands;
};

// The reads of a row's field, as the publisher of the rows program gives them.
struct feedback_publish {
    const struct plan *plan;
    const struct column_link *columns;
    struct operands *styles;
    const struct session_theme *theme;
    const struct description_margins *descriptions;
    struct u32_option *refused;
};

static bool feedback_publish_row(void *context, struct properties_field field, struct core_turn *turn,
                                 struct slot_id slot, const struct plan_value *value,
                                 struct core_fault *error) {
    struct feedback_publish *p = context;
    return field_repeated(p->plan, p->columns, p->styles, p->theme, p->descriptions, p->refused, field, turn,
                          slot, value, error);
}

static bool feedback_realize(void *context, struct core_eval_scope *scope, struct realized *out,
                             struct trap *error) {
    struct feedback_stage *s = context;
    return list_list_realize(&s->next, s->window, s->old, &s->program, s->self->plan, scope, s->changed,
                             s->live, s->writes, false, MAX_STRING, out, error);
}

// The staged turn: the closure `staged` of the Rust, which may refuse with a trap that stays a diagnostic.
static bool feedback_stage(struct feedback_stage *s, struct core_turn *turn,
                           struct feedback_change_window_feedback_slice_list_triple *out,
                           struct rows_failure *error) {
    struct state_session *self = s->self;
    struct core_plan_list_child_list_size_range_x4_pair children;
    struct trap trap;
    if (!list_list_window_children(&s->next, &children, &trap)) {
        *error = feedback_trap_failure(trap);
        return false;
    }
    s->window = children.first;
    s->bands = children.second;
    struct list_list *next = &s->next;
    bool confirmed = feedback_port_equal(s->old->port, next->port) && list_list_sections_stand(next)
                     && !next->measured_reads.reset && next->measured_reads.toggled.count == 0
                     && feedback_same_children(s->window, *s->old->mounted);
    struct feedback_change change;
    struct rows_failure failure;
    if (confirmed) {
        change = (struct feedback_change){
            .kind = FEEDBACK_CHANGE_WINDOW,
            .window =
                {
                    .index_turn = {true, s->armed},
                    .list = s->next,
                    .live = instances_instances_plan_value_clone(s->live),
                },
        };
    } else if (s->windows) {
        struct any kept = s->region->rows.some ? s->region->rows.value.second : (struct any){};
        struct size_set changed = s->changed;
        struct forest_sites sites = windows_sites(s->windows, s->program, changed, s->writes, kept);
        struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, &s->image);
        if (!forest_sites_scroll(&sites, s->id, s->next, s->window, s->armed, self->plan, &scope, &failure)) {
            *error = failure;
            return false;
        }
        struct region_change_option outer = {};
        struct forest_changes_size_pair changes;
        if (!mounted_region_finish_windows(s->region, self->plan, s->program, &s->image, s->writes, turn,
                                           sites, &outer, false, &changes, &failure)) {
            *error = failure;
            return false;
        }
        change = (struct feedback_change){
            .kind = FEEDBACK_CHANGE_WINDOWS,
            .windows = {changes.first, outer},
        };
    } else {
        struct realized realized;
        struct trap realize_trap;
        struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, &s->image);
        if (!template_within_realized_trap_result(s->next.site->frames, &scope, feedback_realize, s,
                                                  &realized, &realize_trap)) {
            *error = feedback_trap_failure(realize_trap);
            return false;
        }
        struct list_patch patch;
        if (!list_list_place(s->next, s->old, &s->program, turn, s->id, s->live, realized, &patch,
                             &failure)) {
            *error = failure;
            return false;
        }
        patch.index_turn = (struct index_turn_option){true, s->armed};
        change = (struct feedback_change){.kind = FEEDBACK_CHANGE_WINDOW, .window = patch};
    }
    struct list_list *list = change.kind == FEEDBACK_CHANGE_WINDOW
                                 ? &change.window.list
                                 : forest_changes_edited_list(&change.windows.first, s->id);
    struct window_feedback feedback;
    struct core_fault fault;
    if (!list_list_feedback(list, s->height, s->before, s->bands, s->handles_start, s->handles_end, &feedback,
                            &fault)) {
        *error = feedback_fault_failure(fault);
        return false;
    }
    struct slice_list journal = TAKE(&s->image.turn.journal);
    const struct column_link *columns = state_state_columns(s->state);
    if (columns)
        columns->store->lines(turn, &journal);
    // A scroll mounts rows outside ordinary settlement. Commit their labels
    // and next deadlines only if the same turn accepts the window.
    if (s->state->live_times && !confirmed) {
        struct scene_names_names names = scene_names_names_clone(&self->mounted.names);
        struct live_times_bool_pair staged;
        if (!live_times_stage(s->state->live_times, turn, &names, s->state->now_ms,
                              s->state->live_times->context, &staged, &fault)) {
            *error = feedback_fault_failure(fault);
            return false;
        }
        s->has_times = true;
        s->times = BOX(staged.first);
        s->times_names = names;
    }
    if (!confirmed && self->plan->component_def_timers.count) {
        struct instances_instances_plan_value_ref_list lives = {};
        if (change.kind == FEEDBACK_CHANGE_WINDOW)
            PUSH(&lives, &change.window.live);
        else
            lives = timers_staged_lives(s->region,
                                        change.windows.second.some ? &change.windows.second.value : nullptr,
                                        &change.windows.first);
        struct size_slice_pair_timers_instance_map tasks;
        struct action_fault_u32_event_error_trap timer_error;
        if (!timers_mount(self->plan, s->state, lives, (struct size_core_data_question_map_option){}, &tasks,
                          &timer_error)) {
            s->diagnostic = (struct action_fault_u32_event_error_trap_option){true, timer_error};
            *error = feedback_fault_failure((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
            return false;
        }
        s->tasks = (struct size_slice_pair_timers_instance_map_option){true, tasks};
    }
    // The Rust reserves the journal first (`try_reserve`); an allocation here is never refused.
    struct slice_list lines = state_once(journal);
    out->first = change;
    out->second = feedback;
    out->third = lines;
    return true;
}

// The publisher of the staged turn: a refusal of the turn becomes its core fault, and the diagnostic keeps the trap.
static bool feedback_stage_turn(void *context, struct core_turn *turn,
                                struct feedback_change_window_feedback_slice_list_triple *out,
                                struct core_fault *error) {
    struct feedback_stage *s = context;
    struct rows_failure failure;
    if (feedback_stage(s, turn, out, &failure))
        return true;
    *error = feedback_fault(s->self->plan, failure, &s->diagnostic);
    return false;
}

static bool feedback_turn(void *context, struct core_turn *turn,
                          struct feedback_change_window_feedback_slice_list_triple *out,
                          struct core_fault *error) {
    struct feedback_stage *s = context;
    return core_turn_with_baked_styles_feedback_change_window_feedback_slice_list_triple(
        turn, s->baked, feedback_stage_turn, s, out, error);
}

// feedback.rs:948-1336
bool state_session_measure_window(struct state_session *self, struct slot_id id, double offset,
                                  struct window_target target, struct window_feedback *out,
                                  struct action_fault_u32_event_error_trap *error) {
    bool report = target.kind != WINDOW_TARGET_PREPARE && target.kind != WINDOW_TARGET_PREPARE_END;
    struct window_reader_option reader = window_reader_new(mounted_state_as_ref(&self->state));
    struct list_list_ref_instances_instances_plan_value_ref_pair_option found = {};
    if (reader.some)
        found = window_reader_get(reader.value, id);
    if (!found.some) {
        *error = feedback_core_fault((struct core_fault){.kind = CORE_FAULT_STALE_SLOT});
        return false;
    }
    struct list_list *old = found.value.first;
    const struct instances_instances_plan_value *live = found.value.second;
    bool handles_start = state_session_handler(self, id, EVENT_KIND_REACHSTART).some;
    bool handles_end = state_session_handler(self, id, EVENT_KIND_REACHEND).some;
    struct scroll_port_option scroll = core_session_scroll_port(&self->core, id);
    if (!scroll.some) {
        *error = feedback_core_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
        return false;
    }
    struct scroll_port port = scroll.value;
    double height = (double)port.height;
    double width = row_width(&port);
    double leading = (double)port.padding.at[0];
    double trailing = (double)port.padding.at[2];
    struct body_font body = core_session_body_font(&self->core);
    struct size_index *geometry = SHARE(old->index);
    struct zeroes *zeroes = SHARE(old->zeroes);
    struct f64_f64_pair before = {size_index_leading(geometry), size_index_scroll_extent(geometry)};
    struct index_turn armed = index_turn_arm(old);
    struct list_list next = list_list_clone(old);
    // A host without a quiet interval does not give the reader its own origin.
#if !EXACT_CORE_PRODUCT
    next.keep_initial_page = state_session_hostless_lists(self);
#endif
    struct f64_option quiet = next.quiet_origin;
    next.quiet_origin = (struct f64_option){};
    // Measure movement between row windows. The host can be farther
    // along than the last full window while resting in a trailing inset.
    double origin = quiet.some ? quiet.value : old->offset;
    bool resized =
        !report && (old->remeasure || (PLACEMENT_PLACES && state_session_rows_resized(self, old, geometry)));
    double step = (!report && offset == old->offset + before.first) ? 0. : offset - (origin + before.first);
    bool is_teleport = old->port.some && lists_jumps_window(step, height);
    bool same_landing = old->jump_buffer.some && step == 0.;
    bool free_edges = !handles_start && !handles_end && !next.options.follow_end;
    bool shift_at_edges = EXACT_HOST_APPKIT && free_edges;
    // A run of nearest reveals can cross the fling threshold while
    // advancing one row at a time inside the quiet interval.
    bool nearest = TAKE(&next.placement.nearest);
    bool reveal =
        (nearest && fabs(step) < height)
        || (same_landing && old->jump_buffer.some && old->jump_buffer.value.kind == JUMP_BUFFER_REVEAL);
    if (reveal && shift_at_edges && feedback_port_is(old->port, height, width, body)
        && !state_session_handler(self, id, EVENT_KIND_SCROLL).some) {
        next.jump_buffer = (struct jump_buffer_option){true, {.kind = JUMP_BUFFER_REVEAL}};
    } else if (!is_teleport && !same_landing) {
        next.jump_buffer = (struct jump_buffer_option){};
    } else if (shift_at_edges) {
        next.jump_buffer =
            (struct jump_buffer_option){true, {.kind = JUMP_BUFFER_SHIFT_AT_EDGES, .shift_at_edges = {true}}};
    } else {
        next.jump_buffer = (struct jump_buffer_option){true, {.kind = JUMP_BUFFER_FIXED}};
    }
    struct f64_x2 lead;
    if (!old->port.some || is_teleport || height <= 0.0) {
        lead = (struct f64_x2){{1.0, 1.0}};
    } else {
        struct f64_x2_option directional = lists_directional_lead(step, height);
        if (directional.some) {
            lead = directional.value;
        } else if (fabs(step) < 1.0) {
            // A stationary pane can hide a quarter of the list. Keep the settled
            // band [offset - H, offset + 2H] up to four live viewport heights.
            // Anchors and the quiet interval always use the actual port.
            if (step == 0. && !next.jump_buffer.some && free_edges && height > 0.
                && old->port.value.first != height && old->port.value.second == width
                && body_font_equal(old->port.value.third, body)) {
                double h = old->port.value.first;
                double above = old->lead_mult.at[0];
                double below = old->lead_mult.at[1];
                // A fling only extended one edge. Keep the symmetric part.
                double retained = h * fmin(above, (1. + below) / 2.);
                if (retained > height && 3. * retained <= 4. * height) {
                    double multiple = retained / height;
                    lead = (struct f64_x2){{multiple, 2. * multiple - 1.}};
                } else {
                    lead = (struct f64_x2){{1., 1.}};
                }
            } else {
                // Preserve directional lead on subsequent measurement passes.
                lead = old->lead_mult;
            }
        } else {
            lead = (struct f64_x2){{1.0, 1.0}};
        }
    }
    next.lead_mult = lead;
    struct state_state *state = mounted_state_as_ref(&self->state);
    struct mounted_region *region = &state->region.value;
    // The measurement of the rows, as the Rust closure `measure` does it. Each `?` leaves the block.
    struct size_index *index = geometry;
    bool measured = false;
    do {
        enum index_error ierr;
        if (!old->port.some)
            size_index_set_padding(index, leading, trailing);
        double previous_leading = size_index_leading(index);
        if (!feedback_port_is(old->port, height, width, body) || previous_leading != leading
            || size_index_trailing(index) != trailing || !shift_at_edges || is_teleport)
            next.opening_reserve = (struct u8_option){};
        struct anchor anchor;
        if (!size_index_capture_anchor(index, offset - previous_leading,
                                       old->port.some ? old->port.value.first : height,
                                       list_list_follow_anchor(old), &anchor, &ierr))
            break;
        if (report) {
            // The edit's rows were visible at an earlier offset. A new range
            // can arrive before the reader moves.
            if (offset != old->offset + previous_leading)
                (void)TAKE(&next.placement.shown);
        } else if (resized && !anchor.follows_end) {
            list_list_remember_rows(&next, index, offset - previous_leading);
        }
        size_index_set_padding(index, leading, trailing);
        // Two invalidations. At another width the mounted rows were laid out for the
        // old one, and their heights are discarded with the rest. At another body
        // they are laid out at the new body already: every height the list holds
        // becomes an estimate, and the mounted rows are measured before they leave.
        bool new_width = !old->port.some || old->port.value.second != width;
        bool new_body = old->port.some && !body_font_equal(old->port.value.third, body);
        struct size_f64_pair_option reading = list_list_read_section(&next, index, offset - previous_leading);
        if (new_width || new_body) {
            if (!list_list_invalidate(&next, index, &ierr))
                break;
        }
        if (!new_width) {
            bool failed = false;
            EACH (m, *old->mounted) {
                if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW)
                    continue;
                size_t i = m->child.row;
                struct slot_id slot = m->slot.value;
                struct f32_x4_option frame = core_session_reader_frame(&self->core, slot);
                double frame_size = frame.value.at[3];
                struct f64_option section = list_list_measure_section(&next, &self->core, i, slot);
                double size = section.some ? section.value : frame_size;
                struct measurement_token_option token = size_index_measurement_token_at(index, i);
                bool changed_height;
                if (!size_index_set_measured_height_at(index, i, token.value, size, &changed_height, &ierr)) {
                    failed = true;
                    break;
                }
                measured_reads_record(&next.measured_reads, i, m->facts->reads);
                const struct slice *key = &list_list_row(old, i)->identity;
                if (size == 0. && !zeroes_contains(zeroes, *key))
                    zeroes_insert(zeroes, *key);
                else if (size > 0. && zeroes_contains(zeroes, *key))
                    zeroes_remove(zeroes, *key);
            }
            if (failed)
                break;
        }
        double inside = 0.;
        if (reading.some)
            inside = list_list_moved_inside(old, reading.value, height,
                                            list_list_section(&next, reading.value.first));
        core_plan_placement_placement_move_section(&next.placement, inside);
        double at = offset - previous_leading;
        struct placement_restored restored;
        if (!list_list_restore_edit(&next, index, at, height, &anchor, feedback_resolve_some, nullptr,
                                    &restored, &ierr))
            break;
        if (inside != 0. && !next.placement.shown.some) {
            double shift = restored.shift + inside;
            double moved = feedback_clamp(at + shift, -leading, size_index_max_offset(index, height));
            restored = placement_restored_moved(moved, shift);
        }
        if (!anchor.follows_end && offset <= previous_leading) {
            next.offset = fmin(fmax(offset, 0.0) - leading, size_index_max_offset(index, height));
        } else if (target.kind == WINDOW_TARGET_NATIVE_END) {
            // Use the restored row to select the next window. Sending its
            // displacement to AppKit would override the end on release.
            next.offset = restored.offset;
        } else {
            list_list_apply_anchor(&next, restored);
        }
        if (report) {
            next.observed_offset = fmax(next.offset + leading, 0.);
            list_list_reach_goal(&next, index, height);
        }
        next.port = (struct f64_f64_body_font_triple_option){true, {height, width, body}};
        bool same_port = feedback_port_equal(old->port, next.port);
        next.retain_rows =
            same_port
            && (region->uikit ? free_edges && report
                                    && (next.jump_buffer.some || next.offset < height
                                        || next.offset + 2. * height > size_index_total_height(index))
                              : fabs(step) < 1. && old->retain_rows && !next.jump_buffer.some);
        // tall::ROWS is false on the hosts that decide the platform here (AppKit).
        if (!EXACT_HOST_APPKIT && !EXACT_ANDROID_CANVAS && region->uikit && same_port)
            next.passed = list_list_passed_row(&next, old, index, step, height);
        else
            next.passed = (struct size_option){};
        if (shift_at_edges && height > 0.) {
            // A first clip movement can exceed a viewport before the worker
            // replies. Borrow an eighth of the clipped buffer at an opening
            // edge only when it can hold at least one estimated row.
            if (!old->port.some && next.options.estimate <= height * APPKIT_OPENING_RESERVE) {
                struct size_option side = list_list_opening_side(&next, index, height);
                if (side.some) {
                    next.lead_mult.at[side.value] += APPKIT_OPENING_RESERVE;
                    if (state_session_handler(self, id, EVENT_KIND_SCROLL).some)
                        next.opening_reserve = (struct u8_option){true, (uint8_t)side.value};
                }
            } else if (feedback_port_equal(old->port, next.port) && fabs(step) >= 1.
                       && !next.jump_buffer.some) {
                bool reports = state_session_handler(self, id, EVENT_KIND_SCROLL).some;
                if (!old->jump_buffer.some)
                    list_list_appkit_scroll_lead(&next, index, old, step, reports);
                // When even the full forward lead cannot cover two steps,
                // reserve one in each direction if both fit. Include one
                // row of rounding before giving up the second step.
                double distance = fabs(step) / height;
                if (reports && next.options.estimate <= height * APPKIT_OPENING_RESERVE
                    && 2. * distance > 3.2 + next.options.estimate / height && 2. * distance <= 4.2) {
                    size_t ahead = step > 0.;
                    size_t back = 1 - ahead;
                    double *lead_mult = next.lead_mult.at;
                    lead_mult[back] = fmin(fmax(lead_mult[back], distance), 4.2 - distance);
                    lead_mult[ahead] = fmin(fmax(lead_mult[ahead], distance), 4.2 - lead_mult[back]);
                }
            }
        }
        if (!list_list_opening_extension(&next, index, height).some)
            next.opening_reserve = (struct u8_option){};
        next.remeasure = false;
        measured = true;
    } while (0);
    if (!measured) {
        *error = feedback_core_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
        return false;
    }
    struct u32_option refused_style = {};
    struct feedback_publish publish = {
        .plan = self->plan,
        .columns = state_state_columns(state),
        .styles = self->styles,
        .theme = state->theme.some ? &state->theme.value : nullptr,
        .descriptions = region->descriptions,
        .refused = &refused_style,
    };
    if (!region->kept_links.some) {
        *error = feedback_core_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
        return false;
    }
    struct rows_program program =
        rows_program_new(state, region->kept_links.value, mounted_region_program(region), region->positions,
                         feedback_publish_row, &publish);
    struct size_plan_value_map changes = {};
    struct image image = image_new(UINT32_MAX, state, changes);
    struct literal_baked *baked = self->styles ? self->styles->values(self->styles->self) : nullptr;
    const struct windows *windows = mounted_region_windows(region);
    struct feedback_stage stage = {
        .self = self,
        .state = state,
        .id = id,
        .old = old,
        .next = next,
        .armed = armed,
        .live = live,
        .height = height,
        .before = before,
        .handles_start = report && handles_start,
        .handles_end = report && handles_end,
        .program = program,
        .region = region,
        .windows = windows,
        .baked = baked,
        .image = image,
    };
    struct feedback_change_window_feedback_slice_list_triple result;
    struct core_verdict verdict;
    if (!core_session_turn_feedback_change_window_feedback_slice_list_triple(&self->core, feedback_turn,
                                                                             &stage, &result, &verdict)) {
        if (refused_style.some)
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE,
                .malformed_style = {refused_style.value}};
        else if (stage.diagnostic.some)
            *error = stage.diagnostic.value;
        else
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE, .core = verdict};
        return false;
    }
    struct feedback_change change = result.first;
    if (change.kind == FEEDBACK_CHANGE_WINDOWS) {
        struct state_state *installed = mounted_state_as_mut(&self->state);
        struct mounted_region *installed_region = &installed->region.value;
        if (change.windows.second.some)
            mounted_region_install_region(installed_region, change.windows.second.value);
        if (installed_region->program.kind != ANY_FOREST_PAYLOAD)
            UNREACHABLE("window registry");
        struct forest_payload *payload = installed_region->program.at;
        forest_changes_install(change.windows.first, &payload->windows);
    } else {
        struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
            state_session_window_mut(self, id);
        list_patch_install(change.window, window.value.first, window.value.second);
    }
    if (stage.tasks.some)
        mounted_state_as_mut(&self->state)->instance_timers = stage.tasks.value;
    if (stage.has_times) {
        struct state_state *installed = mounted_state_as_mut(&self->state);
        installed->live_times = stage.times;
        self->mounted.names = stage.times_names;
    }
    EXTEND(&self->journal, result.third);
    *out = result.second;
    return true;
}

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// feedback.rs:1339-1347
struct slot_id_slice_pair_option state_session_list_row(struct state_session *self, struct slot_id row) {
    struct layout_output_option output = core_session_layout_output(&self->core, row);
    if (!output.some || !output.value.parent.some)
        return (struct slot_id_slice_pair_option){};
    struct slot_id id = output.value.parent.value;
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct slot_id_slice_pair_option){};
    struct list_mounted *found = nullptr;
    EACH (m, *list->mounted) {
        if (m->slot.some && slot_id_equal(m->slot.value, row)) {
            found = m;
            break;
        }
    }
    if (!found || found->child.kind != CORE_PLAN_LIST_CHILD_ROW)
        return (struct slot_id_slice_pair_option){};
    struct slice_option key = size_index_held_key(list->index, found->child.row);
    if (!key.some)
        return (struct slot_id_slice_pair_option){};
    return (struct slot_id_slice_pair_option){true, {id, key.value}};
}
#endif

// feedback.rs:1351-1357
struct f64_option_option state_session_list_item_top(struct state_session *self, struct slot_id id,
                                                     struct slice ident) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct f64_option_option){};
    const struct size_index *index = list->index;
    struct size_option position = size_index_position(index, ident);
    if (!position.some)
        return (struct f64_option_option){true, {}};
    struct f64_option prefix = size_index_prefix(index, position.value);
    if (!prefix.some)
        return (struct f64_option_option){};
    return (struct f64_option_option){true, {true, prefix.value + size_index_leading(index)}};
}

// feedback.rs:1365-1382
static struct core_fault feedback_fault(const struct plan *plan, struct rows_failure failure,
                                        struct action_fault_u32_event_error_trap_option *diagnostic) {
    if (failure.kind == ROWS_FAILURE_FAULT)
        return failure.fault;
    struct core_fault fault = {.kind = trap_constraint(&failure.trap).some ? CORE_FAULT_INTEGER_OVERFLOW
                                                                           : CORE_FAULT_INVALID_PLAN};
    *diagnostic = (struct action_fault_u32_event_error_trap_option){
        true, settlement_region_refusal(plan, failure.trap)};
    return fault;
}
