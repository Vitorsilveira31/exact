// game/player/src/lib.rs. Both channels carry the same unplaced effects bus.
#include "mixer.h"
#include "../plant-bank.h"

MIXER_EXPORT(player_new)
struct worklet *player_new(uint32_t rate, uint32_t hz, uint32_t delay, uint32_t hold) {
    struct worklet *w = calloc(1, sizeof *w);
    w->sound.rate = rate;
    w->sound.level = w->target = 1.0f;
    w->hz = hz;
    w->delay = delay;
    w->clock_held = hold != 0;
    game_hash_begin(w->hash);
    return w;
}

MIXER_EXPORT(player_clock)
void player_clock(struct worklet *w, uint32_t hold) {
    w->clock_held = hold != 0;
}

MIXER_EXPORT(player_pause)
void player_pause(struct worklet *w, uint32_t bits) {
    w->paused = bits;
}

MIXER_EXPORT(player_volume)
uint32_t player_volume(struct worklet *w, uint16_t level) {
    if (level > 1000) return 1;
    float target = (float)level / 1000.0f;
    if (w->paused || !w->sound.level || !w->counts[FRAMES]) {
        w->remaining = 0;
    } else if (target != w->target) {
        float current = w->target + w->slope * (float)w->remaining;
        w->remaining = w->sound.rate / 200;
        if (!w->remaining) w->remaining = 1;
        w->slope = (current - target) / (float)w->remaining;
    }
    w->target = target;
    return 0;
}

MIXER_EXPORT(player_count)
uint64_t player_count(const struct worklet *w, uint32_t which) {
    switch (which) {
    case DIGEST: {
        uint64_t hash[4];
        memcpy(hash, w->hash, sizeof hash);
        return game_hash_finish(hash, (w->counts[FRAMES] * 16) << 56);
    }
    case NEXT: return w->sound.next;
    case ARRIVED: return w->sound.arrived;
    default: return which < COUNTERS ? w->counts[which] : UINT64_MAX;
    }
}

MIXER_EXPORT(player_keys)
const uint64_t *player_keys(const struct worklet *w) {
    return w->keys[0];
}

MIXER_EXPORT(player_keys_len)
uint32_t player_keys_len(const struct worklet *w) {
    return w->key_count * WORDS;
}

void mixer_detach(struct player *p) {
    for (uint32_t i = 0; i < p->active; ++i) {
        struct voice *v = p->voices + i;
        if (p->fade < v->end - v->age) {
            v->tail = envelope(v, &p->shape[v->key.effect]);
            v->release = p->fade;
            v->end = v->age + p->fade;
        }
        v->detached = true;
    }
}

static void start(struct worklet *w, struct command c) {
    struct player *p = &w->sound;
    for (uint32_t i = 0; i < p->active; ++i) {
        const struct voice *v = p->voices + i;
        if (v->detached || v->key.effect == RAIN) continue;
        if (v->key.tick == c.tick && v->key.ordinal == c.ordinal) {
            w->counts[REPEATED]++;
            return;
        }
    }
    web_plant_remember(w->keys, &w->key_count, &w->counts[BEYOND], c.tick,
                       plant_sound_id(GAME_TEXT("exact.audio.play")), c.ordinal);
    if (p->active == SLOTS) {
        w->counts[DROPPED]++;
        return;
    }
    w->counts[STARTS]++;
    apply(p, c);
}

static void rebuild(struct player *p, uint64_t at) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < p->active; ++i) {
        struct voice *v = p->voices + i;
        if (v->key.effect == RAIN && !v->detached && v->key.tick > at) continue;
        if (kept != i) p->voices[kept] = *v;
        ++kept;
    }
    p->active = kept;
}

static void dispatch(struct worklet *w, bool late_only) {
    struct player *p = &w->sound;
    w->counts[REPEATED] += w->repeats;
    w->repeats = 0;
    bool rebuilding = false;
    while (w->head < w->count) {
        const struct event *e = w->pending + w->head;
        if (e->at > p->next || (late_only && e->at == p->next)) break;
        w->head++;
        if (e->at < p->next) w->counts[LATE_COMMANDS]++;
        switch (e->kind) {
        case PLAY:
            start(w, e->command);
            break;
        case START:
        case CHANGE:
            rebuilding = false;
            if (p->active == SLOTS && (p->voices[0].key.effect != RAIN || p->voices[0].end != UINT64_MAX))
                w->counts[DROPPED]++;
            apply(p, e->command);
            break;
        case STOP:
            apply(p, e->command);
            break;
        case REBUILD:
            rebuild(p, e->at);
            rebuilding = true;
            break;
        case SILENCE:
            mixer_detach(p);
            rebuilding = false;
            break;
        default: break;
        }
    }
    if (rebuilding) apply(p, (struct command){.effect = RAIN});
}

