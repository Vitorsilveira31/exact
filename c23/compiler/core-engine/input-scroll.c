// engine/core-engine/src/input_scroll.rs
#include "core-engine.h"

bool core_engine_core_engine_prepare_list_viewport(struct core_engine_core_engine *self, struct slot_id id,
                                                   bool placing, enum verdict *error);
struct u32_option core_engine_core_engine_swipe_toggle(struct state_session *session, struct slot_id id);

// input_scroll.rs:7-9
struct f64_option input_scroll_finite(struct slice field) {
    double n;
    if (!slice_f64(field, &n) || !isfinite(n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// Rust's `f64::clamp`.
static double scroll_clamp(double at, double low, double high) {
    if (at < low)
        return low;
    if (at > high)
        return high;
    return at;
}

// Rust's `flip` closure of `scroll`: where content continues to the left, distances count from its end.
static double scroll_flip(bool left, double maximum, double at) {
    return left ? maximum - at : at;
}

// Rust's `apply` closure of `scroll`: the offset that a motion gives, which must be finite.
static bool scroll_apply(struct scroll_motion motion, double old, double max, double *out,
                         enum verdict *error) {
    double at = 0.;
    if (motion.kind == SCROLL_MOTION_END)
        at = max;
    else if (motion.kind == SCROLL_MOTION_BY)
        at = old + motion.by;
    else if (motion.kind == SCROLL_MOTION_OFFSET)
        at = motion.offset;
    if (!isfinite(at)) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    *out = at;
    return true;
}

// Rust's `outcome` closure of `scroll`: a scroll end is owed when the scroll moved and the node's
// generation is known.
static struct scroll_outcome scroll_outcome_of(struct api_scroll_position position,
                                               struct u32_option generation, bool moved, bool prior_action) {
    struct scroll_outcome outcome = {.position = position};
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    if (generation.some && moved)
        outcome.scrollend = (struct u32_bool_pair_option){true, {generation.value, prior_action}};
#else
    (void)generation;
    (void)moved;
    (void)prior_action;
#endif
    return outcome;
}

#if EXACT_NATIVE
// Whether a parsed number is a whole number that fits in a u32.
static bool placed_whole(double n) {
    return n >= 0. && n <= (double)UINT32_MAX && (double)(uint32_t)n == n;
}
#endif

#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
// Rust's `settle` closure of `scroll_event`. An accepted delivery commits the scroll. A refusal after a
// write or after a commit drops the refusals logged since `refused_before`; any other refusal is the error.
static bool scroll_event_settle(struct core_engine_core_engine *engine, enum verdict verdict,
                                struct api_write_list *writes, size_t writes_before, size_t refused_before,
                                bool *committed, enum verdict *error) {
    if (verdict == VERDICT_ACCEPTED) {
        *committed = true;
    } else if (*committed || writes->count > writes_before) {
        if (engine->log.refused.count > refused_before)
            engine->log.refused.count = refused_before;
    } else {
        *error = verdict;
        return false;
    }
    return true;
}
#endif

// input_scroll.rs:190-203
bool core_engine_core_engine_prepare_list_viewport(struct core_engine_core_engine *self, struct slot_id id,
                                                   bool placing, enum verdict *error) {
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    struct state_session *session = &self->session.value;
    // Read the initial scrollTop before marking it as a reveal that supersedes the end.
    struct f64_window_target_pair_option preparation = state_session_window_preparation(session, id);
    if (placing) {
#if EXACT_HOST_APPKIT
        state_session_note_list_top(session, id);
#endif
        struct f64_window_target_pair_option listed = state_session_list_preparation(session, id);
        if (listed.some)
            preparation = listed;
    }
    if (preparation.some) {
        struct api_write_list writes = {};
        struct api_scroll_position_option ignored = {};
        if (!core_engine_core_engine_scroll_window(self, id, preparation.value.second,
                                                   preparation.value.first, &writes, &ignored, error))
            return false;
    }
    return true;
}

#if EXACT_NATIVE
// input_scroll.rs:252-274
bool core_engine_core_engine_place_lists(struct core_engine_core_engine *self, bool offer_end, bool *out,
                                         enum verdict *error) {
    if (!PLACEMENT_PLACES) {
        *out = false;
        return true;
    }
    if (!self->session.some || !self->view.places_lists.some) {
        // UIKit can leave the offset at zero even when no placement consumer is linked.
#if EXACT_IOS
        if (!core_engine_core_engine_prepare_list_viewports(self, error))
            return false;
#endif
        *out = false;
        return true;
    }
    struct state_session *session = &self->session.value;
    double pixel = self->view.places_lists.value;
    // A later list can refuse measurement. Issue no sequence until
    // every list in this projection has completed preparation.
    struct slot_id_list lists = state_session_virtualized_list_slots(session);
    EACH (id, lists) {
        if (!core_engine_core_engine_prepare_list_viewport(self, *id, true, error))
            return false;
    }
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    session = &self->session.value;
    bool moved = false;
    EACH (id, lists)
        moved |= state_session_publish_list(session, *id, pixel, offer_end);
    *out = moved;
    return true;
}

// input_scroll.rs:292-338
// A host's answer to a list's placement request, as `sequence epoch run applied offset cancelled`.
enum verdict core_engine_core_engine_placed(struct core_engine_core_engine *self,
                                            struct scene_observation record, struct slice text) {
    if (!self->view.places_lists.some)
        return VERDICT_DROPPED;
    // Each field is read as `finite` reads it: a missing or non-finite field is None.
    struct slice_list fields = slice_split(text, TEXT(" "));
    struct f64_option values[6] = {};
    uint32_t at = 0;
    for (int i = 0; i < 6 && at < fields.count; i++)
        values[i] = input_scroll_finite(fields.at[at++]);
    for (int i = 0; i < 6; i++) {
        if (!values[i].some)
            return VERDICT_DROPPED;
    }
    double sequence = values[0].value, epoch = values[1].value, run = values[2].value;
    double applied = values[3].value, offset = values[4].value, cancelled = values[5].value;
    if (!placed_whole(sequence) || !placed_whole(epoch) || !placed_whole(run)
        || (cancelled != 0. && cancelled != 1.))
        return VERDICT_DROPPED;
    struct ack reply = {
        .sequence = (uint32_t)sequence,
        .epoch = (uint32_t)epoch,
        .run = (uint32_t)run,
        .applied = applied,
        .offset = offset,
        .cancelled = cancelled == 1.,
    };
    if (!self->session.some)
        return VERDICT_ENDED;
    struct state_session *session = &self->session.value;
    struct slot_id_option target =
        state_session_shown_target(session, &self->view.numbers, record.node, record.node_generation);
    if (!target.some)
        return VERDICT_DROPPED;
    struct ack restored = ack_restore_scene_total(reply, state_session_list_request(session, target.value));
    struct bool_f64_option_pair acked = state_session_acknowledge_list(session, target.value, restored);
    if (acked.first || acked.second.some)
        host_publication_changed(&self->view.status, false);
    if (acked.second.some) {
        struct api_write_list writes = {};
        struct api_scroll_position_option ignored = {};
        enum verdict refusal = VERDICT_ACCEPTED;
        struct window_target prepare = {.kind = WINDOW_TARGET_PREPARE};
        if (!core_engine_core_engine_scroll_window(self, target.value, prepare, acked.second.value, &writes,
                                                   &ignored, &refusal))
            return refusal;
    }
    return VERDICT_ACCEPTED;
}
#endif

// input_scroll.rs:367-372
// The action that hears a row's swipe actions open and close.
struct u32_option core_engine_core_engine_swipe_toggle(struct state_session *session, struct slot_id id) {
    return state_session_handler(session, id, EVENT_KIND_TOGGLE);
}

// input_scroll.rs:376-386
// A scroll or edge action can retire the original row. Hostless input
// also checks that the target is still interactive before delivery.
struct slot_id_option core_engine_core_engine_rested_target(struct core_engine_core_engine *self,
                                                            uint32_t node, uint32_t generation,
                                                            bool hostless) {
    if (!self->session.some)
        return (struct slot_id_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option id = state_session_shown_target(session, &self->view.numbers, node, generation);
    if (!id.some)
        return (struct slot_id_option){};
    bool blocked = false;
    if (hostless) {
        struct reader_projection reader = state_session_reader(session);
        blocked = core_engine_core_engine_slot_inert(self, &reader, id.value)
                  || core_engine_core_engine_covers(self, id.value, node);
    }
    if (blocked)
        return (struct slot_id_option){};
    return id;
}

// input_scroll.rs:388-391
struct slot_id_option core_engine_core_engine_scrollend_target(struct core_engine_core_engine *self,
                                                               uint32_t node, uint32_t generation,
                                                               bool hostless) {
    struct slot_id_option id = core_engine_core_engine_rested_target(self, node, generation, hostless);
    if (!id.some || !self->session.some)
        return (struct slot_id_option){};
    if (!state_session_handler(&self->session.value, id.value, EVENT_KIND_SCROLLEND).some)
        return (struct slot_id_option){};
    return id;
}

// input_scroll.rs:393-432
bool core_engine_core_engine_scroll_event(struct core_engine_core_engine *self, uint32_t node,
                                          struct scroll_motion motion, struct api_write_list *writes,
                                          struct api_scroll_position_option *out, enum verdict *error) {
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    size_t writes_before = writes->count;
#endif
    struct scroll_outcome_option scrolled = {};
    if (!core_engine_core_engine_scroll(self, node, motion, (struct f64_bool_pair_option){}, writes,
                                        &scrolled, error))
        return false;
    if (!scrolled.some) {
        *out = (struct api_scroll_position_option){};
        return true;
    }
    struct scroll_outcome outcome = scrolled.value;
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    if (outcome.scrollend.some) {
        uint32_t generation = outcome.scrollend.value.first;
        bool committed = outcome.scrollend.value.second;
        size_t refused_before = self->log.refused.count;
        // Reopening a checkpoint must retain an earlier commit of this scroll.
        struct slot_id_option target = core_engine_core_engine_scrollend_target(self, node, generation, true);
        if (target.some) {
            enum verdict verdict = core_engine_core_engine_deliver_action(
                self, target.value, EVENT_KIND_SCROLLEND, (struct plan_value_option){}, writes);
            if (!scroll_event_settle(self, verdict, writes, writes_before, refused_before, &committed, error))
                return false;
        }
#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
        double offset = outcome.position.offset;
        enum verdict verdict =
            core_engine_core_engine_swipe_rested(self, node, generation, offset, true, writes);
        if (!scroll_event_settle(self, verdict, writes, writes_before, refused_before, &committed, error))
            return false;
#endif
    }
#endif
    *out = (struct api_scroll_position_option){true, outcome.position};
    return true;
}

// input_scroll.rs:434-681
bool core_engine_core_engine_scroll(struct core_engine_core_engine *self, uint32_t node,
                                    struct scroll_motion motion, struct f64_bool_pair_option native_range,
                                    struct api_write_list *writes, struct scroll_outcome_option *out,
                                    enum verdict *error) {
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    struct state_session *session = &self->session.value;
    struct f64_option native_maximum = {native_range.some, native_range.value.first};
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option resolved = node_numbers_resolve(&self->view.numbers, &reader, node);
    if (!resolved.some) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    struct slot_id id = resolved.value;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || site.value.first != SCENE_KIND_SCROLL) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    if (core_engine_core_engine_covers(self, id, node)) {
        *error = VERDICT_DROPPED;
        return false;
    }
#if EXACT_NATIVE
    if (self->view.covered_headers.count) {
        struct slot_id_list leaving = {};
        struct slot_id_option parent = {true, id};
        while (parent.some) {
            struct slot_id slot = parent.value;
            if (slot_id_set_remove(&self->view.covered_headers, slot))
                PUSH(&leaving, slot);
            struct text_node_option row = reader_projection_get(&reader, slot);
            parent = (struct slot_id_option){};
            if (row.some && row.value.layout.some)
                parent = row.value.layout.value.parent;
        }
        if (leaving.count) {
            struct core_verdict ignored = {};
            state_session_set_covered_headers(session, leaving, (struct slot_id_list){}, &ignored);
        }
    }
#endif
    // Handlers are site-static per mounted generation, so skip reader lookups without scrollend.
    struct u32_option scrollend_generation = {};
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    if (core_engine_core_engine_hostless_input(self)
        && (state_session_handler(session, id, EVENT_KIND_SCROLLEND).some
            || core_engine_core_engine_swipe_toggle(session, id).some)) {
        scrollend_generation = core_engine_core_engine_slot_generation(self, id);
        if (!scrollend_generation.some) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
    }
#endif

    struct f64_f64_pair_option observed = state_session_observed_window_position(session, id);
    if (observed.some) {
        double offset = observed.value.first;
        double maximum = observed.value.second;
        bool remeasures = state_session_window_remeasures(session, id);
        double at = 0.;
        if (!scroll_apply(motion, offset, maximum, &at, error))
            return false;
#if EXACT_NATIVE
        double reported = at;
#endif
        // A window that nobody reads may be reporting a prefetch hint.
        struct api_scroll_position_option native = {};
        if (native_maximum.some
            && (state_session_handler(session, id, EVENT_KIND_SCROLL).some
                || state_session_handler(session, id, EVENT_KIND_SCROLLEND).some
                || core_engine_core_engine_reads_scroll_metrics(self))) {
            native = (struct api_scroll_position_option){
                true, {scroll_clamp(at, 0., native_maximum.value), native_maximum.value}};
        }
        if (native.some)
            at = native.value.offset;
        // AppKit owns the clip while a gesture runs, so a host that cannot
        // place its rows keeps the clip through measurement. A settled jump
        // to the end can instead follow the final measurement, provided
        // the landing cannot request another page.
#if EXACT_NATIVE
        bool places = self->view.places_lists.some;
#else
        bool places = false;
#endif
        struct window_target target = {.kind = WINDOW_TARGET_ANCHOR};
        if (native_range.some && EXACT_HOST_APPKIT && native_range.value.first > 0.
            && at == native_range.value.first && !state_session_handler(session, id, EVENT_KIND_REACHEND).some
            && !state_session_handler(session, id, EVENT_KIND_REACHSTART).some) {
            target = (struct window_target){.kind = WINDOW_TARGET_NATIVE_END,
                                            .native_end = {native_range.value.second}};
        } else if (native_range.some && EXACT_HOST_APPKIT && !places) {
            target = (struct window_target){.kind = WINDOW_TARGET_NATIVE_CLIP};
        } else if (motion.kind == SCROLL_MOTION_END) {
            target = (struct window_target){.kind = WINDOW_TARGET_END};
        }
        struct f64_option shift = {};
        if (native.some)
            shift = state_session_list_shift(session, id);
        double drawn = 0.;
        // The listener sees the host clip. Only row selection includes
        // the displacement the host has yet to apply.
#if EXACT_NATIVE
        if (native_maximum.some && self->view.places_lists.some) {
            double clip = at;
            // A drag into added rows is above the gesture's own start.
            double from = EXACT_ANDROID_CANVAS ? reported : at;
            at = state_session_report_list(session, id, from, native_maximum.value, self->view.scroll_live,
                                           self->view.places_lists.value);
            drawn = at - clip;
        }
#endif
        if (remeasures && at > maximum && motion.kind != SCROLL_MOTION_END) {
            // Measure the current rows before clamping a jump to a stale extent.
            struct f64_f64_pair_option window = state_session_window_position(session, id);
            if (!window.some) {
                *error = VERDICT_APP_REFUSED;
                return false;
            }
            struct api_scroll_position_option ignored = {};
            if (!core_engine_core_engine_scroll_window(self, id,
                                                       (struct window_target){.kind = WINDOW_TARGET_ANCHOR},
                                                       window.value.first, writes, &ignored, error))
                return false;
            if (!self->session.some) {
                *error = VERDICT_ENDED;
                return false;
            }
            session = &self->session.value;
            struct f64_f64_pair_option measured = state_session_observed_window_position(session, id);
            if (!measured.some) {
                *error = VERDICT_APP_REFUSED;
                return false;
            }
            maximum = measured.value.second;
            if (!native_maximum.some) {
                if (!scroll_apply(motion, measured.value.first, maximum, &at, error))
                    return false;
            } else if (!isfinite(at)) {
                *error = VERDICT_APP_REFUSED;
                return false;
            }
        }
        struct api_scroll_position_option positioned = {};
        if (!core_engine_core_engine_scroll_window(self, id, target, scroll_clamp(at, 0., maximum), writes,
                                                   &positioned, error))
            return false;
        if (!positioned.some) {
            *out = (struct scroll_outcome_option){};
            return true;
        }
        struct api_scroll_position position = positioned.value;
        // The index settles a window of real rows. The host can travel
        // farther when it reserves space below the last one.
        struct api_scroll_position shown = native.some ? native.value : position;
        if (!self->session.some) {
            *error = VERDICT_ENDED;
            return false;
        }
        session = &self->session.value;
        // A reach action can move the reading row before the scroll
        // listener runs. Preserve the host's extra trailing travel.
        if (shift.some) {
            struct f64_option after = state_session_list_shift(session, id);
            if (after.some && after.value != shift.value) {
                shown.maximum = fmax(shown.maximum + position.maximum - maximum, 0.);
                shown.offset = scroll_clamp(shown.offset + (after.value - shift.value), 0., shown.maximum);
            }
        }
        if (shown.offset != position.offset) {
            state_session_observe_native_offset(session, id, shown.offset);
            publication_state_forget_frames(&self->view);
        }
        bool dispatched = false;
        if (!core_engine_core_engine_scroll_action(self, id, offset, shown, drawn,
                                                   (struct along){.kind = ALONG_COLUMN}, writes, &dispatched,
                                                   error))
            return false;
        *out = (struct scroll_outcome_option){
            true, scroll_outcome_of(position, scrollend_generation, shown.offset != offset, dispatched)};
        return true;
    }

    const struct core_session *core = state_session_core(session);
    struct layout_output_option layout = core_session_layout_output(core, id);
    if (!layout.some) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    struct extended_option extended = core_session_layout_extended(core, id);
    struct scroll_port port = layout_output_scroll_port(layout.value, extended);
    const struct computed_style *style = core_session_computed_style(core, id);
    if (!style) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    bool horizontal = computed_style_horizontal_scroll(style);
    double maximum = 0.;
    if (native_maximum.some) {
        maximum = native_maximum.value;
    } else if (extended.some && extended_scroll(&extended.value).some) {
        maximum = horizontal ? port.horizontal_maximum : port.maximum;
    } else {
        float client = horizontal ? port.width : port.height;
        int side = horizontal ? 1 : 2;
        double padding = 0.;
        const struct value_style_value *edge = &style->padding.at[side];
        if (edge->kind == VALUE_STYLE_VALUE_LENGTH)
            padding = (double)edge->length / 64.;
        double extent = core_engine_core_engine_children_end(session, id, &port, horizontal);
        maximum = fmax(extent + padding - (double)client, 0.);
    }
    // Hosts count from the left edge of the content. The engine keeps the distance from the
    // start, which is the right edge where the content continues to the left.
    bool left = horizontal && computed_style_scrolls_left(style);
    struct f64_f64_pair offsets = node_numbers_scroll_offsets(&self->view.numbers, id);
    double previous = offsets.first, last_reported = offsets.second;
    double next = 0.;
    if (!scroll_apply(motion, scroll_flip(left, maximum, previous), maximum, &next, error))
        return false;
    bool ends = motion.kind == SCROLL_MOTION_START || motion.kind == SCROLL_MOTION_END;
    if (ends)
        next = scroll_flip(left, maximum, next);
    double shown = scroll_clamp(next, 0.0, maximum);
    double offset = scroll_flip(left, maximum, shown);
    // A host can rest on the whole pixel after a fractional end.
    bool elastic = next < 0. || next >= maximum + 1.;
    double reported = offset;
    if (native_maximum.some && !horizontal && elastic
        && state_session_handler(session, id, EVENT_KIND_SCROLL).some)
        reported = next;
    node_numbers_remember_offsets(&self->view.numbers, id, offset, reported);
    if (previous != offset) {
        publication_state_forget_frames(&self->view);
        if (state_session_moves_visible_rows(session, id))
            host_publication_scrolled(&self->view.status, state_session_core(session));
    }
    struct api_scroll_position observed_position = {reported, maximum};
    struct along axis =
        horizontal ? (struct along){.kind = ALONG_ROW, .row = {left}} : (struct along){.kind = ALONG_COLUMN};
    bool prior_action = false;
    if (!core_engine_core_engine_scroll_action(self, id, last_reported, observed_position, 0., axis, writes,
                                               &prior_action, error))
        return false;
    struct api_scroll_position position = {shown, maximum};
    *out = (struct scroll_outcome_option){
        true, scroll_outcome_of(position, scrollend_generation, previous != offset, prior_action)};
    return true;
}
