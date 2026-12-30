// engine/core-engine/src/viewport.rs
#include "core-engine.h"

// The window insets of a placed resize: the edges of the content and of the screen, when given.
static struct f32_x4_option viewport_edges_option(struct safe_area_insets_option insets) {
    return insets.some ? (struct f32_x4_option){true, viewport_inset_edges(insets.value)}
                       : (struct f32_x4_option){};
}

// The report of a kept chain, which the layout of the viewport compares and publishes.
static struct native_report_option viewport_report_of(const struct native_snapshot *snapshot) {
    return (struct native_report_option){true, native_snapshot_report(snapshot)};
}

// viewport.rs:591-593
enum verdict core_engine_core_engine_resize_placed(struct core_engine_core_engine *self,
                                                   struct viewport_sample sample_in, float gap) {
    return core_engine_core_engine_resize_placed_at(self, sample_in, gap, (struct window_insets_option){},
                                                    (struct native_report_option){}, true);
}

// viewport.rs:605-615
enum verdict core_engine_core_engine_resize_native(struct core_engine_core_engine *self,
                                                   struct viewport_sample sample, float gap,
                                                   struct native_report bands) {
    if (!native_report_valid(bands))
        return VERDICT_APP_REFUSED;
    return core_engine_core_engine_resize_placed_at(self, sample, gap, (struct window_insets_option){},
                                                    (struct native_report_option){true, bands}, true);
}