static void render_tick(struct worklet *w, bool audible, uint32_t shrink) {
    struct player *p = &w->sound;
    dispatch(w, false);
    mix(p, tick_frames(p) - shrink, audible);
    w->counts[TICKS]++;
    p->next++;
}

static void stretch(struct worklet *w, uint32_t frames) {
    dispatch(w, true);
    mix(&w->sound, frames, true);
    w->counts[HELD] += frames;
}

static int64_t lead(const struct player *p) {
    uint64_t gap = p->arrived < p->next ? p->next - p->arrived : p->arrived - p->next;
    if (gap > INT64_MAX) gap = INT64_MAX;
    return p->arrived < p->next ? -(int64_t)gap : (int64_t)gap;
}

static void ramp(float *samples, uint32_t n, bool rising) {
    for (uint32_t i = 0; i < n; ++i) {
        float k = (float)i / (float)n;
        samples[i] *= rising ? k : 1.0f - k;
    }
}

static void produce(struct worklet *w, uint32_t *budget) {
    struct player *p = &w->sound;
    if (!w->opened) return;
    int64_t ahead = lead(p), delay = w->delay;
    if (w->clock_held) {
        if (ahead > 0) render_tick(w, true, 0);
        return;
    }
    if (!w->counts[TICKS] && ahead < delay) return;
    if (!p->history) {
        mixer_refuse(w, "E0466", 0, nullptr);
        return;
    }
    if (ahead < delay - RESYNC) {
        w->counts[RESYNCS]++;
        stretch(w, tick_frames(p));
        return;
    }
    if (ahead > delay + RESYNC && !p->skip) {
        p->skip = (uint64_t)(ahead - delay);
        w->counts[RESYNCS]++;
        ramp(p->fifo, p->length, false);
    }
    bool fading = p->skip != 0;
    while (p->skip && *budget) {
        render_tick(w, false, 0);
        p->skip--;
        (*budget)--;
        w->counts[SKIPPED]++;
    }
    if (p->skip) return;

    uint32_t from = p->length;
    ahead = lead(p);
    if (ahead < delay - 1) stretch(w, p->fade);
    uint32_t shrink = ahead > delay + 1 ? p->fade : 0;
    if (shrink >= tick_frames(p)) {
        mixer_refuse(w, "E0471", 0, nullptr);
        return;
    }
    w->counts[SHRUNK] += shrink;
    if (ahead <= 0) w->counts[STARVED]++;
    int64_t bin = ahead < -8 ? -8 : ahead > 7 ? 7 : ahead;
    w->counts[LEADS + 8 + bin]++;
    render_tick(w, true, shrink);
    if (fading) ramp(p->fifo + from, p->fade, true);
}

MIXER_EXPORT(player_render)
const float *player_render(struct worklet *w, uint32_t frames) {
    if (frames > w->output_frames) {
        if (frames > (UINT32_C(1) << 28)) __builtin_trap();
        w->output = realloc(w->output, frames * 2 * sizeof(float));
        w->output_frames = frames;
    }
    struct player *p = &w->sound;
    uint32_t budget = SKIP;
    for (uint32_t i = 0; i < frames; ++i) {
        bool quiet = w->paused || w->counts[REFUSALS];
        uint32_t fade = p->fade ? p->fade : 1;
        float level = p->level + (quiet ? -1.0f : 1.0f) / (float)fade;
        p->level = level < 0 ? 0 : level > 1 ? 1 : level;
        if (!quiet && p->length - p->cursor <= fade) {
            p->length -= p->cursor;
            if (p->cursor) memmove(p->fifo, p->fifo + p->cursor, p->length * sizeof(float));
            p->cursor = 0;
            produce(w, &budget);
        }
        float sample = 0;
        if (p->cursor < p->length && p->level) {
            sample = p->fifo[p->cursor++] * p->level;
            uint32_t bits;
            memcpy(&bits, &sample, sizeof bits);
            game_hash_absorb(w->hash, bits);
            game_hash_absorb(w->hash, bits);
            w->counts[FRAMES]++;
        } else {
            w->counts[IDLE]++;
        }
        if (w->remaining) w->remaining--;
        sample *= w->target + w->slope * (float)w->remaining;
        w->output[i] = w->output[frames + i] = sample;
    }
    return w->output;
}
