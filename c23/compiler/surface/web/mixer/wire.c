// game/audio/src/wire.rs and game/audio/src/mixer/admit.rs, for Plant Life.
#include "mixer.h"
#include "../plant-bank.h"

static void argument(struct worklet *w, uint64_t value) {
    w->message[w->message_length++] = 1;
    memcpy(w->message + w->message_length, &value, sizeof value);
    w->message_length += sizeof value;
}

uint32_t mixer_refuse(struct worklet *w, const char code[6], uint32_t count, const uint64_t *args) {
    if (!w->counts[REFUSALS]++) {
        w->message[0] = 0;
        memcpy(w->message + 1, code, 5);
        w->message_length = 6;
        for (uint32_t i = 0; i < count; i++) argument(w, args[i]);
    }
    return 1;
}

static uint32_t rejected(struct worklet *w, const char code[6], uint64_t sequence, uint64_t tick, uint64_t id) {
    mixer_refuse(w, "E0457", 2, (uint64_t[]){sequence, tick});
    w->message[w->message_length++] = 5;
    memcpy(w->message + w->message_length, code, 5);
    w->message_length += 5;
    if (memcmp(code, "E0459", 5)) argument(w, id);
    return 1;
}

MIXER_EXPORT(player_message)
const uint8_t *player_message(const struct worklet *w) {
    return w->message;
}

MIXER_EXPORT(player_message_len)
uint32_t player_message_len(const struct worklet *w) {
    return w->message_length;
}

MIXER_EXPORT(player_input)
uint8_t *player_input(struct worklet *w, uint32_t len) {
    if (len > w->input_length) {
        w->input = realloc(w->input, len);
        if (!w->input) __builtin_trap();
        memset(w->input + w->input_length, 0, len - w->input_length);
    }
    w->input_length = len;
    return w->input;
}

MIXER_EXPORT(player_open)
uint32_t player_open(struct worklet *w) {
    uint8_t bytes[512];
    uint32_t length = web_plant_bank(bytes);
    uint32_t i = 0;
    while (i < length && i < w->input_length && bytes[i] == w->input[i]) ++i;
    if (!length || i != length || i != w->input_length)
        return mixer_refuse(w, "E0472", 1, (uint64_t[]){i});
    if (!w->sound.rate)
        return mixer_refuse(w, "E0482", 0, nullptr);
    if (w->sound.rate > MAX_RATE)
        return mixer_refuse(w, "E0470", 1, (uint64_t[]){w->sound.rate / PLANT_HZ});
    if (!w->hz || w->hz > w->sound.rate)
        return mixer_refuse(w, "E0452", 1, (uint64_t[]){w->hz});
    if (w->hz != PLANT_HZ)
        return mixer_refuse(w, "E0467", 2, (uint64_t[]){PLANT_HZ, w->hz});
    prepare(&w->sound, w->sound.rate);
    w->opened = true;
    return 0;
}

struct reader {
    const uint8_t *bytes;
    uint32_t length, at;
    bool failed;
};

static uint64_t take(struct reader *r, uint32_t n) {
    if (r->failed || n > r->length - r->at) {
        r->failed = true;
        return 0;
    }
    uint64_t result = 0;
    memcpy(&result, r->bytes + r->at, n);
    r->at += n;
    return result;
}

static uint32_t word(struct reader *r) { return (uint32_t)take(r, 4); }

static float real(struct reader *r) {
    uint32_t bits = word(r);
    float value;
    memcpy(&value, &bits, sizeof value);
    if (!__builtin_isfinite(value)) r->failed = true;
    return value;
}

static float constant(struct reader *r) {
    float value = real(r);
    if (real(r) != value || take(r, 8) || word(r) || take(r, 1)) r->failed = true;
    return value;
}

static uint32_t invalid(struct worklet *w, uint32_t at) {
    return mixer_refuse(w, "E0450", 1, (uint64_t[]){at});
}

