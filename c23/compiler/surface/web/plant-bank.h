// game/audio/src/sound.rs, Audio::encode
#ifndef EXACT_WEB_PLANT_BANK_H
#define EXACT_WEB_PLANT_BANK_H
#include "../plant-life/effects.h"
#include <string.h>

static inline uint32_t web_plant_bank(uint8_t bytes[static 512]) {
    static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
    uint8_t *at = bytes;
    uint32_t buses = 1, effects = EFFECT_COUNT;
    struct game_text bus = GAME_TEXT("effects");
    memcpy(at, &buses, 4);
    memcpy(at + 4, &bus.length, 4);
    memcpy(at + 8, bus.at, bus.length);
    at += 8 + bus.length;
    memcpy(at, &effects, 4);
    at += 4;
    for (unsigned i = 0; i < EFFECT_COUNT; i++) {
        const struct source *s = &bank[i];
        if ((size_t)(at - bytes) + 38 + s->name.length > 512) return 0;
        memcpy(at, &s->name.length, 4);
        memcpy(at + 4, s->name.at, s->name.length);
        at += 4 + s->name.length;
        *at++ = 6; // FILTERED
        const float poles[] = {s->low_pass, 0};
        memcpy(at, poles, sizeof poles);
        at += sizeof poles;
        *at++ = s->wave == NOISE ? 5 : s->wave == SINE ? 1 : 4;
        if (s->wave != NOISE) {
            memcpy(at, &s->hz, 4);
            at += 4;
        }
        const float envelope[] = {s->seconds, s->attack, s->decay, s->sustain, s->release};
        memcpy(at, envelope, sizeof envelope);
        at += sizeof envelope;
    }
    return (uint32_t)(at - bytes);
}

// Every Plant Life play has the same cue kind and no source. The ledger
// keeps the least 4,096 keys, ordered by tick and then ordinal.
static inline void web_plant_remember(uint64_t keys[static 4096][5], uint32_t *count,
                                      uint64_t *beyond, uint64_t tick, uint64_t kind, uint32_t ordinal) {
    uint32_t lo = 0, hi = *count;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        const uint64_t *k = keys[mid];
        if (k[0] < tick || (k[0] == tick && k[4] <= ordinal)) lo = mid + 1;
        else hi = mid;
    }
    if (*count == 4096) {
        (*beyond)++;
        if (lo == 4096) return;
        (*count)--;
    }
    if (lo < *count)
        memmove(keys[lo + 1], keys[lo], (*count - lo) * sizeof keys[0]);
    const uint64_t key[] = {tick, kind, 0, 0, ordinal};
    memcpy(keys[lo], key, sizeof key);
    (*count)++;
}
#endif
