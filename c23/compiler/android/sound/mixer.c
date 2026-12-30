// android/sound/src/mixer.rs and ring.rs
#include "mixer.h"
#include <math.h>
#include <string.h>

bool sound_send(struct sound_mixer *m, const uint8_t *bytes, size_t length) {
    while (length >= sizeof(struct sound_record)) {
        unsigned at = atomic_load_explicit(&m->written, memory_order_relaxed);
        if (at - atomic_load_explicit(&m->read, memory_order_acquire) == SOUND_RECORDS)
            return false;
        memcpy(&m->operations[at % SOUND_RECORDS], bytes, sizeof(struct sound_record));
        atomic_store_explicit(&m->written, at + 1, memory_order_release);
        bytes += sizeof(struct sound_record);
        length -= sizeof(struct sound_record);
    }
    return true;
}

bool sound_busy(const struct sound_mixer *m) {
    unsigned written = atomic_load_explicit(&m->written, memory_order_acquire);
    return written != atomic_load_explicit(&m->read, memory_order_acquire)
           || atomic_load_explicit(&m->active, memory_order_acquire) > 0;
}

void sound_clear(struct sound_mixer *m) {
    // The owner has closed the stream, so the callback cannot be reading.
    atomic_store(&m->read, atomic_load(&m->written));
    m->count = 0;
    atomic_store_explicit(&m->active, 0, memory_order_release);
}

static void glide(struct sound_glide *g, double to, double frames) {
    if (isnan(to))
        return;
    g->to = to;
    g->left = (uint32_t)fmin(fmax(frames, 0.), UINT32_MAX);
    if (g->left)
        g->step = (to - g->now) / frames;
    else
        g->now = to;
}

static void advance(struct sound_glide *g) {
    if (g->left)
        g->now = --g->left ? g->now + g->step : g->to;
}

static void apply(struct sound_mixer *m, struct sound_record r, double per_ms) {
    unsigned kind = r.kind & 0xff;
    if (kind == SOUND_PLAY || kind == SOUND_LOOP) {
        size_t clip = r.kind >> 8;
        if (m->count == SOUND_VOICES || clip >= m->clip_count || !m->clips[clip].frames) {
            atomic_fetch_add_explicit(&m->dropped, 1, memory_order_relaxed);
            return;
        }
        m->voices[m->count++] = (struct sound_voice){
            .id = r.id,
            .clip = clip,
            .start = r.at,
            .end = INFINITY,
            .looped = kind == SOUND_LOOP,
            .gain = {.now = r.gain, .to = r.gain},
            .rate = {.now = r.rate, .to = r.rate},
            .pan = {.now = r.pan, .to = r.pan},
        };
        return;
    }
    for (unsigned i = 0; i < m->count; i++) {
        struct sound_voice *v = &m->voices[i];
        if (v->id != r.id)
            continue;
        if (r.kind == SOUND_END)
            v->end = fmin(v->end, r.at);
        else {
            double frames = round(r.ramp * per_ms);
            glide(&v->gain, r.gain, frames);
            glide(&v->rate, r.rate, frames);
            glide(&v->pan, r.pan, frames);
        }
        return;
    }
}

struct sides {
    double ll, lr, rl, rr;
};

// Equal-power panning follows the Web Audio StereoPannerNode algorithm.
static struct sides place(double pan, bool stereo) {
    double along = !stereo ? (pan + 1.) / 2. : pan <= 0 ? pan + 1. : pan;
    double angle = along * 0x1.921fb54442d18p0;
    double left = cos(angle), right = sin(angle);
    if (!stereo)
        return (struct sides){left, right, 0., 0.};
    return pan <= 0 ? (struct sides){1., 0., left, right} : (struct sides){left, right, 0., 1.};
}

static double sample(const struct sound_clip *clip, size_t at, size_t next, unsigned side, double part) {
    double from = clip->samples[at * clip->channels + side];
    double to = next < clip->frames ? clip->samples[next * clip->channels + side] : 0.;
    return from + (to - from) * part;
}

static void mix(struct sound_voice *v, const struct sound_clip *clip, float *out, unsigned frames,
                double rate) {
    bool stereo = clip->channels == 2;
    struct sides sides = place(v->pan.now, stereo);
    for (unsigned i = 0; i < frames; i++, out += 2) {
        if (!(v->position >= 0 && v->position < clip->frames))
            return;
        size_t at = v->position, next = at + 1;
        if (v->looped && next == clip->frames)
            next = 0;
        double part = v->position - at;
        double left = sample(clip, at, next, 0, part);
        double right = stereo ? sample(clip, at, next, 1, part) : 0.;
        out[0] += (float)((left * sides.ll + right * sides.rl) * v->gain.now);
        out[1] += (float)((left * sides.lr + right * sides.rr) * v->gain.now);
        v->position += v->rate.now * clip->rate / rate;
        if (v->looped)
            v->position = fmod(v->position, clip->frames);
        advance(&v->gain);
        advance(&v->rate);
        if (v->pan.left) {
            advance(&v->pan);
            sides = place(v->pan.now, stereo);
        }
    }
}

static unsigned frame(double time, double heard, double per_ms) {
    return (unsigned)fmin(1e9, fmax(0., round((time - heard) * per_ms)));
}

void sound_render(struct sound_mixer *m, float *out, uint32_t frames, double rate, double heard, double now) {
    memset(out, 0, (size_t)frames * 2 * sizeof(float));
    double per_ms = rate / 1000.;
    unsigned at = atomic_load_explicit(&m->read, memory_order_relaxed);
    while (at != atomic_load_explicit(&m->written, memory_order_acquire)) {
        // Busy must see either the record or a live voice while it changes hands.
        atomic_store_explicit(&m->active, 1, memory_order_release);
        struct sound_record r = m->operations[at % SOUND_RECORDS];
        atomic_store_explicit(&m->read, ++at, memory_order_release);
        apply(m, r, per_ms);
    }
    unsigned kept = 0;
    for (unsigned i = 0; i < m->count; i++) {
        struct sound_voice *v = &m->voices[i];
        if (!v->started && !v->looped && isfinite(v->start) && v->start + 250. < now) {
            atomic_fetch_add_explicit(&m->dropped, 1, memory_order_relaxed);
            continue;
        }
        unsigned first = v->started ? 0 : frame(v->start, heard, per_ms);
        unsigned end = frame(v->end, heard, per_ms);
        if (end <= first)
            continue;
        unsigned last = end < frames ? end : frames;
        if (first < last) {
            v->started = true;
            const struct sound_clip *clip = &m->clips[v->clip];
            mix(v, clip, out + first * 2, last - first, rate);
            if (!(v->position < clip->frames) || last != frames)
                continue;
        }
        if (kept != i)
            m->voices[kept] = *v;
        kept++;
    }
    m->count = kept;
    atomic_store_explicit(&m->active, kept, memory_order_release);
}
