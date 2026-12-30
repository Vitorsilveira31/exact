// color/src/ramp.rs
#include "../style/style.h"


// A Rust `as u8` of a double: saturating, and NaN gives 0.
static uint8_t ramp_u8_saturate(double x) {
    return x > 0.0 ? (x < 255.0 ? (uint8_t)x : 255) : 0;
}

// `0xRRGGBBAA`, `u32::from_be_bytes`.
static uint32_t ramp_pack(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (uint32_t)r << 24 | (uint32_t)g << 16 | (uint32_t)b << 8 | a;
}

// One channel of extended linear sRGB, encoded and clipped to 0–255.
static uint8_t ramp_channel(double v) {
    double s = color_linear_to_srgb(v);
    if (s < 0.0)
        s = 0.0;
    else if (s > 1.0)
        s = 1.0;
    return ramp_u8_saturate(round(s * 255.0));
}

static uint32_t ramp_rgb(uint32_t c) {
    return c & ~0xffu;
}

static uint8_t ramp_alpha(uint32_t c) {
    return (uint8_t)c;
}

static uint32_t ramp_f32_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// The `[f32, u32]` entry of a ramp, as the host reads it.
static struct u32_x2 ramp_encode(struct f32_u32_pair e) {
    return (struct u32_x2){{ramp_f32_bits(e.first), e.second}};
}

static bool ramp_missing(const struct wide *w) {
    for (int i = 0; i < 4; i++)
        if (w->missing.at[i])
            return true;
    return false;
}

// ramp.rs:10-12
uint32_t rgba8_packed(struct rgba8 self) {
    return ramp_pack(self.r, self.g, self.b, ramp_u8_saturate(round(self.a * 255.0)));
}

// ramp.rs:16-19
uint32_t ramp_packed(struct f64_x3 c, double a) {
    return ramp_pack(ramp_channel(c.at[0]), ramp_channel(c.at[1]), ramp_channel(c.at[2]),
                     ramp_u8_saturate(round(a * 255.0)));
}

// The samples of `ramp_sample_each`, pushed in order. `emit` gets each one.
struct ramp_sampler {
    void (*emit)(void *context, float at, struct f64_x3 c, double a);
    void *context;
    uint32_t count;
    // The last stop, which ends the ramp at 1.
    float last_at;
    struct f64_x3 last_c;
    double last_a;
};

// `push_stop` of the sampling: before the first stop, a stop at 0 takes its colour.
static void ramp_sampler_push(struct ramp_sampler *s, float at, struct f64_x3 c, double a) {
    if (s->count == 0 && at > 0.0f) {
        s->emit(s->context, 0.0f, c, a);
        s->count++;
    }
    s->last_at = at;
    s->last_c = c;
    s->last_a = a;
    s->emit(s->context, at, c, a);
    s->count++;
}

// The samples of `sampled`, each given to `emit` in order.
static void ramp_sample_each(struct f32_wide_pair_list stops, struct interpolation how,
                             void (*emit)(void *context, float at, struct f64_x3 c, double a),
                             void *context) {
    const int STEPS = 16;
    struct ramp_sampler s = {.emit = emit, .context = context};
    for (uint32_t i = 0; i < stops.count; i++) {
        float at = stops.at[i].first;
        const struct wide *c = &stops.at[i].second;
        bool has_prev = i > 0;
        bool has_next = i + 1 < stops.count;
        bool missing = ramp_missing(c);
        if (has_prev && missing) {
            struct f64_x3_f64_pair p = mix(&stops.at[i - 1].second, c, 1.0, how);
            ramp_sampler_push(&s, at, p.first, p.second);
        }
        if (has_next && missing) {
            struct f64_x3_f64_pair p = mix(c, &stops.at[i + 1].second, 0.0, how);
            ramp_sampler_push(&s, at, p.first, p.second);
        } else if (!missing || !has_prev) {
            ramp_sampler_push(&s, at, wide_linear_srgb(c), c->alpha);
        }
        if (!has_next)
            continue;
        const struct wide *n = &stops.at[i + 1].second;
        float end = stops.at[i + 1].first;
        if (end <= at || (wide_equal(c, n) && how.hue != HUE_METHOD_LONGER))
            continue;
        for (int k = 1; k < STEPS; k++) {
            double t = (double)k / STEPS;
            struct f64_x3_f64_pair p = mix(c, n, t, how);
            ramp_sampler_push(&s, at + (end - at) * (float)t, p.first, p.second);
        }
    }
    if (s.count && s.last_at < 1.0f)
        s.emit(s.context, 1.0f, s.last_c, s.last_a);
}

