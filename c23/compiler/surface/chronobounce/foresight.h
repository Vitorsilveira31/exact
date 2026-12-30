// game/foresight/src/{lib,carry}.rs
#ifndef COMPILER_SURFACE_CHRONOBOUNCE_FORESIGHT_H
#define COMPILER_SURFACE_CHRONOBOUNCE_FORESIGHT_H
#include "chronobounce.h"

// The caller owns storage for capacity checkpoints. Initialize the remaining fields to zero.
struct chrono_scrub {
    struct chronobounce *entries;
    size_t capacity, count, next;
};

void chronobounce_capture(struct chrono_scrub *window, const struct chronobounce *world);
// The returned message is queued on the first tick after opening the checkpoint.
bool chronobounce_land(const struct chrono_scrub *window, uint64_t tick, uint16_t shards,
                       struct chronobounce *world, uint8_t payload[14], struct game_message *carry);

struct chrono_sample {
    uint64_t tick;
    float x, y, z;
};

// One independent branch. Inputs use absolute ticks and omit ticks with no events.
// The caller can schedule branches on separate workers and divide its sample budget between them.
bool chronobounce_trace(const struct chronobounce *base, const struct game_input *inputs, size_t count,
                        uint32_t horizon, struct chrono_sample *samples, size_t capacity,
                        struct chronobounce *end, size_t *written);
#endif
