// apple/src/widget.rs
#include "apple.h"
#include "../base/host.h"

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// widget.rs:12-28
uint32_t exact_widget_time(void *raw, uint32_t node, double *unix_ms) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return 0;
    struct f64_slice_pair_option time = core_engine_core_engine_live_time(&loaded->engine, node);
    if (!time.some)
        return 0;
    *unix_ms = time.value.first;
    if (slice_is(time.value.second, "relative"))
        return 1;
    if (slice_is(time.value.second, "timer"))
        return 2;
    if (slice_is(time.value.second, "countdown"))
        return 3;
    return 0;
}
#endif

// The snapshot props of the saved text, which `settle` writes into the plan's slot.
static bool widget_settle_read(void *context, const struct plan *plan, struct u32_plan_value_pair_list *out,
                               struct slice *error) {
    const struct u8_list *text = context;
    uint32_t index = 0;
    while (index < plan->slots.count
           && !slice_is(plan_str(plan, plan->slots.at[index].name), "snapshot_props"))
        index++;
    if (index == plan->slots.count) {
        *error = TEXT("the plan is no widget");
        return false;
    }
    struct plan_value_option value = observe_restore(plan, plan_slot(plan, index)->ty, *text);
    if (!value.some) {
        *error = TEXT("the saved props have another shape");
        return false;
    }
    PUSH(out, {index, value.value});
    return true;
}

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// widget.rs:36-54
bool exact_widget_settle(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct u8_list text = {(uint8_t *)bytes, (uint32_t)len, (uint32_t)len};
    return watch_state_settle(raw, widget_settle_read, &text);
}
#endif
