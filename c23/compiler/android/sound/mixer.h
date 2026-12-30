#ifndef EXACT_ANDROID_SOUND_MIXER_H
#define EXACT_ANDROID_SOUND_MIXER_H
#include "record.h"
#include <stddef.h>
#include <stdatomic.h>

struct sound_clip {
    float *samples;
    size_t frames;
    uint32_t channels;
    double rate;
};

struct sound_glide {
    double now, to, step;
    uint32_t left;
};

struct sound_voice {
    uint64_t id;
    size_t clip;
    double start, end, position;
    bool started, looped;
    struct sound_glide gain, rate, pan;
};

// The audio callback consumes from a single producer. Neither thread writes
// a slot while the other owns it. The indices publish the ownership change.
enum { SOUND_RECORDS = 1024, SOUND_VOICES = 320 };
static_assert(ATOMIC_INT_LOCK_FREE == 2 && ATOMIC_BOOL_LOCK_FREE == 2);
struct sound_mixer {
    struct sound_clip *clips;
    size_t clip_count;
    struct sound_voice voices[SOUND_VOICES];
    uint32_t count;
    struct sound_record operations[SOUND_RECORDS];
    atomic_uint read, written, active, dropped;
};

struct sound_clip sound_read_wav(const uint8_t *bytes, size_t length);
bool sound_send(struct sound_mixer *m, const uint8_t *bytes, size_t length);
bool sound_busy(const struct sound_mixer *m);
void sound_clear(struct sound_mixer *m);
void sound_render(struct sound_mixer *m, float *out, uint32_t frames, double rate, double heard, double now);
#endif
