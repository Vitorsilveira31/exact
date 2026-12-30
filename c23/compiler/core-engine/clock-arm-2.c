// engine/core-engine/src/clock_arm.rs
#include "core-engine.h"

// clock_arm.rs:110-112
uint64_t core_engine_core_engine_session_id(struct core_engine_core_engine *self) {
#if EXACT_NATIVE
    return producer_session(&self->view.scene);
#else
    return self->view.scene.session;
#endif
}

// clock_arm.rs:262-268
struct armed_deadline_option core_engine_core_engine_capture_arm(struct core_engine_core_engine *self) {
    if (self->timing.arm.mode == CLOCK_MODE_PLAIN || self->timing.arm.mode == CLOCK_MODE_DISABLED)
        return (struct armed_deadline_option){};
    self->timing.arm.selected = true;
    return core_engine_core_engine_internal_arm(self);
}

// clock_arm.rs:326-347
enum verdict core_engine_core_engine_queue_deadline(struct core_engine_core_engine *self,
                                                    struct armed_deadline arm, double now_ms) {
    enum verdict verdict = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_wake(self, &arm, now_ms, &verdict))
        return verdict;
    if (self->queue.count >= QUEUE_BOUND)
        return VERDICT_QUEUE_FULL;
    struct arrival_option arrival = {};
    struct arrival converted = {};
    struct slice error = {};
    if (arrival_try_from_f64(now_ms, &converted, &error))
        arrival = (struct arrival_option){true, converted};
    struct queued_input item = {
        .arrival_ms = {},
        .event = {.kind = API_EVENT_CLOCK, .clock = {.by_ms = {}}},
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
        .secure = false,
#endif
        .captured = false,
#if EXACT_NATIVE
        .delivery = NATIVE_DELIVERY_ORDINARY,
#endif
        .wake = {true, {arm, now_ms}},
        .arrival = arrival,
        .order = {.kind = POSTED_ORDER_ARRIVAL},
    };
    PUSH(&self->queue, item);
    return VERDICT_QUEUED;
}
