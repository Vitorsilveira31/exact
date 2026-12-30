// game/audio/src/voice.rs and game/audio/src/mixer.rs
#ifndef EXACT_PLANT_SOUND_MIX_H
#define EXACT_PLANT_SOUND_MIX_H
#include "effects.h"

enum {
    SLOTS = 256,
    COMMANDS = 1024,
    MAX_BATCHES = 32,
    CHUNK = 512,
    MAX_RATE = 192000,
    FIFO = MAX_RATE / PLANT_HZ + 2 * (MAX_RATE / 1000) + 2,
};

struct command {
    uint64_t tick;
    uint32_t ordinal;
    enum effect effect;
    float gain;
};

struct shape {
    uint32_t attack, decay, release, length, step;
    float pole;
};

struct voice {
    struct command key;
    uint64_t age, end;
    uint32_t state, ramp, release;
    bool detached;
    float filtered, last, from, tail;
};

struct player {
    uint32_t rate, fade;
    struct shape shape[EFFECT_COUNT];
    uint32_t active;
    struct voice voices[SLOTS];
    struct command commands[COMMANDS];
    uint32_t head, count;
    uint64_t arrived, next, skip;
    bool started, history;
    float level;
    // Plant Life has only mono, unplaced sources. The channels coincide.
    float fifo[FIFO];
    uint32_t cursor, length;
};

static const float TAU = 0x1.921fb6p+2f;

static inline uint32_t noise_seed(struct command key) {
    uint64_t voice = key.effect == RAIN;
    uint64_t id = voice ? plant_weather_id() : key.tick ^ plant_sound_id(GAME_TEXT("exact.audio.play"));
    return (uint32_t)key_hash(voice ? 1 : 2, id, 0, voice ? 0 : key.ordinal, UINT64_C(32) << 56) | 1;
}

static inline uint32_t samples(float seconds, uint32_t rate) {
    return (uint32_t)game_round(seconds * (float)rate);
}

static inline void prepare(struct player *p, uint32_t rate) {
    *p = (struct player){.rate = rate, .fade = rate / 1000, .level = 1.0f};
    if (!p->fade) p->fade = 1;
    for (uint32_t i = 0; i < EFFECT_COUNT; i++) {
        const struct source *s = &bank[i];
        float omega = TAU * s->low_pass / (float)rate;
        float nyquist = (float)rate * 0.5f;
        float hz = s->hz > nyquist ? nyquist : s->hz;
        p->shape[i] = (struct shape){
            .attack = samples(s->attack, rate),
            .decay = samples(s->decay, rate),
            .release = samples(s->release, rate),
            .length = samples(s->seconds, rate),
            .step = (uint32_t)((double)hz / rate * 0x1p32),
            .pole = omega / (1.0f + omega),
        };
        if (p->shape[i].attack < p->fade) p->shape[i].attack = p->fade;
        if (p->shape[i].release < p->fade) p->shape[i].release = p->fade;
    }
}

static inline float held(const struct voice *v, const struct shape *s, uint64_t age) {
    if (age < s->attack) return (float)age / (float)s->attack;
    float sustain = bank[v->key.effect].sustain;
    if (age - s->attack >= s->decay) return sustain;
    float t = (float)(age - s->attack) / (float)s->decay;
    return 1.0f + (sustain - 1.0f) * t;
}

static inline float envelope(const struct voice *v, const struct shape *s) {
    return v->age < v->end - v->release
        ? held(v, s, v->age)
        : v->tail * (float)(v->end - v->age) / (float)v->release;
}

