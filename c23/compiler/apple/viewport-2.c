// apple/src/viewport.rs
#include "apple.h"

#if EXACT_HOST_APPKIT && !APPLE_SESSION_CAPTURED_ARCHIVE
// The arguments of `resize_with_window_insets`, kept for the report.
struct appkit_window_update {
    struct api_viewport viewport;
    struct safe_area_insets insets;
    struct window_insets window;
};

static enum verdict viewport_appkit_window_report(void *context, struct core_engine_core_engine *engine) {
    const struct appkit_window_update *update = context;
    return core_engine_core_engine_resize_with_window_insets(engine, update->viewport, update->insets,
                                                             update->window);
}

// viewport.rs:234-234
int32_t viewport_resize_appkit_window(void *raw, struct api_viewport viewport, struct safe_area_insets insets,
                                      struct window_insets window) {
    struct appkit_window_update update = {viewport, insets, window};
    return session_state_core_engine_core_engine_report_layout(raw, viewport_appkit_window_report, &update);
}
#endif
