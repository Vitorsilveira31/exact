#ifndef EXACT_MOTION_HOST_STYLE_H
#define EXACT_MOTION_HOST_STYLE_H
#include "motion.h"

#if EXACT_WASM
bool gesture_runtime_register_photo_drag(struct gesture_runtime *self, uint64_t node, struct program_id *out,
                                         struct gesture_error *error);
struct gesture_program_event_list gesture_runtime_unregister(struct gesture_runtime *self, struct program_id id,
                                                             struct engine *engine);
#endif

void engine_set_translate_box(struct engine *self, uint64_t node, struct f64_f64_pair_option size);
struct motion_property_value_option engine_sampled_value(const struct engine *self, uint64_t node,
                                                          enum property_property property);
struct animation_play_list engine_animation_plays(const struct engine *self, uint64_t node);
bool gesture_runtime_retune(struct gesture_runtime *self, uint64_t node, struct slice from, struct slice to);
struct f64_x2 reorder_session_sibling_shift(const struct reorder_session *self, uint64_t row_node,
                                            const struct engine *engine);
bool reorder_session_has_grid(const struct reorder_session *self);
#endif
