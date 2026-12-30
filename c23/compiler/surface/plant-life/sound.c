// Plant Life's effects bus (game/fixtures/plant-life/src/host.rs) and the
// mobile output path of game/player/src/output.rs (LLP 1227 D1).
#include "sound.h"
#include "sound-mix.h"
#include <stdatomic.h>

struct batch {
    uint64_t arrived;
    uint32_t count;
    bool restart;
    // The common case fits without any allocations on the frame thread.
    struct command small[64];
    struct command *large;
};

struct plant_audio_stream {
    struct plant_runtime runtime;
    _Atomic uint32_t refs, pause, generation;
    _Atomic bool mixing, transferring;
    // Only the frame thread touches pending and the cue ordinal.
    struct command pending[COMMANDS];
    uint32_t seen, ordinal, pending_count;
    uint64_t last;
    float rain;
    struct batch slots[MAX_BATCHES];
    uint32_t head, count;
    struct player player;
};

// The live player stays a tick behind the game. Within four ticks of that
// target it can stretch or shorten a tick by one millisecond. Farther away
// it holds or skips whole ticks, with a bounded catch-up budget per chunk.
static void produce(struct player *p, uint32_t *budget) {
    if (!p->history || (!p->started && p->arrived <= p->next)) return;
    if (p->cursor) {
        p->length -= p->cursor;
        for (uint32_t i = 0; i < p->length; i++) p->fifo[i] = p->fifo[p->cursor + i];
        p->cursor = 0;
    }
    if (p->arrived < p->next && p->next - p->arrived > 3) {
        mix(p, tick_frames(p), true);
        return;
    }
    if (!p->skip && p->arrived > p->next && p->arrived - p->next > 5) {
        p->skip = p->arrived - p->next - 1;
        for (uint32_t i = 0; i < p->length; i++)
            p->fifo[i] *= 1.0f - (float)i / (float)p->length;
    }
    bool fading = p->skip != 0;
    while (p->skip && *budget) {
        tick(p, false, 0);
        p->skip--;
        (*budget)--;
    }
    if (p->skip) return;
    int32_t adjust = 0;
    if (p->arrived < p->next) adjust = (int32_t)p->fade;
    else if (p->arrived - p->next >= 3) adjust = -(int32_t)p->fade;
    uint32_t at = p->length;
    tick(p, true, adjust);
    if (fading)
        for (uint32_t i = 0; i < p->fade; i++) p->fifo[at + i] *= (float)i / (float)p->fade;
}

static void drain(struct plant_audio_stream *s) {
    struct player *p = &s->player;
    while (s->count) {
        struct batch *batch = &s->slots[s->head];
        // Defer whole batches until the mixer has room for every command.
        if (batch->count + batch->restart > COMMANDS - p->count) break;
        if (batch->restart || !p->history) {
            p->next = batch->arrived ? batch->arrived - 1 : 0;
            p->started = false;
            p->history = true;
            p->head = p->count = p->active = 0;
            p->skip = 0;
            p->cursor = p->length = 0;
        }
        p->arrived = batch->arrived;
        const struct command *src = batch->large ? batch->large : batch->small;
        for (uint32_t i = 0; i < batch->count; i++) {
            p->commands[(p->head + p->count) % COMMANDS] = src[i];
            p->count++;
        }
        s->head = (s->head + 1) % MAX_BATCHES;
        s->count--;
    }
}

struct plant_audio_stream *plant_audio_new(struct plant_runtime runtime) {
    if (!runtime.resize) return nullptr;
    struct plant_audio_stream *s = runtime.resize(runtime.context, nullptr, 0, sizeof *s);
    if (!s) return nullptr;
    __builtin_memset(s, 0, sizeof *s);
    s->runtime = runtime;
    s->refs = 1;
    return s;
}

void plant_audio_retain(struct plant_audio_stream *s) {
    if (s) atomic_fetch_add_explicit(&s->refs, 1, memory_order_relaxed);
}

void plant_audio_drop(void *stream) {
    struct plant_audio_stream *s = stream;
    if (!s || atomic_fetch_sub_explicit(&s->refs, 1, memory_order_acq_rel) != 1) return;
    for (uint32_t i = 0; i < MAX_BATCHES; i++) {
        struct command *ptr = s->slots[i].large;
        if (ptr) s->runtime.resize(s->runtime.context, ptr, sizeof s->pending, 0);
    }
    s->runtime.resize(s->runtime.context, s, sizeof *s, 0);
}

static bool acquire(_Atomic bool *busy) {
    bool expected = false;
    return atomic_compare_exchange_strong_explicit(busy, &expected, true, memory_order_acquire, memory_order_relaxed);
}

static void release(_Atomic bool *busy) {
    atomic_store_explicit(busy, false, memory_order_release);
}

