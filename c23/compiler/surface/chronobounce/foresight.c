// game/foresight/src/{lib,carry}.rs
#include "foresight.h"

void chronobounce_capture(struct chrono_scrub *window, const struct chronobounce *world) {
    if (!window->capacity)
        return;
    window->entries[window->next] = *world;
    if (++window->next == window->capacity)
        window->next = 0;
    if (window->count < window->capacity)
        ++window->count;
}

bool chronobounce_land(const struct chrono_scrub *window, uint64_t tick, uint16_t shards,
                       struct chronobounce *world, uint8_t payload[14], struct game_message *carry) {
    size_t index = window->next;
    for (size_t i = 0; i < window->count; ++i) {
        index = index ? index - 1 : window->capacity - 1;
        if (window->entries[index].tick > tick)
            continue;
        *world = window->entries[index];
        for (unsigned j = 0; j < 8; ++j)
            payload[j] = (uint8_t)(CHRONOBOUNCE_SHARD_TAG >> (8 * j));
        payload[8] = 2;
        payload[9] = payload[10] = payload[11] = 0;
        payload[12] = (uint8_t)shards;
        payload[13] = (uint8_t)(shards >> 8);
        *carry = (struct game_message){CHRONOBOUNCE_TOPIC, payload, 14};
        return true;
    }
    return false;
}

bool chronobounce_trace(const struct chronobounce *base, const struct game_input *inputs, size_t count,
                        uint32_t horizon, struct chrono_sample *samples, size_t capacity,
                        struct chronobounce *end, size_t *written) {
    *written = 0;
    size_t steps = horizon < capacity ? horizon : capacity;
    if (base == end || steps > UINT64_MAX - base->tick)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (inputs[i].tick < base->tick || (i && inputs[i].tick <= inputs[i - 1].tick))
            return false;
    *end = *base;
    size_t next = 0;
    for (size_t i = 0; i < steps; ++i) {
        const struct game_input empty = {.tick = end->tick};
        const struct game_input *input = &empty;
        if (next < count && inputs[next].tick == end->tick)
            input = &inputs[next++];
        chronobounce_tick(end, input);
        samples[i] = (struct chrono_sample){end->tick, end->orb.pos.x, end->orb.pos.y, 0};
    }
    *written = steps;
    return true;
}
