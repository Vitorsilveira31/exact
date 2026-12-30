// apple/tool/src/build/canvas.rs, the resident product's link.rs
#include "../base/flags.h"
#if EXACT_IOS && EXACT_RUST_SOURCES && EXACT_CALTRAIN && EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW \
    && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"

void *exact_host_canvas_session(const uint8_t *bytes, size_t len, uint64_t id, float width, float height,
                                float font, apple_canvas_measure measure, void *links, double scale,
                                uintptr_t wake, void (*signal)(uintptr_t), void (*release)(uintptr_t)) {
    // Only map has a 2D drawer. The resident host presents the children of glass and stack.
    struct api_viewport viewport = {width, height, font};
    return apple_canvas_create(bytes, len, id, viewport, measure, links, scale, wake, signal, release, true);
}
#endif
