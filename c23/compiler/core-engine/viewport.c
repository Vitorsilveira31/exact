// engine/core-engine/src/viewport.rs
#include "core-engine.h"
#include "development-viewport.h"
#include "publisher.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "drawing-run.h"
#endif

static struct verdict_arrival_option_pair core_engine_core_engine_resize_viewport_at(
    bool with_insets, bool drain, struct core_engine_core_engine *self, struct api_viewport viewport,
    struct i32_x4_option insets, struct arrival_option recorded);

#if EXACT_MATERIAL_TYPE
struct body_font core_engine_core_engine_window_font(struct core_engine_core_engine *self,
                                                     struct body_font plain);
#endif

// viewport.rs:21-23
struct safe_area_insets viewport_inset_points(struct i32_x4 edges) {
    return viewport_insets((struct f32_x4){{(float)edges.at[0] / 64.f, (float)edges.at[1] / 64.f,
                                            (float)edges.at[2] / 64.f, (float)edges.at[3] / 64.f}});
}

// viewport.rs:25-27
struct f32_x4 viewport_inset_edges(struct safe_area_insets s) {
    return (struct f32_x4){{s.top, s.right, s.bottom, s.left}};
}

// viewport.rs:29-36
struct safe_area_insets viewport_insets(struct f32_x4 arg0) {
    return (struct safe_area_insets){
        .top = arg0.at[0], .right = arg0.at[1], .bottom = arg0.at[2], .left = arg0.at[3]};
}

// viewport.rs:46-55
struct env_layout_env viewport_to_core_env(const struct viewport_sample *sample) {
    struct env_layout_env env = env_layout_env_default();
    env.safe_area = viewport_inset_edges(sample->safe_area);
    env.viewport = (struct f32_x2){{sample->width, sample->height}};
    env.regions = sample->regions;
    env.fold = sample->fold;
    env.keyboard_height = sample->keyboard_height;
    return env;
}

// viewport.rs:57-68
struct viewport_sample viewport_from_core_env(const struct env_layout_env *env, float font) {
    return (struct viewport_sample){
        .width = env->viewport.at[0],
        .height = env->viewport.at[1],
        .font = font,
        .safe_area = viewport_insets(env->safe_area),
        .regions = env->regions,
        .keyboard_height = env->keyboard_height,
        .fold = env->fold,
        .preferences = 0,
    };
}

#if EXACT_BUTTON_METRICS
// viewport.rs:97-120
enum verdict core_engine_core_engine_set_button_metrics(struct core_engine_core_engine *self,
                                                        struct button_metrics *next) {
    if (self->host.buttons && self->host.buttons->generation >= next->generation)
        return VERDICT_IDLE;
    if (self->session.some)
        core_engine_core_engine_drain(self);
    if (self->session.some) {
        struct core_verdict error = {};
        if (!state_session_replace_button_metrics(&self->session.value, SHARE(next), &error))
            return VERDICT_COMMIT_REFUSED;
        host_publication_changed(&self->view.status, true);
    }
    self->host.buttons = next;
    return VERDICT_ACCEPTED;
}
#endif

// viewport.rs:157-174
struct keyboard_policy_option core_engine_core_engine_keyboard_policy(struct core_engine_core_engine *self) {
    struct keyboard_policy_option_option *cached = &self->view.sites.keyboard_policy;
    if (cached->some)
        return cached->value;
    struct keyboard_policy_option policy = {};
    struct bindings_row *binding = nullptr;
    EACH (b, self->plan->bindings) {
        if (b->kind == BINDING_KIND_PROP && b->id == GENERATED_PROP_ID_INTERACTIVE_WIDGET) {
            binding = b;
            break;
        }
    }
    if (binding) {
        struct plan_value_option literal = computed_literal_value(self->plan, *binding);
        struct slice_option text = literal.some ? plan_value_as_str(&literal.value) : (struct slice_option){};
        if (text.some) {
            if (slice_is(text.value, "resizes-content"))
                policy = (struct keyboard_policy_option){true, KEYBOARD_POLICY_RESIZE_CONTENT};
            else if (slice_is(text.value, "resizes-visual"))
                policy = (struct keyboard_policy_option){true, KEYBOARD_POLICY_RESIZE_VISUAL};
            else if (slice_is(text.value, "overlays-content"))
                policy = (struct keyboard_policy_option){true, KEYBOARD_POLICY_OVERLAY};
        }
    }
    cached->some = true;
    cached->value = policy;
    return policy;
}

