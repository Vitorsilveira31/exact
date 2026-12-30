// game/fixtures/plant-life-contract-web/src/lib.rs, game/sound/src/encoder.rs
// and game/audio/src/wire.rs (LLP 1183.000 F2, F8).
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "plant-bank.h"
#include <stdlib.h>
#include <string.h>

enum { KEPT = 64, LEDGER = 4096 };

struct event {
    uint64_t tick;
    uint32_t ordinal;
    enum effect effect;
};

struct delivery {
    struct event *events;
    uint32_t count, capacity, entries;
    uint64_t epoch;
};

struct web_plant_sound {
    struct delivery deliveries[KEPT];
    uint32_t first, count;
    bool collecting, begin;
    uint64_t epoch, lost, sequence, serial;
    uint32_t rate;
    float rain;
    uint8_t *bytes;
    uint32_t size, capacity;
    uint64_t counts[6];
    uint64_t keys[LEDGER][5];
    uint32_t key_count;
};

static struct delivery *current(struct web_plant_sound *x) {
    if (!x->collecting) {
        if (x->count == KEPT) {
            x->lost++;
            x->first = (x->first + 1) % KEPT;
            x->count--;
        }
        struct delivery *d = &x->deliveries[(x->first + x->count) % KEPT];
        d->epoch = x->epoch;
        d->count = d->entries = 0;
        x->count++;
        x->collecting = true;
    }
    return &x->deliveries[(x->first + x->count - 1) % KEPT];
}

void web_plant_sound_observe(struct web_plant *p, const struct plant_cue *cue) {
    if (!p->sound) return;
    struct delivery *d = current(p->sound);
    // Every delivery entry, even an inaudible one, occupies a cue ordinal.
    uint32_t ordinal = d->entries++;
    enum effect effect = sound_of(cue);
    if (effect == EFFECT_COUNT) return;
    if (d->count == d->capacity) {
        if (d->capacity > SIZE_MAX / sizeof *d->events / 2) {
            p->failed = true;
            return;
        }
        uint32_t n = d->capacity ? d->capacity * 2 : 4;
        struct event *events = realloc(d->events, n * sizeof *events);
        if (!events) {
            p->failed = true;
            return;
        }
        d->events = events;
        d->capacity = n;
    }
    d->events[d->count++] = (struct event){cue->tick, ordinal, effect};
}

void web_plant_sound_deliver(struct web_plant *p, uint32_t presentations) {
    p->presented += presentations;
    if (!p->sound) return;
    current(p->sound);
    p->sound->collecting = false;
}

void web_plant_sound_reset(struct web_plant *p) {
    // A loaded world is presented once, then synchronized with its views.
    p->presented = 1;
    struct web_plant_sound *x = p->sound;
    if (x) {
        x->collecting = false;
        x->epoch++;
        x->begin = true;
        current(x)->entries++; // Entry::Replaced
    }
    web_plant_sound_deliver(p, 1);
}

void web_plant_sound_drop(struct web_plant *p) {
    struct web_plant_sound *x = p->sound;
    if (!x) return;
    for (uint32_t i = 0; i < KEPT; i++) free(x->deliveries[i].events);
    free(x->bytes);
    free(x);
    p->sound = nullptr;
}

static bool reserve(struct web_plant_sound *x, uint32_t n) {
    if (x->capacity >= n) return true;
    uint8_t *bytes = realloc(x->bytes, n);
    if (!bytes) return false;
    x->bytes = bytes;
    x->capacity = n;
    return true;
}

static void put(struct web_plant_sound *x, const void *bytes, uint32_t n) {
    memcpy(x->bytes + x->size, bytes, n);
    x->size += n;
}

static void byte(struct web_plant_sound *x, uint8_t b) {
    x->bytes[x->size++] = b;
}

static void word(struct web_plant_sound *x, uint32_t n) {
    put(x, &n, 4);
}

static void wide(struct web_plant_sound *x, uint64_t n) {
    put(x, &n, 8);
}

static void real(struct web_plant_sound *x, float f) {
    put(x, &f, 4);
}

WEB_EXPORT(sound_new)
struct web_plant_sound *sound_new(struct game_web *s) {
    struct web_plant *p = s ? s->game : nullptr;
    if (!p || !p->world) return nullptr;
    if (p->sound) return p->sound;
    struct web_plant_sound *x = calloc(1, sizeof *x);
    if (!x || !reserve(x, 512)) {
        free(x);
        return nullptr;
    }
    p->sound = x;
    return x;
}

WEB_EXPORT(sound_sounds)
void sound_sounds(struct web_plant_sound *x) {
    if (x) x->size = web_plant_bank(x->bytes);
}

WEB_EXPORT(sound_open)
void sound_open(struct web_plant_sound *x, uint32_t rate) {
    if (!x) return;
    x->rate = rate;
    x->begin = true;
}

WEB_EXPORT(sound_close)
void sound_close(struct web_plant_sound *x) {
    if (x) x->rate = 0;
}

static void command(struct web_plant_sound *x, uint64_t tick, uint8_t kind) {
    wide(x, tick);
    word(x, 0);
    byte(x, kind);
    x->sequence++;
}

