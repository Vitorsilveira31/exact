// engine/core-engine/src/taken.rs
#include "core-engine.h"

// taken.rs:126-157
struct api_call_data_capability_list core_engine_core_engine_map_calls_api_call_data_capability(
    struct core_engine_core_engine *self,
    struct api_call_data_capability (*project)(void *context, struct core_engine_core_engine *,
                                               struct api_call_data_capability, bool),
    void *context) {
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    core_engine_core_engine_collect_range_commits(self);
#endif
    struct issued_list calls =
        self->session.some ? state_session_take_calls(&self->session.value) : (struct issued_list){};
    struct api_call_data_capability_list projected = {};
    EACH (issued, calls) {
        struct api_call_data_capability call = {
            .capability = core_engine_core_engine_capability(self, issued->capability),
            .target = issued->call.target,
            .source = issued->call.source,
            .args = issued->call.args,
        };
        PUSH(&projected, project(context, self, call, issued->call.forced));
    }
#if CORE_ENGINE_APP_MODULES
    self->calls.activated.count = 0;
#endif
    return projected;
}

// taken.rs:163-165
static struct api_call_data_capability take_calls_identity(
    [[maybe_unused]] void *context, [[maybe_unused]] struct core_engine_core_engine *engine,
    struct api_call_data_capability call, [[maybe_unused]] bool forced) {
    return call;
}

// taken.rs:163-165
struct api_call_data_capability_list core_engine_core_engine_take_calls(
    struct core_engine_core_engine *self) {
    return core_engine_core_engine_map_calls_api_call_data_capability(self, take_calls_identity, nullptr);
}

// taken.rs:186-196
enum verdict core_engine_core_engine_present_frames(struct core_engine_core_engine *self,
                                                    double interval_ms) {
    if (isfinite(interval_ms) && interval_ms >= 0.) {
        if (interval_ms != turn_log_frame_ms(&self->log)) {
            if (!self->log.frames)
                self->log.frames = BOX((struct state_frames){});
            self->log.frames->interval_ms = interval_ms;
        }
        return VERDICT_ACCEPTED;
    }
    return VERDICT_APP_REFUSED;
}

// taken.rs:202-209
struct armed_deadline_option core_engine_core_engine_armed_deadline(struct core_engine_core_engine *self) {
    return core_engine_core_engine_capture_arm(self);
}

// taken.rs:212-222
enum verdict core_engine_core_engine_post_deadline(struct core_engine_core_engine *self,
                                                   struct armed_deadline arm, double now_ms) {
    return core_engine_core_engine_queue_deadline(self, arm, now_ms);
}