// viewport.rs:227-238
struct slot_id_option core_engine_core_engine_published_target(struct core_engine_core_engine *self,
                                                               uint64_t revision, uint32_t node,
                                                               uint32_t flags) {
    if (host_publication_dirty(&self->view.status) || host_publication_recovering(&self->view.status)
        || revision == 0)
        return (struct slot_id_option){};
#if EXACT_NATIVE
    const struct snapshot_snapshot *snapshot = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *snapshot = publisher_snapshot(&self->view.scene);
#endif
    const struct scene_item *item = snapshot_snapshot_item(snapshot, node);
    if (!item)
        return (struct slot_id_option){};
    if (snapshot->header.revision != revision || (item->node.flags & flags) == 0)
        return (struct slot_id_option){};
    if (!self->session.some)
        return (struct slot_id_option){};
    return state_session_shown_target(&self->session.value, &self->view.numbers, node, item->node.generation);
}

// viewport.rs:251-254
struct safe_area_insets_option core_engine_core_engine_scroll_padding(struct core_engine_core_engine *self,
                                                                      uint64_t revision, uint32_t node) {
    struct scroll_clearance_option clearance = core_engine_core_engine_scroll_clearance(self, revision, node);
    if (!clearance.some)
        return (struct safe_area_insets_option){};
    return (struct safe_area_insets_option){true, clearance.value.credit};
}

// viewport.rs:256-264
struct scroll_clearance_option core_engine_core_engine_scroll_clearance(struct core_engine_core_engine *self,
                                                                        uint64_t revision, uint32_t node) {
    struct navigation_clearance_option nav =
        core_engine_core_engine_navigation_clearance(self, revision, node);
    if (!nav.some)
        return (struct scroll_clearance_option){};
    return (struct scroll_clearance_option){true, {nav.value.padding, nav.value.credit}};
}

// viewport.rs:266-288
struct navigation_clearance_option core_engine_core_engine_navigation_clearance(
    struct core_engine_core_engine *self, uint64_t revision, uint32_t node) {
    struct slot_id_option target =
        core_engine_core_engine_published_target(self, revision, node, SCROLL_OWNERS);
    if (!target.some || !self->session.some)
        return (struct navigation_clearance_option){};
    const struct core_session *core = state_session_core(&self->session.value);
    const struct computed_style *style = core_session_computed_style(core, target.value);
    if (!style)
        return (struct navigation_clearance_option){};
    struct layout_driver *driver = core_session_layout_driver(core);
    if (!driver)
        return (struct navigation_clearance_option){};
    struct i32_x4_i32_option_x4_pair padding = driver->scroll_padding(driver->self, target.value);
    struct i32_x4 used = padding.first;
    struct i32_option_x4 limits = padding.second;
    struct i32_option_x4 direct = computed_style_window_inset_padding(style);
    struct f32_x4 safe = window_state_layout_env(&self->window).safe_area;
    struct f32_x4 credit = {};
    uint8_t edges = 0;
    for (size_t i = 0; i < 4; i++) {
        bool found = false;
        float value = 0.f;
        if (value_style_value_math_input(style->padding.at[i]).some) {
            found = limits.at[i].some;
            if (found) {
                int32_t limit = used.at[i] < limits.at[i].value ? used.at[i] : limits.at[i].value;
                value = (float)limit / 64.f;
            }
        } else {
            found = direct.at[i].some;
            if (found)
                value = fminf((float)direct.at[i].value / 64.f, safe.at[i]);
        }
        if (found) {
            edges |= (uint8_t)(1u << i);
            credit.at[i] = value;
        }
    }
    return (struct navigation_clearance_option){
        true, {viewport_inset_points(used), viewport_insets(credit), edges}};
}