// viewport.rs:617-803
enum verdict core_engine_core_engine_resize_placed_at(struct core_engine_core_engine *self,
                                                      struct viewport_sample sample_in, float gap,
                                                      struct window_insets_option window,
                                                      struct native_report_option document,
                                                      bool reports_keyboard) {
    self->log.resize_refused = (struct layout_refusal_key_option){};
    struct slice error = {};
    if (!isfinite(gap) || gap < 0.f || !viewport_sample_validate(&sample_in, &error))
        return VERDICT_APP_REFUSED;
    struct api_viewport viewport = viewport_sample_viewport(&sample_in);
    struct constraints_body_font_pair_option inputs = core_engine_core_engine_resize_inputs(self, viewport);
    if (!inputs.some)
        return VERDICT_APP_REFUSED;
    struct constraints next = inputs.value.first;
    struct body_font body = inputs.value.second;
    struct env_layout_env core_env = viewport_to_core_env(&sample_in);
    core_env.keyboard_gap = fminf(gap, sample_in.keyboard_height);
    struct i32_x4_option insets_units = env_layout_env_safe_area_units(&core_env);
    if (!insets_units.some)
        return VERDICT_APP_REFUSED;
    struct i32_x4 next_insets = insets_units.value;
    struct env_layout_env prev_env = window_state_layout_env(&self->window);
    if (window.some) {
        core_env.window_content = viewport_edges_option(window.value.content);
        core_env.screen = viewport_edges_option(window.value.screen);
        if (!env_layout_env_validate(&core_env, &error))
            return VERDICT_APP_REFUSED;
    } else {
        core_env.window_content = prev_env.window_content;
        core_env.screen = prev_env.screen;
    }
    // Keep one immutable answer through layout and publication. Updates to
    // unrelated viewport facts (for example a keyboard event) retain it.
    const struct native_snapshot *previous = nullptr;
    if (self->window.env && self->window.env->chain.some)
        previous = &self->window.env->chain.value;
    struct native_report_option bands = {};
    if (window.some || document.some) {
        if (document.some && document.value.bands.count)
            bands = document;
    } else if (previous) {
        bands = viewport_report_of(previous);
    }
    struct native_report_option previous_report =
        previous ? viewport_report_of(previous) : (struct native_report_option){};
    bool chain_changed = !native_report_option_equal(previous_report, bands);
    bool had_keyboard = self->window.env && self->window.env->keyboard_reported;
    bool keyboard_reported = had_keyboard;
    if (!keyboard_reported && reports_keyboard) {
        keyboard_reported = self->session.some ? state_session_reads_keyboard_geometry(&self->session.value)
                                               : state_geometry_geometry_keyboard(self->plan);
    }
    bool keyboard_changed = keyboard_reported
                            && (!had_keyboard || core_env.keyboard_height != prev_env.keyboard_height
                                || core_env.keyboard_gap != prev_env.keyboard_gap);
    struct native_snapshot_option chain = {};
    if (chain_changed) {
        if (bands.some)
            chain = native_report_snapshot(bands.value);
    } else if (previous) {
        chain = (struct native_snapshot_option){true, native_snapshot_clone(previous)};
    }
    struct f32_x2 points = {{sample_in.width, sample_in.height}};
    bool viewport_changed =
        !constraints_equal(next, self->window.viewport) || !body_font_equal(body, self->window.body)
        || (self->window.points.some && !f32_x2_equal(&points, &self->window.points.value));
    bool env_changed = !env_layout_env_equal(&core_env, &prev_env)
                       || !i32_x4_equal(&next_insets, &self->window.insets)
                       || sample_in.preferences != window_state_preferences(&self->window);
    struct viewport_geometry next_split_geom =
        routing_viewport_geometry_from_fold(next, &core_env.fold, sample_in.preferences);
    struct viewport_geometry prev_split_geom = window_state_split_geometry(&self->window);
    bool split_changed = !viewport_geometry_equal(next_split_geom, prev_split_geom)
                         || routing_width_class(next) != routing_width_class(self->window.viewport)
                         || routing_split_thresholds_crossed(self->plan, self->window.viewport, next);
    if (!viewport_changed && !env_changed && !split_changed) {
        if (!chain_changed && !keyboard_changed)
            return VERDICT_IDLE;
        // An ancestor can move without changing any layout constraints.
        if (self->window.env) {
            core_engine_core_engine_drain(self);
            self->window.env->chain = chain;
            self->window.env->keyboard_reported = keyboard_reported;
            if (keyboard_changed
                || (self->session.some && state_session_reads_native_chain(&self->session.value))) {
                host_publication_changed(&self->view.status, false);
                return VERDICT_ACCEPTED;
            }
            return VERDICT_IDLE;
        }
    }
    core_engine_core_engine_drain(self);
    const struct core_plan_links *links = boot_admitted_links(&self->admitted);
    bool linked_env = links->styles && links->styles->insets;
    bool published = false;
    struct f64_option live_now = core_engine_core_engine_read_live_now(self);
    if (self->session.some) {
        struct state_session *session = &self->session.value;
        if (live_now.some) {
            clock_arm_advance_to(session, live_now.value);
            state_session_set_change_key(session, live_now);
        }
        struct reader_projection reader = state_session_reader(session);
        uint64_t epoch = reader_projection_epoch(&reader);
        struct core_data_viewport_sample vp_sample = core_data_viewport_sample_from_env(&core_env);
        vp_sample.preferences = sample_in.preferences;
        struct action_fault_u32_event_error_trap resize_error = {};
        bool resized = state_session_resize_env_sample(
            session, self->view.sites.roots, next, body, vp_sample,
            linked_env ? (struct env_layout_env_option){true, core_env} : (struct env_layout_env_option){},
            (struct viewport_geometry_option){true, next_split_geom}, &resize_error);
        state_session_set_change_key(session, (struct f64_option){});
        if (!resized)
            return core_engine_core_engine_resize_error(self, resize_error);
        reader = state_session_reader(session);
        bool safe_or_regions_changed = !f32_x4_equal(&core_env.safe_area, &prev_env.safe_area)
                                       || !layout_regions_equal(&core_env.regions, &prev_env.regions);
        published = epoch != reader_projection_epoch(&reader) || keyboard_changed
                    || (state_session_reads_native_chain(session) && chain_changed)
                    || (safe_or_regions_changed && state_session_reads_safe_geometry(session));
        split_changed |= core_engine_core_engine_requests_changed(self);
        if (split_changed)
            core_engine_core_engine_reproject(self, next_split_geom);
    }
    core_engine_core_engine_finish_resize(self, viewport, next, body, viewport_changed || published,
                                          split_changed);
    self->window.insets = next_insets;
    struct env_viewport_fold default_fold = env_viewport_fold_continuous();
    if (chain.some || keyboard_reported || core_env.window_content.some || core_env.screen.some
        || core_env.regions.present
        || (self->window.points.some
            && !safe_area_insets_equal(sample_in.safe_area, viewport_inset_points(next_insets)))
        || !env_viewport_fold_equal(&core_env.fold, &default_fold) || core_env.keyboard_height != 0.f
        || sample_in.preferences != 0 || self->window.env) {
        float announced_keyboard = self->window.env ? self->window.env->announced_keyboard : 0.f;
        self->window.env = BOX((struct boxed_env){
            .chain = chain,
            .keyboard_reported = keyboard_reported,
            .announced_keyboard = announced_keyboard,
            .env = core_env,
            .preferences = sample_in.preferences,
            .font = sample_in.font,
        });
    }
    if (viewport_changed || published || split_changed || !self->session.some) {
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
        core_engine_core_engine_refresh_orientation(self);
#endif
        return VERDICT_ACCEPTED;
    }
    return VERDICT_IDLE;
}

