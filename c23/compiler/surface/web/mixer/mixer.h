// game/player/src/lib.rs and game/audio/web/src/exports.rs
#ifndef EXACT_SURFACE_WEB_MIXER_H
#define EXACT_SURFACE_WEB_MIXER_H
#include "../../plant-life/sound-mix.h"
#include <stdlib.h>
#include <string.h>

#define MIXER_EXPORT(name) __attribute__((export_name(#name)))

enum counter {
    FRAMES, TICKS, STARVED, LATE_BATCHES, LATE_COMMANDS, HELD, SHRUNK, RESYNCS,
    SKIPPED, STARTS, DROPPED, REPEATED, IDLE, REFUSALS, DIGEST, NEXT, ARRIVED,
    BEYOND, LEADS, COUNTERS = LEADS + 16,
};

enum { LEDGER = 4096, WORDS = 5, SKIP = 8, RESYNC = 4 };
enum kind { PLAY, START, CHANGE, STOP, REBUILD, BUS_GAIN, LISTENER, SILENCE, HISTORY };

struct event {
    uint64_t at;
    struct command command;
    enum kind kind;
};

struct worklet {
    struct player sound;
    uint32_t hz, delay, paused;
    bool opened, clock_held;
    float slope, target;
    uint32_t remaining;
    uint64_t counts[COUNTERS], hash[4], history, expected, repeats;
    uint64_t keys[LEDGER][WORDS];
    uint32_t key_count;
    uint8_t *input, message[256];
    uint32_t input_length, message_length;
    float *output;
    uint32_t output_frames;
    struct event *pending;
    uint32_t head, count, capacity;
};

uint32_t mixer_refuse(struct worklet *w, const char code[6], uint32_t count, const uint64_t *args);
void mixer_detach(struct player *p);
#endif
