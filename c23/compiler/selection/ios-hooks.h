// apple/tool/src/build/swift_hooks.rs
#ifndef COMPILER_SELECTION_IOS_HOOKS_H
#define COMPILER_SELECTION_IOS_HOOKS_H
#include "../plan/plan.h"

struct ios_links;
bool ios_hooks(struct ios_links *h);
struct slice ios_world_selector(const struct plan *plan, struct slice fallback, struct slice_list drawn);
void ios_select_gestures(struct ios_links *h, bool dynamic_core, bool resident_live,
                         bool resident_not_drawing);
void ios_gesture_host_hooks(struct ios_links *h);
void ios_gesture_pan(struct ios_links *h);
#endif
