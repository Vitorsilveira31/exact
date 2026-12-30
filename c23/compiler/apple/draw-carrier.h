// engine/carrier/src/drawing.rs and apple/canvas/session.rs
#ifndef EXACT_APPLE_DRAW_CARRIER_H
#define EXACT_APPLE_DRAW_CARRIER_H
#include "../base/flags.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../core-engine/draw-records.h"

struct draw_carrier;

// Takes the retained wake context even on failure. Signal and release may run on either worker.
struct draw_carrier *draw_carrier_start(uintptr_t wake, void (*signal)(uintptr_t),
                                        void (*release)(uintptr_t), struct slice *error);
void draw_carrier_close(struct draw_carrier *carrier);
struct u64_list draw_carrier_take_cancelled(struct draw_carrier *carrier, struct core_drawing *engine);
// On the session thread. The optional counters hold posted draws and received replies.
bool draw_carrier_pump(struct draw_carrier *carrier, struct core_drawing *engine, size_t *work,
                       struct slice *error);
#endif
#endif
