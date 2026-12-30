#ifndef EXACT_CORE_ENGINE_SCROLL_INPUT_H
#define EXACT_CORE_ENGINE_SCROLL_INPUT_H
#include "core-engine.h"

#if EXACT_ANDROID_IMAGE_EVENTS
bool core_engine_core_engine_image_scene_pending(struct core_engine_core_engine *self);
#endif

bool core_engine_core_engine_holds_window(struct core_engine_core_engine *self, uint32_t node);
struct f64_f64_pair_option core_engine_core_engine_scroll_quiet_interval(
    struct core_engine_core_engine *self, uint32_t node);
#if EXACT_NATIVE
struct f64_f64_pair_option core_engine_core_engine_scroll_coast_interval(
    struct core_engine_core_engine *self, uint32_t node);
#endif
void core_engine_core_engine_set_scroll_interactive(struct core_engine_core_engine *self,
                                                    bool _active);
#if EXACT_NATIVE
void core_engine_core_engine_set_list_placement(struct core_engine_core_engine *self, bool on,
                                                double pixel);
#endif
bool core_engine_core_engine_reports_scroll_x(struct core_engine_core_engine *self, uint32_t node);

struct u32_list core_engine_core_engine_take_renewed_views(struct core_engine_core_engine *self);
#if EXACT_NATIVE
void core_engine_core_engine_install_gesture_receiver(struct core_engine_core_engine *self);
bool core_engine_core_engine_live_alert_target(struct core_engine_core_engine *self,
                                               struct scene_target target);
#endif

#endif