struct ramp_u32_map {
    struct f32_u32_pair_list out;
    struct f32_u32_pair (*map)(void *context, float at, struct f64_x3 c, double a);
    void *context;
};

static void ramp_u32_emit(void *context, float at, struct f64_x3 c, double a) {
    struct ramp_u32_map *m = context;
    PUSH(&m->out, m->map(m->context, at, c, a));
}

struct ramp_style_map {
    struct f32_style_color_pair_list out;
    struct f32_style_color_pair (*map)(void *context, float at, struct f64_x3 c, double a);
    void *context;
};

static void ramp_style_emit(void *context, float at, struct f64_x3 c, double a) {
    struct ramp_style_map *m = context;
    PUSH(&m->out, m->map(m->context, at, c, a));
}

// ramp.rs:23-95
struct f32_style_color_pair_list ramp_sampled_f32_style_color_pair(
    struct f32_wide_pair_list stops, struct interpolation how,
    struct f32_style_color_pair (*map)(void *context, float, struct f64_x3, double), void *context) {
    struct ramp_style_map m = {.map = map, .context = context};
    ramp_sample_each(stops, how, ramp_style_emit, &m);
    return m.out;
}

// ramp.rs:23-95
struct f32_u32_pair_list ramp_sampled_f32_u32_pair(struct f32_wide_pair_list stops, struct interpolation how,
                                                   struct f32_u32_pair (*map)(void *context, float,
                                                                              struct f64_x3, double),
                                                   void *context) {
    struct ramp_u32_map m = {.map = map, .context = context};
    ramp_sample_each(stops, how, ramp_u32_emit, &m);
    return m.out;
}

// ramp.rs:102-162
struct f32_u32_pair_list ramp_premultiplied(struct f32_u32_pair_list stops) {
    const int STEPS = 8;
    struct f32_u32_pair_list out = {};
    for (uint32_t i = 0; i < stops.count; i++) {
        float at = stops.at[i].first;
        uint32_t c = stops.at[i].second;
        bool has_next = i + 1 < stops.count;
        if (ramp_alpha(c) == 0) {
            uint32_t left = c;
            if (i > 0)
                left = ramp_rgb(stops.at[i - 1].second);
            else if (has_next)
                left = ramp_rgb(stops.at[i + 1].second);
            uint32_t right = has_next ? ramp_rgb(stops.at[i + 1].second) : left;
            PUSH(&out, {at, left});
            if (right != left)
                PUSH(&out, {at, right});
        } else {
            PUSH(&out, {at, c});
        }
        if (!has_next)
            continue;
        uint32_t n = stops.at[i + 1].second;
        float end = stops.at[i + 1].first;
        if (ramp_alpha(c) == 0 || ramp_alpha(n) == 0 || ramp_alpha(c) == ramp_alpha(n)
            || ramp_rgb(c) == ramp_rgb(n))
            continue;
        uint8_t cc[4] = {(uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), ramp_alpha(c)};
        uint8_t nn[4] = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), ramp_alpha(n)};
        for (int k = 1; k < STEPS; k++) {
            float t = (float)k / STEPS;
            float a = (float)cc[3] + ((float)nn[3] - (float)cc[3]) * t;
            uint8_t mixed[4];
            for (int j = 0; j < 3; j++) {
                float premul = (float)cc[j] * (float)cc[3] * (1.0f - t) + (float)nn[j] * (float)nn[3] * t;
                mixed[j] = ramp_u8_saturate(roundf(premul / a));
            }
            mixed[3] = ramp_u8_saturate(roundf(a));
            PUSH(&out, {at + (end - at) * t, ramp_pack(mixed[0], mixed[1], mixed[2], mixed[3])});
        }
    }
    return out;
}

