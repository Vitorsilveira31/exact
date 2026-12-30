#ifndef COMPILER_WEB_GESTURES_H
#define COMPILER_WEB_GESTURES_H
#include "projection.h"

enum web_gestures {
    WEB_SURFACE_GESTURE = 1,
    WEB_REORDER = 2,
    WEB_MULTI_TAP = 4,
    WEB_LAYOUT_PAN = 8,
    WEB_PHOTO_HANDLE = 16,
    WEB_HEIGHT_HANDLE = 32,
    WEB_PHOTO_RELEASE = 64,
    WEB_REORDER_SECTIONS = 128,
    WEB_REORDER_TILES = 256,
};

uint32_t web_motion_features(const struct plan *plan, const struct nodes_row *row);
bool web_has_motion(const struct plan *plan);
bool web_gesture_event(enum event_kind event);
bool web_gesture_arguments(enum event_kind event, uint32_t count, struct builder *out, struct slice *error);
bool web_gesture_listener(const struct plan *plan, uint32_t site, uint32_t node, enum event_kind event,
                          uint32_t *features, struct builder *out, struct slice *error);
bool web_gesture_row(struct web_projection *context, uint32_t site, struct slice tag, struct slice *error);
void web_press_haptic_setup(struct web_page *page);
bool web_gesture_runtime(struct web_projection *context, uint32_t features, struct builder *out,
                         struct slice *error);
#endif
