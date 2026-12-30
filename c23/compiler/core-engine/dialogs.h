#ifndef EXACT_CORE_ENGINE_DIALOGS_H
#define EXACT_CORE_ENGINE_DIALOGS_H
#include "core-engine.h"

void core_engine_core_engine_set_back_to_first_tab(struct core_engine_core_engine *self, bool enabled);
struct u64_list core_engine_core_engine_back_popped_visits(struct core_engine_core_engine *self);

#if EXACT_NATIVE
bool core_engine_core_engine_has_in_flight_dialog_commands(struct core_engine_core_engine *self);
bool core_engine_core_engine_back_top_is_guarded(struct core_engine_core_engine *self);
#endif
#if EXACT_NATIVE && (EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT))
uint32_t core_engine_core_engine_popover_mode(struct core_engine_core_engine *self, uint32_t node);
#if EXACT_ANDROID_CANVAS && EXACT_POPOVER_ANCHOR
struct u32_option core_engine_core_engine_popover_area(struct core_engine_core_engine *self,
                                                       uint32_t popover);
#endif
#endif
#if EXACT_DISPATCH_RECEIPT
enum verdict core_engine_core_engine_last_dispatch_verdict(struct core_engine_core_engine *self);
#endif
#if EXACT_NATIVE && EXACT_BACK_FENCE_ACTIVE
void core_engine_core_engine_fence_last_queued_for_dialog(struct core_engine_core_engine *self);
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
void core_engine_core_engine_interrupt_dialog_pan(struct core_engine_core_engine *self);
void core_engine_core_engine_check_live_request(struct core_engine_core_engine *self, uint64_t request,
                                                bool popover);
bool core_engine_core_engine_take_waiting_request(struct core_engine_core_engine *self);
void core_engine_core_engine_set_pan_shows(struct core_engine_core_engine *self,
                                           struct u32_bool_pair_list shows);
bool core_engine_core_engine_dialog_can_open(struct core_engine_core_engine *self, uint32_t target,
                                             bool projected, bool modal);
struct bool_option core_engine_core_engine_pan_before_dialog(struct core_engine_core_engine *self,
                                                             struct scene_target target,
                                                             enum native_event kind,
                                                             struct slice value);
#endif
bool core_engine_core_engine_take_prevented(struct core_engine_core_engine *self);
#endif