static void track(struct web_plant_sound *x, float value) {
    real(x, value);
    real(x, value);
    wide(x, 0);
    word(x, 0);
    byte(x, 0);
}

static void weather(struct web_plant_sound *x, uint64_t tick, float rain) {
    if (rain == x->rain) return;
    command(x, tick, !rain ? 3 : x->rain ? 2 : 1);
    word(x, 1); // VoiceKey::Instance
    wide(x, plant_weather_id());
    if (rain) {
        wide(x, plant_sound_id(bank[RAIN].name));
        wide(x, plant_sound_id(GAME_TEXT("effects")));
        track(x, rain);
        track(x, 1);
        byte(x, 0);
    }
    x->rain = rain;
}

static void play(struct web_plant_sound *x, const struct event *e, uint32_t base) {
    uint32_t ordinal = UINT32_MAX - (base + e->ordinal);
    uint64_t kind = plant_sound_id(GAME_TEXT("exact.audio.play"));
    command(x, e->tick, 0);
    wide(x, e->tick);
    wide(x, kind);
    byte(x, 0);
    word(x, ordinal);
    wide(x, plant_sound_id(bank[e->effect].name));
    wide(x, plant_sound_id(GAME_TEXT("effects")));
    word(x, plant_effect_gain(e->effect));
    word(x, 65536);
    byte(x, 0);
    web_plant_remember(x->keys, &x->key_count, &x->counts[4], e->tick, kind, ordinal);
    x->counts[0]++;
}

static bool encode(struct web_plant_sound *x, struct web_plant *p, uint64_t plays) {
    // A play occupies 59 bytes. The header, history, rebuild, listener
    // and weather voice together occupy at most 184 bytes.
    if (plays > (UINT32_MAX - 256) / 59 || !reserve(x, 256 + (uint32_t)plays * 59)) return false;
    uint64_t tick = p->world->tick ? p->world->tick - 1 : 0;
    bool begin = x->begin || x->lost;
    if (begin) {
        x->counts[0] = x->counts[4] = 0;
        x->counts[1]++;
        x->key_count = 0;
        x->sequence = x->serial = 0;
        x->rain = 0;
    }
    uint64_t first = x->sequence;
    word(x, 1);
    wide(x, x->counts[1]);
    word(x, x->rate);
    word(x, PLANT_HZ);
    wide(x, first);
    word(x, 0);
    if (begin) command(x, tick, 8);
    if (p->presented - x->serial > 2) {
        command(x, tick, 4);
        command(x, tick, 6);
        for (unsigned i = 0; i < 6; i++) real(x, 0);
        real(x, 1);
        x->rain = 0;
    }
    x->serial = p->presented;
    weather(x, tick, plant_weather_gain(p->world->weather.sky));
    uint32_t ordinal = 0;
    for (uint32_t i = 0; i < x->count; i++) {
        struct delivery *d = &x->deliveries[(x->first + i) % KEPT];
        if (d->epoch == x->epoch)
            for (uint32_t j = 0; j < d->count; j++) play(x, &d->events[j], ordinal);
        ordinal += d->entries;
    }
    uint32_t commands = (uint32_t)(x->sequence - first);
    memcpy(x->bytes + 28, &commands, 4);
    x->begin = false;
    return true;
}

WEB_EXPORT(sound_take)
uint32_t sound_take(struct web_plant_sound *x, struct game_web *s) {
    struct web_plant *p = s ? s->game : nullptr;
    if (!s) return 1;
    if (!x || !p || !p->world || p->sound != x)
        return web_result(s, "The sound reader belongs to another session");
    x->size = 0;
    uint64_t plays = 0, dropped = 0;
    for (uint32_t i = 0; i < x->count; i++) {
        struct delivery *d = &x->deliveries[(x->first + i) % KEPT];
        if (!x->rate || d->epoch != x->epoch) dropped += d->count;
        else plays += d->count;
    }
    if (x->rate && !encode(x, p, plays)) return web_result(s, "Could not allocate sound batch");
    x->counts[2] += dropped;
    x->counts[3] = web_paused(s);
    x->counts[5] += x->lost;
    x->lost = 0;
    x->first = x->count = 0;
    x->collecting = false;
    return 0;
}

WEB_EXPORT(sound_output)
const uint8_t *sound_output(const struct web_plant_sound *x) {
    return x ? x->bytes : nullptr;
}

WEB_EXPORT(sound_output_len)
uint32_t sound_output_len(const struct web_plant_sound *x) {
    return x ? x->size : 0;
}

WEB_EXPORT(sound_count)
uint64_t sound_count(const struct web_plant_sound *x, uint32_t i) {
    return x && i < 6 ? x->counts[i] : UINT64_MAX;
}

WEB_EXPORT(sound_keys)
const uint64_t *sound_keys(const struct web_plant_sound *x) {
    return x ? &x->keys[0][0] : nullptr;
}

WEB_EXPORT(sound_keys_len)
uint32_t sound_keys_len(const struct web_plant_sound *x) {
    return x ? x->key_count * 5 : 0;
}
#endif
