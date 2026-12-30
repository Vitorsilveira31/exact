// game/fixtures/chronobounce/src/overlay.rs
#ifndef COMPILER_SURFACE_CHRONOBOUNCE_OVERLAY_H
#define COMPILER_SURFACE_CHRONOBOUNCE_OVERLAY_H
#include "chronobounce.h"

struct game_painter;
enum { CHRONOBOUNCE_TRAIL = 24 };

// Start with zeroed state. The trail and pulse advance once per rendered frame.
struct chrono_overlay {
    struct chrono_vec2 trail[CHRONOBOUNCE_TRAIL];
    uint32_t count, first;
    uint16_t last_orb_ticks, last_shards;
    uint32_t last_bumper_hits;
    float bumper_pulse;
    uint64_t frames_encoded;
};

// Pass a null painter for a headless frame.
bool chronobounce_overlay(struct chrono_overlay *state, const struct chronobounce *world,
                          uint32_t width, uint32_t height, struct game_painter *painter);
#endif