static bool text_is_always(void *context, struct slice text) {
    (void)context;
    return slice_equal(slice_trim(text), TEXT("always"));
}

// viewport.rs:291-350
struct scroll_terms_option core_engine_core_engine_scroll_terms(struct core_engine_core_engine *self,
                                                                uint64_t revision, uint32_t node) {
    struct slot_id_option target = core_engine_core_engine_published_target(self, revision, node, SCROLLS);
    if (!target.some || !self->session.some)
        return (struct scroll_terms_option){};
    struct state_session *session = &self->session.value;
    struct env_layout_env env = window_state_layout_env(&self->window);
    struct owner_block_option document =
        owner_block_from_points(env.viewport.at[0], env.viewport.at[1], env.safe_area, true);
    if (!document.some)
        return (struct scroll_terms_option){};
    struct i32_x4_i32_x4_i64_i32_option_tuple_option observed =
        state_session_port_observation(session, target.value, document);
    if (!observed.some)
        return (struct scroll_terms_option){};
    struct i32_x4 overlap = observed.value.first;
    struct i32_x4 reach = observed.value.second;
    int64_t gap = observed.value.third;
    struct i32_option local = observed.value.fourth;
    // System clearance must not create travel on a clipped axis. Under
    // `always` UIKit adjusts every edge, so keep the full overlap.
    const struct computed_style *style =
        core_session_computed_style(state_session_core(session), target.value);
    bool clip_x = style && (style->overflow.at[0] == 1 || style->overflow.at[0] == 4);
    bool clip_y = style && (style->overflow.at[1] == 1 || style->overflow.at[1] == 4);
    if (clip_x || clip_y) {
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, target.value);
        struct set *carried = row.some ? properties_properties_carried(&row.value.properties) : nullptr;
        const struct scene_delta_text *text =
            carried ? carried_column_text(carried, GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT) : nullptr;
        bool always = text && scene_delta_text_with_str_bool(text, text_is_always, nullptr);
        if (clip_y && !always) {
            overlap.at[0] = 0;
            overlap.at[2] = 0;
        }
        if (clip_x && !always) {
            overlap.at[1] = 0;
            overlap.at[3] = 0;
        }
    }
    struct safe_area_insets keyboard = {};
    float height = local.some ? (float)local.value / 64.f : env.keyboard_height - env.keyboard_gap;
    if (height > 0.f) {
        // A route may retain its frame behind the keyboard. Only the
        // overlap still reaching the port needs a scrolling allowance.
        struct keyboard_policy_option policy = core_engine_core_engine_keyboard_policy(self);
        bool adjust = local.some;
        if (policy.some && policy.value == KEYBOARD_POLICY_OVERLAY)
            adjust = false;
        if (policy.some && policy.value == KEYBOARD_POLICY_RESIZE_VISUAL)
            adjust = true;
        if (adjust)
            keyboard.bottom = fmaxf(height - (float)gap / 64.f, 0.f);
    }
    return (struct scroll_terms_option){
        true, {viewport_inset_points(reach), viewport_inset_points(overlap), keyboard}};
}

// viewport.rs:375-382
enum verdict core_engine_core_engine_resize_viewport(bool with_insets, struct core_engine_core_engine *self,
                                                     struct api_viewport viewport,
                                                     struct i32_x4_option insets) {
    return core_engine_core_engine_resize_viewport_at(with_insets, true, self, viewport, insets,
                                                      (struct arrival_option){})
        .first;
}

#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
// viewport.rs:385-393
enum verdict core_engine_core_engine_resize_viewport_posted(struct core_engine_core_engine *self,
                                                            struct api_viewport viewport) {
    enum verdict verdict = core_engine_core_engine_resize_viewport_at(
        false, false, self, viewport, (struct i32_x4_option){}, (struct arrival_option){}).first;
    return verdict == VERDICT_IDLE ? VERDICT_ACCEPTED : verdict;
}
#endif