static uint32_t decode(struct reader *r, struct worklet *w, uint64_t sequence, struct event *e) {
    e->at = take(r, 8);
    uint32_t offset = r->at;
    if (word(r)) return invalid(w, offset);
    e->kind = (enum kind)take(r, 1);
    if (r->failed) return invalid(w, r->at);
    struct command *c = &e->command;
    c->tick = e->at;
    switch (e->kind) {
    case LISTENER:
        for (unsigned i = 0; i < 7; ++i) real(r);
        break;
    case HISTORY:
    case REBUILD:
    case SILENCE:
        break;
    case PLAY:
    case START:
    case CHANGE:
    case STOP: {
        if (e->kind == PLAY) {
            c->tick = take(r, 8);
            if (take(r, 8) != plant_sound_id(GAME_TEXT("exact.audio.play")) || take(r, 1))
                return invalid(w, r->at);
            c->ordinal = word(r);
        } else {
            if (word(r) != 1 || take(r, 8) != plant_weather_id()) return invalid(w, r->at);
            c->effect = RAIN;
            if (e->kind == STOP) break;
        }
        uint64_t sound = take(r, 8);
        uint64_t bus = take(r, 8);
        if (r->failed) return invalid(w, r->at);
        unsigned i = 0;
        while (i < EFFECT_COUNT && sound != plant_sound_id(bank[i].name)) ++i;
        if (i == EFFECT_COUNT) return rejected(w, "E0464", sequence, e->at, sound);
        if (bus != plant_sound_id(GAME_TEXT("effects"))) return rejected(w, "E0463", sequence, e->at, bus);
        c->effect = (enum effect)i;
        if (e->kind == PLAY) {
            c->gain = (float)word(r) / 65536.0f;
            if (i == RAIN || word(r) != 65536) return invalid(w, r->at);
        } else {
            c->gain = constant(r);
            if (i != RAIN || constant(r) != 1.0f) return invalid(w, r->at);
            if (c->gain < 0 || c->gain >= 256) return rejected(w, "E0462", sequence, e->at, sound);
        }
        if (take(r, 1)) return invalid(w, r->at - 1);
        break;
    }
    default: return invalid(w, r->at - 1);
    }
    return r->failed ? invalid(w, r->at) : 0;
}

static void enqueue(struct worklet *w, struct event e) {
    if (e.kind == REBUILD) {
        uint32_t keep = 0;
        for (uint32_t i = 0; i < w->count; i++) {
            struct event row = w->pending[i];
            if (row.at > e.at && row.kind != PLAY && row.kind != SILENCE) continue;
            w->pending[keep++] = row;
        }
        w->count = keep;
    }
    // Sequence breaks ties. Insert after the last command at this tick.
    uint32_t i = w->count++;
    while (i && w->pending[i - 1].at > e.at) {
        w->pending[i] = w->pending[i - 1];
        --i;
    }
    w->pending[i] = e;
}

MIXER_EXPORT(player_push)
uint32_t player_push(struct worklet *w, uint64_t arrived) {
    if (!w->opened || w->counts[REFUSALS]) return 1;
    struct reader r = {.bytes = w->input, .length = w->input_length};
    if (word(&r) != 1) return invalid(w, 0);
    uint64_t history = take(&r, 8);
    uint32_t rate = word(&r);
    uint32_t hz = word(&r);
    uint64_t first = take(&r, 8);
    uint32_t n = word(&r);
    if (r.failed) return invalid(w, r.at);
    if (!rate || !hz || hz > rate) return invalid(w, 12);
    if (rate != w->sound.rate) return mixer_refuse(w, "E0451", 2, (uint64_t[]){rate, w->sound.rate});
    if (n > (r.length - r.at) / 13 || n > UINT64_MAX - first) return invalid(w, r.at);
    bool begins = !w->sound.history || history != w->history;
    if (begins && (!n || first || r.bytes[r.at + 12] != HISTORY))
        return mixer_refuse(w, "E0453", 1, &history);
    if (history < w->history) return mixer_refuse(w, "E0454", 2, (uint64_t[]){history, w->history});
    if (hz != w->hz) return mixer_refuse(w, "E0455", 3, (uint64_t[]){history, w->hz, hz});
    if (!begins && first > w->expected)
        return mixer_refuse(w, "E0456", 2, (uint64_t[]){first, w->expected});

    uint64_t skip = begins ? 0 : w->expected - first;
    if (skip > n) skip = n;
    uint32_t queued = begins ? 0 : w->count - w->head;
    uint64_t capacity = (uint64_t)queued + n - skip;
    if (capacity > w->capacity) {
        if (capacity > SIZE_MAX / sizeof *w->pending) return invalid(w, r.at);
        struct event *events = realloc(w->pending, capacity * sizeof *events);
        if (!events) return mixer_refuse(w, "E0470", 1, &capacity);
        w->pending = events;
        w->capacity = (uint32_t)capacity;
    }
    if (queued && w->head)
        memmove(w->pending, w->pending + w->head, queued * sizeof *w->pending);
    w->head = 0;
    w->count = queued;
    uint64_t origin = 0;
    for (uint32_t i = 0; i < n; ++i) {
        struct event e = {};
        if (decode(&r, w, first + i, &e)) return 1;
        if (i < skip) continue;
        if (e.kind == HISTORY) {
            if (i || !begins) return rejected(w, "E0459", first + i, e.at, 0);
            origin = e.at;
        } else {
            enqueue(w, e);
        }
    }
    if (r.at != r.length) return invalid(w, r.at);
    struct player *p = &w->sound;
    if (begins) {
        mixer_detach(p);
        p->history = true;
        p->next = origin;
        p->arrived = arrived;
        p->skip = 0;
        w->history = history;
        w->expected = 0;
        w->counts[BEYOND] = 0;
        w->key_count = 0;
    }
    if (p->arrived < p->next) w->counts[LATE_BATCHES]++;
    if (p->arrived < arrived) p->arrived = arrived;
    if (w->expected < first + n) w->expected = first + n;
    w->repeats += skip;
    return 0;
}
