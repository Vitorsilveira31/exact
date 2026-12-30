// apple/src/lib.rs
#include "session-product.h"
#include "../base/host.h"

// lib.rs:97-101
// The milliseconds the source of request `x` allows, or 0.
uint32_t apple_request_limit(struct loaded_loaded_core_engine_core_engine_callback *loaded,
                             const struct exchange *x) {
    const struct data_capability *asker = loader_loader_data_capability_asker(&loaded->loader, x);
    if (!asker)
        return 0;
    struct u32_option limit = core_engine_core_engine_request_limit(&loaded->engine, asker);
    return limit.some ? limit.value : 0;
}

#if APPLE_SESSION_TIER2_TEXT && EXACT_CORE_PRODUCT && EXACT_TIER2_TEXT
// lib.rs:259-261
struct loaded_loaded_core_engine_core_engine_callback *session_state_core_engine_core_engine_engine_ref(
    struct session_state_core_engine_core_engine *self) {
    return self->engine.some ? &self->engine.value : nullptr;
}
#endif

// lib.rs:284-291
// Advance the session's live `Loaded` monotonic clock lazily (`LLP 1240.001` D3). Only linked by
// transport callers (`carrier.rs` / `captured.rs`), costing `hello` 0 B (`P9`).
void session_state_core_engine_core_engine_advance_live_clock(
    struct session_state_core_engine_core_engine *self) {
    int64_t now = clock_monotonic();
    if (!self->clock_origin.some)
        self->clock_origin = (struct i64_option){true, now};
    if (self->engine.some && now >= self->clock_origin.value)
        loaded_loaded_core_engine_core_engine_callback_set_now(
            &self->engine.value, (uint64_t)(now - self->clock_origin.value) / 1000000);
}

// lib.rs:297-316
bool session_state_core_engine_core_engine_resolve_uptime_anchor(
    struct session_state_core_engine_core_engine *self, double (*sample)(void *context), void *context,
    double engine_now, double *out, struct slice *error) {
    double live;
    if (!apple_validate_live_clock_sample(sample(context), &live, error))
        return false;
    if (self->uptime_at_zero.some) {
        *out = self->uptime_at_zero.value;
        return true;
    }
    double elapsed = isfinite(engine_now) ? engine_now : 0.;
    if (self->clock_origin.some) {
        int64_t delta = clock_monotonic() - self->clock_origin.value;
        elapsed = fmax(elapsed, (double)(delta > 0 ? delta : 0) / 1000000.);
    }
    *out = live - elapsed;
    return true;
}

// lib.rs:319-324
void session_state_core_engine_core_engine_commit_uptime_anchor(
    struct session_state_core_engine_core_engine *self, double base) {
    if (!self->clock_origin.some)
        self->clock_origin = (struct i64_option){true, clock_monotonic()};
    if (!self->uptime_at_zero.some)
        self->uptime_at_zero = (struct f64_option){.some = true, .value = base};
}

#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
// lib.rs:358-367
bool session_state_core_engine_core_engine_ordinary_calls(struct session_state_core_engine_core_engine *self,
                                                          struct api_call_data_capability_list *out,
                                                          struct slice *error) {
#if APPLE_SESSION_APP_MODULES
    if (self->modules.some) {
        *out = self->modules.value.ordinary;
        self->modules.value.ordinary = (struct api_call_data_capability_list){};
        return true;
    }
#endif
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    if (!session_state_core_engine_core_engine_engine(self, &loaded, error))
        return false;
    *out = core_engine_core_engine_take_calls(&loaded->engine);
    return true;
}
#endif

// lib.rs:431-435
void session_state_core_engine_core_engine_read_turns(
    struct session_state_core_engine_core_engine *self) {
    if (self->turns != TURN_RETENTION_KEEPING)
        self->turns = TURN_RETENTION_READING;
}

// lib.rs:638-648
bool apple_core_engine(struct u8_list bytes, uint64_t id, struct api_platform *measure,
                       struct api_viewport viewport, struct core_engine_core_engine *out,
                       struct slice *error) {
    return core_product_engine_api_platform_mut(bytes, id, measure, viewport, false, out, error);
}