bool plant_audio_configure(void *stream, uint32_t rate) {
    struct plant_audio_stream *s = stream;
    if (!s || rate < 8000 || rate > MAX_RATE) return false;
    while (!acquire(&s->mixing)) {}
    while (!acquire(&s->transferring)) {}
    prepare(&s->player, rate);
    s->head = s->count = 0;
    uint32_t generation = atomic_load_explicit(&s->generation, memory_order_relaxed) + 1;
    atomic_store_explicit(&s->generation, generation ? generation : 1, memory_order_release);
    release(&s->transferring);
    release(&s->mixing);
    return true;
}

void plant_audio_pause(void *stream, uint8_t bit, bool paused) {
    struct plant_audio_stream *s = stream;
    if (!s) return;
    if (paused) atomic_fetch_or_explicit(&s->pause, bit, memory_order_acq_rel);
    else atomic_fetch_and_explicit(&s->pause, ~(uint32_t)bit, memory_order_acq_rel);
}

uint32_t plant_audio_render(void *stream, float *left, float *right, uint32_t frames, uint32_t rate) {
    struct plant_audio_stream *s = stream;
    if (!s || !left || !right || !frames || SIZE_MAX / frames < sizeof(float)) return 0;
    size_t bytes = sizeof(float) * frames;
    uintptr_t a = (uintptr_t)left, b = (uintptr_t)right;
    if ((a < b ? b - a : a - b) < bytes) return 0;
    // A device callback never waits for the frame or control thread.
    bool acquired = acquire(&s->mixing);
    struct player *p = &s->player;
    if (!acquired || !p->rate || p->rate != rate) {
        if (acquired) release(&s->mixing);
        __builtin_memset(left, 0, bytes);
        __builtin_memset(right, 0, bytes);
        return acquired ? rate : 0;
    }
    if (acquire(&s->transferring)) {
        drain(s);
        release(&s->transferring);
    }
    bool quiet = atomic_load_explicit(&s->pause, memory_order_acquire) != 0;
    float step = (quiet ? -1.0f : 1.0f) / (float)p->fade;
    uint32_t budget = 0;
    for (uint32_t i = 0; i < frames; i++) {
        if (i % CHUNK == 0) budget = 8;
        p->level += step;
        if (p->level < 0.0f) p->level = 0.0f;
        if (p->level > 1.0f) p->level = 1.0f;
        if (!quiet && p->length - p->cursor <= p->fade) produce(p, &budget);
        float sample = p->level && p->cursor < p->length ? p->fifo[p->cursor++] * p->level : 0;
        left[i] = right[i] = sample;
    }
    release(&s->mixing);
    return 0;
}

void plant_audio_observe(struct plant_audio_stream *s, const struct plant_cue *cue) {
    if (!s || !cue) return;
    uint32_t ordinal = UINT32_MAX - s->ordinal++;
    enum effect effect = sound_of(cue);
    if (effect == EFFECT_COUNT) return;
    if (s->pending_count < COMMANDS) {
        float gain = (float)plant_effect_gain(effect) / 65536.0f;
        s->pending[s->pending_count] = (struct command){cue->tick, ordinal, effect, gain};
    }
    if (s->pending_count <= COMMANDS) s->pending_count++;
}

static bool enqueue(struct plant_audio_stream *s, uint64_t now, float rain, bool restart) {
    bool weather = restart ? rain != 0 : rain != s->rain;
    uint32_t count = s->pending_count + weather;
    if (count + restart > COMMANDS || s->count == MAX_BATCHES) return false;
    struct batch *batch = &s->slots[(s->head + s->count) % MAX_BATCHES];
    if (!batch->large && count > sizeof batch->small / sizeof *batch->small) {
        batch->large = s->runtime.resize(s->runtime.context, nullptr, 0, sizeof s->pending);
        if (!batch->large) return false;
    }
    struct command *dst = batch->large ? batch->large : batch->small;
    __builtin_memcpy(dst, s->pending, s->pending_count * sizeof *dst);
    if (weather) dst[s->pending_count] = (struct command){now ? now - 1 : 0, 0, RAIN, rain};
    batch->restart = restart;
    batch->arrived = now;
    batch->count = count;
    s->count++;
    return true;
}

void plant_audio_send(struct plant_audio_stream *s, const struct plant_world *w) {
    if (!s || !w) return;
    float rain = plant_weather_gain(w->weather.sky);
    while (!acquire(&s->transferring)) {}
    uint32_t generation = atomic_load_explicit(&s->generation, memory_order_acquire);
    if (generation) {
        bool restart = generation != s->seen || w->tick < s->last;
        // A drop starts a fresh history on the next frame and restates the weather.
        s->seen = enqueue(s, w->tick, rain, restart) ? generation : 0;
        s->last = w->tick;
        s->rain = rain;
    }
    release(&s->transferring);
    s->ordinal = s->pending_count = 0;
}
