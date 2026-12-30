// engine/core-engine/src/state.rs
#include "core-engine.h"

static struct api_turn_list turn_log_with_held(const struct turn_log *self, const struct plan *plan,
                                               struct api_turn_list turns);

// state.rs:30-38
struct dialog_command_list state_take_commands_dialog_command(
    struct acknowledgement_dialog_command_list_pair_option *flight, struct acknowledgement shown) {
    if (!flight->some || !acknowledgement_equal(flight->value.first, shown))
        return (struct dialog_command_list){};
    return TAKE(flight).value.second;
}

// state.rs:30-38
struct host_command_list state_take_commands_host_command(
    struct acknowledgement_host_command_list_pair_option *flight, struct acknowledgement shown) {
    if (!flight->some || !acknowledgement_equal(flight->value.first, shown))
        return (struct host_command_list){};
    return TAKE(flight).value.second;
}

// state.rs:116-125
struct window_state window_state_new(struct constraints viewport, struct body_font body,
                                     struct f32_x2_option points) {
    return (struct window_state){
        .viewport = viewport,
        .body = body,
        .points = points,
        .is_primary = true,
    };
}

// state.rs:151-165
struct env_layout_env window_state_layout_env(const struct window_state *self) {
    if (self->env)
        return self->env->env;
    struct f32_x2 points = {{(float)self->viewport.width / 64.0f, (float)self->viewport.height / 64.0f}};
    if (self->points.some)
        points = self->points.value;
    struct env_layout_env env = env_layout_env_default();
    for (int i = 0; i < 4; i++)
        env.safe_area.at[i] = (float)self->insets.at[i] / 64.0f;
    env.viewport = points;
    return env;
}

// state.rs:167-169
uint32_t window_state_preferences(const struct window_state *self) {
    return self->env ? self->env->preferences : 0;
}

// state.rs:171-175
float window_state_font_points(const struct window_state *self) {
    return self->env ? self->env->font : body_font_points(self->body);
}

// state.rs:177-180
const struct env_viewport_fold *window_state_fold(const struct window_state *self) {
    if (self->env)
        return &self->env->env.fold;
    return BOX(env_viewport_fold_continuous());
}

// state.rs:182-184
struct viewport_geometry window_state_split_geometry(const struct window_state *self) {
    return window_state_split_geometry_at(self, self->viewport);
}

// state.rs:186-188
struct viewport_geometry window_state_split_geometry_at(const struct window_state *self,
                                                        struct constraints viewport) {
    return routing_viewport_geometry_from_fold(viewport, window_state_fold(self),
                                               window_state_preferences(self));
}

// state.rs:235-263
struct host_config host_config_new(struct f32_x3 (*measure)(void *context, const struct text_request *),
                                   void *context, size_t column) {
    struct host_config config = {
        .facts = nullptr,
        .measure = measure,
        .measure_context = context,
#if EXACT_HOST_APPKIT
        .text_scale = BOX(1.0f),
#endif
        .column = column,
#if EXACT_BUTTON_METRICS
        .buttons = nullptr,
#endif
        .native_button_sizing = false,
    };
#if EXACT_APPLE && !EXACT_HOST_APPKIT
    config.display_scale = 1.0f;
#endif
    return config;
}

#if EXACT_HOST_APPKIT
// The measure of a host with a text scale: each width rounds up to the window's pixel grid.
struct host_scaled_measure {
    struct f32_x3 (*measure)(void *context, const struct text_request *);
    void *context;
    float *scale;
};

static struct f32_x3 host_scaled_measure_call(void *context, const struct text_request *request) {
    struct host_scaled_measure *scaled = context;
    struct f32_x3 metrics = scaled->measure(scaled->context, request);
    float factor = *scaled->scale;
    metrics.at[0] = ceilf(metrics.at[0] * factor) / factor;
    return metrics;
}
#endif

#if EXACT_MARKDOWN_RUNS && !EXACT_INLINE_ATOMS
// With inline atoms, open installs the reader shared by layout and scene publication.
static struct owned_text_run_list host_markdown_runs([[maybe_unused]] void *context, struct slice text,
                                                     const struct computed_style *style,
                                                     [[maybe_unused]] const struct atom_source *atoms) {
    return markdown_runs(text, style);
}
#endif

// state.rs:289-353
struct session_inputs host_config_session_inputs(struct host_config *self, uint64_t scene_session,
                                                 const struct window_state *window) {
    struct session_inputs_option column = session_inputs_with_column(scene_session, self->column);
    if (!column.some)
        panic(TEXT("kernel font column"));
    struct session_inputs inputs = column.value;
#if EXACT_MARKDOWN_LABELS && !EXACT_INLINE_ATOMS
    inputs.markdown_runs = host_markdown_runs;
#endif
#if EXACT_HOST_APPKIT
    inputs.measure = host_scaled_measure_call;
    struct host_scaled_measure scaled = {self->measure, self->measure_context, SHARE(self->text_scale)};
    inputs.measure_context = BOX(scaled);
#else
    inputs.measure = self->measure;
    inputs.measure_context = self->measure_context;
#endif
    inputs.body = window->body;
    inputs.viewport_points = window->points;
    inputs.insets = window->insets;
    inputs.layout_env = window->env ? (struct env_layout_env_option){true, window->env->env}
                                    : (struct env_layout_env_option){};
    inputs.viewport_preferences = window_state_preferences(window);
#if EXACT_BUTTON_METRICS
    inputs.buttons = SHARE(self->buttons);
#endif
#if EXACT_SWITCH_CONTROL
    inputs.switch_size = self->switch_size;
#endif
    inputs.native_button_sizing = self->native_button_sizing;
    inputs.border_grid = self->border_grid;
#if EXACT_APPLE
#if EXACT_HOST_APPKIT
    inputs.pixels = SHARE(self->text_scale);
#else
    inputs.pixels = BOX(self->display_scale);
#endif
#endif
#if EXACT_TIER2_TEXT
    if (self->tier2_driver.some) {
#if EXACT_MARKDOWN_RUNS && !EXACT_INLINE_ATOMS
        inputs.markdown_runs = host_markdown_runs;
#endif
        tier2_driver_hook_apply(&self->tier2_driver.value, &inputs);
    }
#endif
    return inputs;
}

