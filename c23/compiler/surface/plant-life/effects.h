// game/fixtures/plant-life/src/host.rs
#ifndef EXACT_PLANT_EFFECTS_H
#define EXACT_PLANT_EFFECTS_H
#include "plant-life.h"
#include "../game-hash.h"

enum wave { NOISE, SINE, TRIANGLE };
enum effect { PLANT, WATER, FEED, REFILL, PICK, SALE, RAIN, EFFECT_COUNT };
struct source {
    enum wave wave;
    float hz, seconds, attack, decay, sustain, release, low_pass, gain;
    struct game_text name;
};

static const struct source bank[EFFECT_COUNT] = {
    [PLANT]  = {NOISE,       0, 0.16f, 0.002f, 0.10f, 0.10f, 0.05f,  620, 0.50f, GAME_TEXT("plant-life.plant")},
    [WATER]  = {SINE,      540, 0.28f, 0.005f, 0.18f, 0.25f, 0.08f, 2400, 0.40f, GAME_TEXT("plant-life.water")},
    [FEED]   = {TRIANGLE,  330, 0.22f, 0.005f, 0.12f, 0.25f, 0.08f, 1800, 0.40f, GAME_TEXT("plant-life.feed")},
    [REFILL] = {SINE,      280, 0.38f, 0.005f, 0.28f, 0.25f, 0.08f, 1400, 0.40f, GAME_TEXT("plant-life.refill")},
    [PICK]   = {TRIANGLE,  880, 0.20f, 0.005f, 0.11f, 0.25f, 0.08f, 3600, 0.35f, GAME_TEXT("plant-life.pick")},
    [SALE]   = {TRIANGLE, 1175, 0.26f, 0.005f, 0.14f, 0.25f, 0.08f, 4200, 0.30f, GAME_TEXT("plant-life.sale")},
    [RAIN]   = {NOISE,       0, 2.00f, 0.300f, 0.10f, 0.90f, 0.50f, 1100, 0.10f, GAME_TEXT("plant-life.rain")},
};

static inline uint64_t key_hash(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t tail) {
    uint64_t v[4];
    game_hash_begin(v);
    game_hash_absorb(v, a);
    game_hash_absorb(v, b);
    game_hash_absorb(v, c);
    game_hash_absorb(v, d);
    return game_hash_finish(v, tail);
}

static inline uint64_t plant_sound_id(struct game_text name) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (uint32_t i = 0; i < name.length; i++)
        hash = (hash ^ (uint8_t)name.at[i]) * UINT64_C(0x100000001b3);
    return hash;
}

static inline uint64_t plant_weather_id(void) {
    // The global scope and the length-prefixed string "weather".
    return key_hash(0, UINT32_MAX, 11, UINT64_C(0x7461657700000007), UINT64_C(0x2300000000726568));
}

static inline uint32_t plant_effect_gain(enum effect effect) {
    return (uint32_t)(bank[effect].gain * 65536.0f + 0.5f);
}

static inline float plant_weather_gain(enum plant_sky sky) {
    return sky == PLANT_SKY_CLEAR ? 0 : sky == PLANT_SKY_STORM ? 0.2f : 0.1f;
}

static inline enum effect sound_of(const struct plant_cue *cue) {
    switch (cue->kind) {
    case PLANT_CUE_PLANTED: return PLANT;
    case PLANT_CUE_WATERED: return WATER;
    case PLANT_CUE_FED: return FEED;
    case PLANT_CUE_REFILLED: return REFILL;
    case PLANT_CUE_PICKED: return PICK;
    case PLANT_CUE_NOTE:
        if (cue->note.what == PLANT_WHAT_SOLD && cue->note.coins) return SALE;
        if (cue->note.what == PLANT_WHAT_DELIVERED) return SALE;
        return EFFECT_COUNT;
    default: return EFFECT_COUNT;
    }
}

#endif