#if !EXACT_SOUNDS
// lib.rs:638-648
bool session_state_core_drawing_boot_selected(
    bool, struct u8_list, uint64_t, struct api_viewport, struct api_platform *,
    struct links_registry, struct session_state_core_drawing *, struct slice *error) {
    *error = TEXT("create this product with its selected canvas constructor");
    return false;
}
#endif

// lib.rs:651-661
bool apple_core_styled_engine(struct u8_list bytes, uint64_t id, struct styled_platform *measure,
                              struct api_viewport viewport, struct core_engine_core_engine *out,
                              struct slice *error) {
    return core_product_engine_styled_platform_mut(bytes, id, measure, viewport, false, out, error);
}

#if !EXACT_SOUNDS
// lib.rs:651-661
bool session_state_core_drawing_boot_styled_selected(
    bool, struct u8_list, uint64_t, struct api_viewport, struct styled_platform *,
    struct links_registry, struct session_state_core_drawing *, struct slice *error) {
    *error = TEXT("create this product with its selected canvas constructor");
    return false;
}
#endif

#if EXACT_HOST_APPKIT
// lib.rs:1117-1129
int32_t exact_mac_text_scale(void *raw, float scale) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &result.error)) {
        result.ok = false;
    } else {
        enum verdict verdict = core_engine_core_engine_set_text_scale(&loaded->engine, scale);
        session_state_core_engine_core_engine_settler(session, loaded);
        switch (verdict) {
        case VERDICT_IDLE:
        case VERDICT_ACCEPTED:
            break;
        default:
            result = (struct unit_slice_result){
                .ok = false, .error = format("text scale refused ({})", session_verdict_debug(verdict))};
            break;
        }
    }
    return (int32_t)session_state_core_engine_core_engine_record(session, result);
}
#endif

#if EXACT_HOST_APPKIT
// lib.rs:1135-1153
int32_t exact_mac_window_page(void *raw, bool focused, bool hidden, bool kept, uint16_t restores) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &result.error)) {
        result.ok = false;
    } else {
        enum verdict verdict =
            core_engine_core_engine_set_window_page(&loaded->engine, focused, hidden, kept, restores);
        if (verdict != VERDICT_ACCEPTED)
            result = (struct unit_slice_result){
                .ok = false, .error = format("window page refused ({})", session_verdict_debug(verdict))};
    }
    return (int32_t)(session_state_core_engine_core_engine_record(session, result)
                     && session_state_core_engine_core_engine_run(session));
}
#endif

// lib.rs:1171-1175
bool apple_plan_has_list(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->nodes.count; i++)
        if (plan->nodes.at[i].node_type == GENERATED_NODE_TYPE_LIST)
            return true;
    return false;
}

// lib.rs:1315-1315
bool session_state_core_engine_core_engine_field_edit_queued(
    struct session_state_core_engine_core_engine *self, struct scene_target target) {
    return self->engine.some && core_engine_core_engine_field_edit_queued(&self->engine.value.engine, target);
}

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../core-engine/drawing-run.h"
// lib.rs:1317
bool session_state_core_drawing_field_edit_queued(struct session_state_core_drawing *self,
                                                  struct scene_target target) {
    return self->engine.some
           && core_engine_core_engine_field_edit_queued(&self->engine.value.engine.core, target);
}

bool session_state_core_drawing_run(struct session_state_core_drawing *self) {
    if (!self->engine.some)
        return false;
    struct loaded_loaded_core_drawing_callback *loaded = &self->engine.value;
    enum verdict v = drawing_run(&loaded->engine);
    bool ok = v == VERDICT_ACCEPTED || v == VERDICT_IDLE || v == VERDICT_DROPPED;
    self->error = ok ? (struct slice){} : core_engine_core_engine_turn_error(&loaded->engine.core, v);
    if (self->settle)
        self->settle(loaded);
    if (self->turns == TURN_RETENTION_FORGETTING)
        drawing_forget_turns(&loaded->engine, drawing_next_turn_index(&loaded->engine));
    return ok;
}
#endif