static struct f32_u32_pair ramp_baked_pack(void *context, float at, struct f64_x3 c, double a) {
    (void)context;
    return (struct f32_u32_pair){at, ramp_packed(c, a)};
}

// ramp.rs:166-169
struct u32_x2_list_option ramp_baked(struct f32_wide_pair_list stops, struct interpolation how, size_t most) {
    struct f32_u32_pair_list ramp =
        ramp_premultiplied(ramp_sampled_f32_u32_pair(stops, how, ramp_baked_pack, nullptr));
    struct f32_list positions = {};
    EACH (s, stops)
        PUSH(&positions, s->first);
    return ramp_thinned(ramp, positions, most);
}

// The first index of `ramp` whose position is not before `at` (`through` false), or not after it (`through`
// true), by Rust's `partition_point`: a binary search, so an unsorted ramp gives the same index as std.
static size_t ramp_partition(struct f32_u32_pair_list ramp, float at, bool through) {
    size_t size = ramp.count;
    if (size == 0)
        return 0;
    size_t base = 0;
    while (size > 1) {
        size_t half = size / 2;
        size_t mid = base + half;
        bool past = through ? ramp.at[mid].first <= at : ramp.at[mid].first < at;
        if (past)
            base = mid;
        size -= half;
    }
    bool past = through ? ramp.at[base].first <= at : ramp.at[base].first < at;
    return base + past;
}

// ramp.rs:173-212
// `ramp` in at most `most` entries, with the end colours and both sides of each stop kept.
// Samples between coincident stops have no width on the painted line.
struct u32_x2_list_option ramp_thinned(struct f32_u32_pair_list ramp, struct f32_list stops,
                                              size_t most) {
    if (ramp.count < 2)
        return (struct u32_x2_list_option){};
    struct u32_x2_list out = {};
    if (ramp.count <= most) {
        EACH (e, ramp)
            PUSH(&out, ramp_encode(*e));
        return (struct u32_x2_list_option){true, out};
    }
    struct size_list keep = {};
    PUSH(&keep, 0);
    PUSH(&keep, ramp.count - 1);
    for (uint32_t i = 0; i < stops.count; i++) {
        size_t first = ramp_partition(ramp, stops.at[i], false);
        size_t end = ramp_partition(ramp, stops.at[i], true);
        if (first == end)
            return (struct u32_x2_list_option){};
        PUSH(&keep, first);
        PUSH(&keep, end - 1);
    }
    SORT(&keep, size_order);
    DEDUP(&keep, size_order);
    if (keep.count > most)
        return (struct u32_x2_list_option){};
    // Split the stretches with the most remaining interpolation samples.
    while (keep.count < most) {
        bool found = false;
        uint32_t split = 0;
        size_t split_len = 0;
        for (uint32_t w = 0; w + 1 < keep.count; w++) {
            size_t lo = keep.at[w], hi = keep.at[w + 1];
            if (hi <= lo + 1 || !(ramp.at[lo].first < ramp.at[hi].first))
                continue;
            // As `max_by_key`, the last of the longest stretches wins.
            if (!found || hi - lo >= split_len) {
                found = true;
                split = w;
                split_len = hi - lo;
            }
        }
        if (!found)
            break;
        size_t mid = (keep.at[split] + keep.at[split + 1]) / 2;
        INSERT(&keep, split + 1, mid);
    }
    EACH (k, keep)
        PUSH(&out, ramp_encode(ramp.at[*k]));
    return (struct u32_x2_list_option){true, out};
}