// viewport.rs:395-402
struct constraints_body_font_pair_option core_engine_core_engine_resize_inputs(
    struct core_engine_core_engine *self, struct api_viewport viewport) {
    struct constraints_body_font_pair_option sampled = {};
    enum layout_refusal_key key = {};
    if (!viewport_sample(viewport, &sampled, &key)) {
        self->log.resize_refused = (struct layout_refusal_key_option){true, key};
        return (struct constraints_body_font_pair_option){};
    }
#if EXACT_MATERIAL_TYPE
    if (sampled.some)
        sampled.value.second = core_engine_core_engine_window_font(self, sampled.value.second);
#endif
    return sampled;
}

// viewport.rs:404-414
enum verdict core_engine_core_engine_resize_error(struct core_engine_core_engine *self,
                                                  struct action_fault_u32_event_error_trap error) {
    if (error.kind != ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE) {
        core_engine_core_engine_explain_measure(self, error);
        return VERDICT_APP_REFUSED;
    }
    struct core_verdict e = error.core;
    core_engine_core_engine_explain_measure(self, error);
    if (e.kind == CORE_VERDICT_REFUSED && e.refused.kind == REFUSAL_CAUSE_FAULT
        && e.refused.fault.kind == CORE_FAULT_LAYOUT_REFUSED) {
        self->log.resize_refused = (struct layout_refusal_key_option){true, e.refused.fault.layout_refused};
    }
    return VERDICT_COMMIT_REFUSED;
}

// viewport.rs:416-442
void core_engine_core_engine_finish_resize(struct core_engine_core_engine *self, struct api_viewport viewport,
                                           struct constraints next, struct body_font body, bool changed,
                                           bool split) {
    if (self->session.some && (changed || split)) {
        if (self->window.points.some) {
            core_engine_core_engine_work_events(self);
            core_engine_core_engine_retire_clock_arm(self);
        }
        host_publication_changed(&self->view.status, split);
    }
#if EXACT_ENGINE_DEVELOPMENT
    if (self->inspect.dev)
        self->inspect.dev->viewport = viewport;
#endif
    if (self->window.points.some)
        self->window.points.value = (struct f32_x2){{viewport.width, viewport.height}};
    self->window.viewport = next;
    self->window.body = body;
}

// The turn change of a resize that sets the safe area; the context is the `struct i32_x4`.
static bool resize_set_safe_area(void *context, struct core_turn *turn, struct core_fault *error) {
    return core_turn_set_safe_area(turn, *(const struct i32_x4 *)context, error);
}

// The turn change of a resize that sets the layout environment; the context is the environment.
static bool resize_set_layout_env(void *context, struct core_turn *turn, struct core_fault *error) {
    return core_turn_set_layout_env(turn, *(const struct env_layout_env *)context, error);
}