// viewport.rs:806-812
struct viewport_sample core_engine_core_engine_viewport_sample(struct core_engine_core_engine *self) {
    struct env_layout_env env = window_state_layout_env(&self->window);
    struct viewport_sample sample = viewport_from_core_env(&env, window_state_font_points(&self->window));
    sample.preferences = window_state_preferences(&self->window);
    return sample;
}

// viewport.rs:848-856
bool core_engine_core_engine_reads_native_hierarchy(struct core_engine_core_engine *self, bool routed) {
    if (routed && !self->plan->router.some)
        return false;
    if (!self->session.some)
        return geometry_hierarchy(self->plan);
    return state_session_reads_native_hierarchy(&self->session.value);
}

#if EXACT_NATIVE
// viewport.rs:860-875
bool core_engine_core_engine_viewport_cover(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return native_tables_opening_viewport_cover(self->plan);
    struct state_session *session = &self->session.value;
    // The host fits an opened route before taking its first scene.
    const struct slot_id *root = FIRST(self->view.sites.roots);
    if (!root)
        return false;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, *root);
    if (!row.some)
        return false;
    struct set *set = properties_properties_carried(&row.value.properties);
    if (!set)
        return false;
    const struct scene_delta_text *word = carried_column_text(set, GENERATED_PROP_ID_VIEWPORT_FIT);
    return word && slice_is(word->value, "cover");
}
#endif

// viewport.rs:878-882
uint64_t core_engine_core_engine_viewport_layout_pass(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return 0;
    struct reader_projection reader = state_session_reader(&self->session.value);
    return reader_projection_epoch(&reader);
}

// viewport.rs:896-898
struct schema_text_text_style viewport_measure_style(void) {
    return schema_text_text_style_initial();
}

// viewport.rs:903-905
struct paragraph viewport_measure_paragraph(struct schema_text_text_style strut) {
    return paragraph_initial(strut);
}

// viewport.rs:908-913
enum hyphens viewport_paragraph_hyphens(uint8_t value) {
    struct hyphens_option wire = value ? hyphens_from_wire((uint8_t)(value - 1)) : (struct hyphens_option){};
    return wire.some ? wire.value : HYPHENS_MANUAL;
}

// viewport.rs:916-925
enum white_space viewport_compact_white_space(uint8_t value) {
    switch (value) {
    case 1:
        return WHITE_SPACE_NOWRAP;
    case 2:
        return WHITE_SPACE_PRE;
    case 3:
        return WHITE_SPACE_PRE_WRAP;
    case 4:
        return WHITE_SPACE_PRE_LINE;
    default:
        return WHITE_SPACE_NORMAL;
    }
}

// viewport.rs:928-940
enum white_space viewport_text_white_space(bool field, bool markdown, enum white_space authored) {
    if ((field && !white_space_preserves(authored)) || (markdown && authored == WHITE_SPACE_NORMAL))
        return WHITE_SPACE_PRE_WRAP;
    return authored;
}
