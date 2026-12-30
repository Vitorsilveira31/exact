// engine/core-engine/src/draw_resources.rs
#ifndef COMPILER_CORE_ENGINE_DRAW_RESOURCES_H
#define COMPILER_CORE_ENGINE_DRAW_RESOURCES_H
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "core-engine.h"

struct draw_resources_resources draw_resources_new(const struct plan *plan, struct slice_list drawers);
void draw_resources_issued(struct draw_resources_resources *self, uint64_t ticket, struct slice target);
void draw_resources_settled(struct draw_resources_resources *self, uint64_t ticket);
struct u64_slice_option_pair draw_resources_status(const struct draw_resources_resources *self,
                                                   struct slice drawer);
#endif
#endif