// viewport.rs:444-567
static struct verdict_arrival_option_pair core_engine_core_engine_resize_viewport_at(
    bool with_insets, bool drain, struct core_engine_core_engine *self, struct api_viewport viewport,
    struct i32_x4_option insets, struct arrival_option recorded) {
    if (!with_insets) {
        if (drain)
            core_engine_core_engine_drain(self);
        self->log.resize_refused = (struct layout_refusal_key_option){};
    }
    struct constraints_body_font_pair_option sized = core_engine_core_engine_resize_inputs(self, viewport);
    if (!sized.some)
        return (struct verdict_arrival_option_pair){VERDICT_APP_REFUSED, {}};
    struct constraints next = sized.value.first;
    struct body_font body = sized.value.second;
    struct f32_x2 points = {{viewport.width, viewport.height}};
    bool viewport_changed =
        !constraints_equal(next, self->window.viewport) || !body_font_equal(body, self->window.body)
        || (self->window.points.some && !f32_x2_equal(&points, &self->window.points.value));
    if (!with_insets || (insets.some && i32_x4_equal(&insets.value, &self->window.insets)))
        insets = (struct i32_x4_option){};
    const struct core_plan_links *links = boot_admitted_links(&self->admitted);
    bool linked = links->styles && links->styles->insets;
    if (!viewport_changed && !insets.some && !recorded.some)
        return (struct verdict_arrival_option_pair){VERDICT_IDLE, {}};
    if (with_insets && drain)
        core_engine_core_engine_drain(self);
    bool published = false;
    struct f64_option live_now = recorded.some ? (struct f64_option){true, arrival_ms(recorded.value)}
                                               : core_engine_core_engine_read_live_now(self);
    bool width_changed = routing_width_class(next) != routing_width_class(self->window.viewport)
                         || routing_split_thresholds_crossed(self->plan, self->window.viewport, next);
    // An inspector uses the column rectangle even within one width class.
#if EXACT_HOST_APPKIT
    if (next.width != self->window.viewport.width && core_engine_core_engine_inspector_column(self).some)
        width_changed = true;
#endif
    if (self->session.some) {
        struct state_session *session = &self->session.value;
        if (live_now.some) {
            clock_arm_advance_to(session, live_now.value);
            state_session_set_change_key(session, live_now);
        }
        struct reader_projection reader = state_session_reader(session);
        uint64_t epoch = reader_projection_epoch(&reader);
        struct action_fault_u32_event_error_trap error = {};
        bool resized = true;
        if (insets.some && linked) {
            struct i32_x4 values = insets.value;
            resized = state_session_resize_sample_using(session, self->view.sites.roots, next, body, points,
                                                        resize_set_safe_area, &values, &error);
        } else if (viewport_changed && linked && self->window.env) {
            struct env_layout_env core_env = window_state_layout_env(&self->window);
            core_env.viewport = points;
            resized = state_session_resize_sample_using(session, self->view.sites.roots, next, body, points,
                                                        resize_set_layout_env, &core_env, &error);
        } else if (viewport_changed) {
            resized =
                state_session_resize_sample(session, self->view.sites.roots, next, body, points, &error);
        }
        state_session_set_change_key(session, (struct f64_option){});
        if (!resized)
            return (struct verdict_arrival_option_pair){core_engine_core_engine_resize_error(self, error),
                                                        {}};
        reader = state_session_reader(session);
        published = epoch != reader_projection_epoch(&reader)
                    || (insets.some && state_session_reads_safe_geometry(session));
        width_changed |= core_engine_core_engine_requests_changed(self);
        if (width_changed)
            core_engine_core_engine_reproject(self, window_state_split_geometry_at(&self->window, next));
    }
    core_engine_core_engine_finish_resize(self, viewport, next, body, viewport_changed || published,
                                          width_changed);
    if (insets.some)
        self->window.insets = insets.value;
    if (self->window.env) {
        struct boxed_env *boxed = self->window.env;
        boxed->env.viewport = points;
        boxed->font = viewport.font;
        if (insets.some)
            for (int i = 0; i < 4; i++)
                boxed->env.safe_area.at[i] = (float)insets.value.at[i] / 64.f;
    }
    struct arrival_option arrival = recorded;
    if (!arrival.some && live_now.some) {
        struct arrival converted = {};
        struct slice err = {};
        if (arrival_try_from_f64(live_now.value, &converted, &err))
            arrival = (struct arrival_option){true, converted};
    }
    if (viewport_changed || published || !self->session.some || recorded.some) {
#if EXACT_ENGINE_DEVELOPMENT
        if (drain && !with_insets) {
            struct api_write_list writes = {};
            enum verdict verdict = dev_present_authored(self, VERDICT_ACCEPTED, &writes);
            if (verdict != VERDICT_ACCEPTED)
                return (struct verdict_arrival_option_pair){verdict, arrival};
        }
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
        core_engine_core_engine_refresh_orientation(self);
#endif
        return (struct verdict_arrival_option_pair){VERDICT_ACCEPTED, arrival};
    }
    return (struct verdict_arrival_option_pair){VERDICT_IDLE, {}};
}
