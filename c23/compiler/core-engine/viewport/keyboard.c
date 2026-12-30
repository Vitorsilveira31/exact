// engine/core-engine/src/viewport/keyboard.rs
#include "../core-engine.h"

static enum verdict core_engine_core_engine_settle_keyboard(struct core_engine_core_engine *self,
                                                            float height, struct api_write_list *writes);

// keyboard.rs:6-28
enum verdict core_engine_core_engine_posted_keyboard([[maybe_unused]] struct core_engine_core_engine *self,
                                                     [[maybe_unused]] struct f32_option _points,
                                                     [[maybe_unused]] struct api_write_list *_writes) {
#if EXACT_ENGINE_DEVELOPMENT
    if (core_engine_core_engine_authored_test(self)) {
        // The authored surface has no system keyboard to restore on clear.
        float height = _points.some ? _points.value : 0.f;
        struct viewport_sample sample = core_engine_core_engine_viewport_sample(self);
        sample.keyboard_height = height;
        // This is already a queued turn. Later input must stay behind it.
        enum verdict placed = core_engine_core_engine_resize_placed_at(
            self, sample, 0.f, (struct window_insets_option){}, (struct native_report_option){}, true);
        if (placed != VERDICT_ACCEPTED && placed != VERDICT_IDLE)
            return placed;
        enum verdict settled = core_engine_core_engine_settle_keyboard(self, height, _writes);
        return settled == VERDICT_IDLE ? VERDICT_ACCEPTED : settled;
    }
#endif
    return VERDICT_APP_REFUSED;
}

// keyboard.rs:32-34
// LLP 1263.002 D2. Movement changes layout. Only a matching host completion
// may report the committed overlap, including the part cleared by placement.
enum verdict core_engine_core_engine_keyboard_settled(struct core_engine_core_engine *self, float height) {
    struct api_write_list writes = {};
    return core_engine_core_engine_settle_keyboard(self, height, &writes);
}

// keyboard.rs:36-67
static enum verdict core_engine_core_engine_settle_keyboard(struct core_engine_core_engine *self,
                                                            float height, struct api_write_list *writes) {
    if (!isfinite(height) || height < 0.f)
        return VERDICT_APP_REFUSED;
    struct boxed_env *env = self->window.env;
    if (!env)
        return VERDICT_IDLE;
    if (env->env.keyboard_height != height || env->announced_keyboard == height)
        return VERDICT_IDLE;
    enum event_kind kind = EVENT_KIND_KEYBOARDGEOMETRYCHANGE;
    struct slot_id *first_root = FIRST(self->view.sites.roots);
    if (!first_root)
        return VERDICT_IDLE;
    struct slot_id root = *first_root;
    if (!self->session.some || !state_session_handler(&self->session.value, root, kind).some)
        return VERDICT_IDLE;
    struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = height};
    struct plan_value payload = plan_value_record(LIST_OF(struct plan_value_list, number));
    enum verdict result = core_engine_core_engine_deliver_action(
        self, root, kind, (struct plan_value_option){true, payload}, writes);
    if (result == VERDICT_ACCEPTED && self->window.env)
        self->window.env->announced_keyboard = height;
    return result;
}