static inline float next_sample(struct voice *v, const struct shape *s, uint32_t ramp) {
    float level = envelope(v, s);
    float x;
    enum wave wave = bank[v->key.effect].wave;
    if (wave == NOISE) {
        uint32_t n = v->state;
        n ^= n << 13;
        n ^= n >> 17;
        n ^= n << 5;
        v->state = n;
        x = (float)(n >> 8) / 8388608.0f - 1.0f;
    } else {
        float t = (float)v->state / 0x1p32f;
        x = wave == SINE ? game_sin(TAU * t) : 1.0f - 4.0f * __builtin_fabsf(t - 0.5f);
        v->state += s->step;
    }
    v->filtered += s->pole * (x - v->filtered);
    float gain = v->key.gain;
    if (v->ramp) {
        gain += (v->from - gain) * ((float)v->ramp / (float)ramp);
        v->ramp--;
    }
    v->last = gain;
    v->age++;
    return v->filtered * gain * level;
}

static inline bool before(struct command a, struct command b) {
    if (a.effect == RAIN || b.effect == RAIN) return a.effect == RAIN;
    return a.tick < b.tick || (a.tick == b.tick && a.ordinal < b.ordinal);
}

static inline void apply(struct player *p, struct command c) {
    const struct shape *s = &p->shape[c.effect];
    if (c.effect == RAIN) {
        for (uint32_t i = 0; i < p->active; i++) {
            struct voice *v = &p->voices[i];
            if (v->key.effect != RAIN || v->detached) continue;
            if (v->end != UINT64_MAX) {
                if (c.gain) v->detached = true;
                continue;
            }
            if (!c.gain) {
                v->end = v->age + s->release;
                v->tail = held(v, s, v->age);
            } else if (c.gain != v->key.gain) {
                v->key.gain = c.gain;
                v->from = v->last;
                v->ramp = v->age ? p->rate / PLANT_HZ : 0;
            }
            return;
        }
        if (!c.gain) return;
    }
    if (p->active == SLOTS) return;
    uint32_t i = p->active++;
    while (i && before(c, p->voices[i - 1].key)) {
        p->voices[i] = p->voices[i - 1];
        i--;
    }
    struct voice *v = &p->voices[i];
    *v = (struct voice){
        .key = c,
        .end = c.effect == RAIN ? UINT64_MAX : s->length,
        .release = s->release,
        .state = bank[c.effect].wave == NOISE ? noise_seed(c) : 0,
    };
    v->tail = held(v, s, s->length - s->release);
}

static inline uint32_t tick_frames(const struct player *p) {
    uint32_t phase = (uint32_t)(p->next % PLANT_HZ);
    return ((phase + 1) * p->rate) / PLANT_HZ - phase * p->rate / PLANT_HZ;
}

static inline void mix(struct player *p, uint32_t frames, bool audible) {
    uint32_t at = p->length;
    if (audible) {
        __builtin_memset(p->fifo + at, 0, frames * sizeof(float));
        p->length += frames;
    }
    uint32_t kept = 0;
    for (uint32_t i = 0; i < p->active; i++) {
        struct voice *v = &p->voices[i];
        const struct shape *s = &p->shape[v->key.effect];
        uint64_t left = v->end - v->age;
        uint32_t n = left < frames ? (uint32_t)left : frames;
        for (uint32_t j = 0; j < n; j++) {
            float sample = next_sample(v, s, p->rate / PLANT_HZ);
            if (audible) p->fifo[at + j] += sample;
        }
        if (v->age < v->end) {
            if (kept != i) p->voices[kept] = *v;
            kept++;
        }
    }
    p->active = kept;
    for (uint32_t i = at; i < p->length; i++) {
        float sample = p->fifo[i];
        p->fifo[i] = sample < -1 ? -1 : sample > 1 ? 1 : sample;
    }
}

static inline void tick(struct player *p, bool audible, int32_t adjust) {
    if (adjust > 0) mix(p, (uint32_t)adjust, audible);
    while (p->count && p->commands[p->head].tick <= p->next) {
        apply(p, p->commands[p->head]);
        p->head = (p->head + 1) % COMMANDS;
        p->count--;
    }
    uint32_t n = tick_frames(p);
    if (adjust < 0) n -= (uint32_t)-adjust;
    mix(p, n, audible);
    p->started = true;
    p->next++;
}

#endif