// state.rs:391-393
double turn_log_frame_ms(const struct turn_log *self) {
    return self->frames ? self->frames->interval_ms : 0.0;
}

// state.rs:396-398
uint64_t turn_log_forgotten(const struct turn_log *self) {
    return self->turns.count ? self->turns.at[0].index : 0;
}

// state.rs:400-402
uint64_t turn_log_next_index(const struct turn_log *self) {
    return turn_log_forgotten(self) + self->turns.count;
}

// state.rs:404-416
struct api_turn_list turn_log_since(const struct turn_log *self, const struct plan *_plan, uint64_t from) {
    uint64_t first = turn_log_forgotten(self);
    from = from > first ? from - first : 0;
    struct api_turn_list kept = {};
    if (from <= self->turns.count)
        kept = api_turn_list_clone(SUBLIST(self->turns, from, self->turns.count));
    if (REFRESHES)
        return turn_log_with_held(self, _plan, kept);
    return kept;
}

// state.rs:419-430
static struct api_turn_list turn_log_with_held(const struct turn_log *self, const struct plan *plan,
                                               struct api_turn_list turns) {
    const struct state_frames *frames = self->frames;
    if (!frames)
        return turns;
    EACH (turn, turns) {
        const struct u64_u32_plan_value_pair_list_pair *held = nullptr;
        EACH (pair, frames->held) {
            if (pair->first == turn->index) {
                held = pair;
                break;
            }
        }
        if (held) {
            EACH (entry, held->second)
                PUSH(&turn->writes, journal_write(plan, entry->first, &entry->second));
        }
    }
    return turns;
}

// state.rs:432-445
uint64_t turn_log_forget(struct turn_log *self, uint64_t before) {
    uint64_t kept = self->turns.count ? self->turns.count - 1 : 0;
    uint64_t drop = turn_log_forgotten(self);
    drop = before > drop ? before - drop : 0;
    if (drop > kept)
        drop = kept;
    REMOVE(&self->turns, 0, drop);
    uint64_t forgotten = turn_log_forgotten(self);
    RETAIN(at, &self->refused, at->first >= forgotten);
    if (self->frames)
        RETAIN(at, &self->frames->held, at->first >= forgotten);
    return forgotten;
}

// state.rs:447-453
const struct refusal_reason *turn_log_reason(const struct turn_log *self, uint64_t turn) {
    uint32_t low = 0, high = self->refused.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        uint64_t at = self->refused.at[mid].first;
        if (at == turn)
            return &self->refused.at[mid].second;
        if (at < turn)
            low = mid + 1;
        else
            high = mid;
    }
    return nullptr;
}

// state.rs:455-457
struct slice_option turn_log_refusal(const struct turn_log *self, uint64_t turn) {
    const struct refusal_reason *reason = turn_log_reason(self, turn);
    if (!reason)
        return (struct slice_option){};
    return (struct slice_option){true, refusal_reason_key(reason)};
}

// state.rs:459-464
const struct action_refusal *turn_log_action_refusal(const struct turn_log *self, uint64_t turn) {
    const struct refusal_reason *reason = turn_log_reason(self, turn);
    if (reason && reason->kind == REFUSAL_REASON_ACTION)
        return &reason->action;
    return nullptr;
}

// state.rs:489-498
struct f64_option clock_state_cutoff(const struct clock_state *self, struct deadline first,
                                     struct f64_option by_ms) {
    struct f64_size_pair_option seek = clock_state_authored_seek(self);
    double end;
    if (seek.some)
        end = seek.value.first;
    else if (by_ms.some)
        end = first.now_ms + by_ms.value;
    else
        end = fmax(first.at_ms, first.now_ms);
    if (first.now_ms <= end && end <= MAX_CLOCK)
        return (struct f64_option){true, end};
    return (struct f64_option){};
}

// state.rs:500-505
struct f64_size_pair_option clock_state_authored_seek(const struct clock_state *self) {
#if EXACT_ENGINE_DEVELOPMENT
    return self->seek;
#else
    (void)self;
    return (struct f64_size_pair_option){};
#endif
}

// state.rs:578-587
bool publication_state_project(struct publication_state *self, const struct core_plan_paint_reader *core,
                               struct helpers_projection_node_numbers_pair *out, struct slice *error) {
    struct node_numbers numbers = node_numbers_clone(&self->numbers);
    struct helpers_projection projection = {};
    if (!publication_sites_project(&self->sites, core, &self->entries, &numbers, &projection, error))
        return false;
    *out = (struct helpers_projection_node_numbers_pair){projection, numbers};
    return true;
}
