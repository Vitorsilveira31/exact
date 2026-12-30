#ifndef EXACT_ANDROID_SOUND_RECORD_H
#define EXACT_ANDROID_SOUND_RECORD_H
#include <stdint.h>

enum sound_op { SOUND_PLAY = 1, SOUND_SET, SOUND_END, SOUND_LOOP };

// The owner and the mixer exchange seven native-endian words. The first word
// carries the clip's index above the low byte that identifies the operation.
struct sound_record {
    uint64_t kind, id;
    double at, gain, rate, pan, ramp;
};
static_assert(sizeof(struct sound_record) == 56);
#endif
