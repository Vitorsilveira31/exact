// game/web/src/{exports,lib}.rs and game/session/src/{clock,live}.rs
#include "worker.h"
#include "frame.h"
#include "inputs.h"
#include "../hosted/codec.h"
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../plant-life/balance.h"
#include "../plant-life/draw.h"
#include "../render-core/pools.h"
#else
#include "../vector-swarm/sim.h"
#endif
#include <stdlib.h>
#include <string.h>
#include <math.h>

enum { CAP = 4, SECOND = 1000000000 };

struct resource {
    uint32_t handle;
    enum game_kind kind;
};

struct web_state {
    uint32_t room;
    struct web_encoded output;
    struct resource *resources;
    uint32_t count, capacity;
    const char *refusal;
    uint32_t refusal_len;
    uint8_t receipt[1024];
    uint64_t last, owed;
    double stamp;
    bool running, stamped, poisoned, dirty, nudged, settled, resume;
};

// game/data/src/refusal.rs and game/web/refusal.mjs. The page owns the
// sentences and uses the leading zero to distinguish typed data from text.
static uint32_t refuse(struct game_web *s, struct web_problem problem) {
    struct web_state *state = s->state;
    struct codec c = {.write = state->receipt, .size = sizeof state->receipt};
    fixed(&c, 0, 1);
    literal(&c, problem.code);
    if (problem.cause) {
        fixed(&c, 5, 1);
        literal(&c, problem.cause);
    }
    for (uint32_t i = 0; i < problem.count; ++i) {
        fixed(&c, 1, 1);
        fixed(&c, problem.numbers[i], 8);
    }
    if (problem.text.at) {
        fixed(&c, 3, 1);
        struct hosted_section text = {(const uint8_t *)problem.text.at, problem.text.length};
        section(&c, &text);
    }
    state->refusal = c.failed ? "E0002" : (const char *)state->receipt;
    state->refusal_len = c.failed ? 5 : c.at;
    return state->poisoned ? 2 : 1;
}

uint32_t web_result(struct game_web *s, const char *refusal) {
    size_t length = refusal ? strlen(refusal) : 0;
    if (length == 5 && refusal[0] == 'E')
        return refuse(s, (struct web_problem){.code = refusal});
    s->state->refusal = refusal;
    s->state->refusal_len = length;
    return s->state->poisoned ? 2 : refusal != nullptr;
}

uint8_t *web_output(struct game_web *s, size_t length) {
    struct web_encoded *out = &s->state->output;
    if (!out->bytes || length > out->capacity) {
        size_t size = length < 128 ? 128 : length;
        uint8_t *bytes = realloc(out->bytes, size);
        if (!bytes) {
            web_result(s, "E0101");
            return nullptr;
        }
        out->bytes = bytes;
        out->capacity = size;
    }
    out->length = length;
    out->staged = out->arena_len = 0;
    return out->bytes;
}

WEB_EXPORT(output) const uint8_t *session_output(struct game_web *s) {
    return s->state->poisoned ? nullptr : s->state->output.bytes;
}
WEB_EXPORT(output_len) uint32_t session_output_len(struct game_web *s) {
    return s->state->poisoned ? 0 : s->state->output.length;
}
WEB_EXPORT(output_staged) uint32_t session_staged(struct game_web *s) {
    return s->state->poisoned ? 0 : s->state->output.staged;
}
WEB_EXPORT(output_arena_len) uint32_t session_arena_len(struct game_web *s) {
    return s->state->poisoned ? 0 : s->state->output.arena_len;
}
WEB_EXPORT(panicked) bool session_panicked(struct game_web *s) {
    return s->state->poisoned;
}
WEB_EXPORT(panic_len) uint32_t session_panic_len(void) {
    return 0;
}
WEB_EXPORT(panic_message) const char *session_panic_message(void) {
    return nullptr;
}
WEB_EXPORT(message) const char *session_message(struct game_web *s) {
    return s->state->refusal;
}
WEB_EXPORT(message_len) uint32_t session_message_len(struct game_web *s) {
    return s->state->refusal_len;
}

WEB_EXPORT(allocate) uint8_t *session_allocate(struct game_web *s, uint32_t length) {
    struct web_state *state = s->state;
    if (state->poisoned)
        return nullptr;
    if (!s->bytes || length > state->room) {
        uint32_t room = length < 64 ? 64 : length;
        uint8_t *bytes = realloc(s->bytes, room);
        if (!bytes) {
            web_result(s, "E0101");
            return nullptr;
        }
        state->room = room;
        s->bytes = bytes;
    }
    if (length > s->length)
        memset(s->bytes + s->length, 0, length - s->length);
    s->length = length;
    web_result(s, nullptr);
    return s->bytes;
}

WEB_EXPORT(session_free) void session_free(struct game_web *s) {
    if (!s)
        return;
    if (s->state) {
        web_bridge_drop(s);
        game_web_drop(s);
        web_encoded_drop(&s->state->output);
        free(s->state->resources);
        free(s->state);
    }
    web_inputs_drop(s->inputs);
    free(s->bytes);
    free(s);
}

WEB_EXPORT(session_new) struct game_web *session_new(uint32_t generation, uint64_t identity) {
    struct game_web *s = calloc(1, sizeof *s);
    if (!s)
        return nullptr;
    s->generation = generation;
    s->view.generation = generation;
    s->view.format = GAME_RGBA8_UNORM;
    s->identity = identity;
    s->state = calloc(1, sizeof *s->state);
    s->inputs = calloc(1, sizeof *s->inputs);
    if (!s->state || !s->inputs || game_web_new(s)) {
        session_free(s);
        return nullptr;
    }
    return s;
}

WEB_EXPORT(set_capabilities) void session_capabilities(struct game_web *s, uint32_t bits) {
    s->capabilities = bits;
    s->view.indirect = (bits & 1) != 0;
}

void web_history_reset(struct game_web *s) {
    ++s->history;
    s->state->stamped = false;
    s->state->resume = false;
    s->state->nudged = s->state->dirty = true;
}

WEB_EXPORT(make) uint32_t session_make(struct game_web *s) {
    if (s->made)
        return web_result(s, "E0102");
    if (s->length < 8)
        return web_result(s, "E0103");
    uint64_t seed;
    memcpy(&seed, s->bytes + s->length - 8, sizeof seed);
    struct codec start = {.read = s->bytes, .size = s->length - 8};
#if EXACT_WORLD_PLANT_LIFE
    // Origin::supplied accepts a counted sequence of keyed records. The
    // garden registers no simulation content, so the keys have no user here.
    uint32_t count = bits(&start, 0, 4);
    for (uint32_t i = 0; i < count && !start.failed; ++i) {
        bits(&start, 0, 8);
        struct hosted_section record = {};
        section(&start, &record);
    }
    if (start.failed)
        return refuse(s, (struct web_problem){"E0104", "E0120", 1, {start.size}, {}});
#endif
    const uint8_t *args = start.read + start.at;
    uint32_t length = start.size - start.at;
    const char *error = game_web_make(s, args, length, seed);
    if (error && !strcmp(error, "E0104"))
        return refuse(s, web_argument_problem(error, args, length));
    if (!error) {
        s->made = true;
        s->seed = seed;
        web_history_reset(s);
    }
    return web_result(s, error);
}

static uint32_t sized(struct game_web *s, float width, float height, float scale) {
    if (!s->made)
        return web_result(s, "E0100");
    float w = width * scale + 0.5f, h = height * scale + 0.5f;
    if (!(width > 0 && height > 0 && scale > 0 && w >= 1 && w < 8193 && h >= 1 && h < 8193))
        return web_result(s, "E0106");
    uint8_t *out = web_output(s, 8);
    if (!out)
        return 1;
    s->width = width;
    s->height = height;
    s->scale = scale;
    s->view.width = (uint32_t)w;
    s->view.height = (uint32_t)h;
    memcpy(out, &s->view.width, 4);
    memcpy(out + 4, &s->view.height, 4);
    s->attached = true;
    s->state->dirty = true;
    return web_result(s, nullptr);
}

WEB_EXPORT(attach) uint32_t session_attach(struct game_web *s, uint32_t id, float w, float h, float scale) {
    if (id || s->attached)
        return web_result(s, id ? "E0108" : "E0105");
    return sized(s, w, h, scale);
}

WEB_EXPORT(resize) uint32_t session_resize(struct game_web *s, uint32_t id, float w, float h, float scale) {
    if (id || !s->attached)
        return web_result(s, "E0107");
    return sized(s, w, h, scale);
}

// Detach retires the renderer in reverse creation order before a new attach.
static bool observe(struct web_state *state, const struct game_command *command) {
#if EXACT_WORLD_PLANT_LIFE
    if (game_model_resident(command->handle))
        return true;
#endif
    if (command->op == GAME_DESTROY) {
        for (uint32_t i = state->count; i; --i) {
            struct resource *r = state->resources + i - 1;
            if (r->handle == command->handle && r->kind == command->destroy) {
                memmove(r, r + 1, (state->count - i) * sizeof *r);
                --state->count;
                break;
            }
        }
        return true;
    }
    enum game_kind kind;
    if (command->op <= GAME_CREATE_RENDER_PIPELINE)
        kind = (enum game_kind)command->op;
    else if (command->op == GAME_CREATE_BAKED_SHADER_MODULE)
        kind = GAME_SHADER_MODULE;
    else if (command->op == GAME_CREATE_COMPUTE_PIPELINE)
        kind = GAME_COMPUTE_PIPELINE;
    else
        return true;
    if (state->count == state->capacity) {
        if (state->capacity > UINT32_MAX / 2 / sizeof(struct resource))
            return false;
        uint32_t room = state->capacity ? state->capacity * 2 : 64;
        struct resource *next = realloc(state->resources, room * sizeof *next);
        if (!next)
            return false;
        state->resources = next;
        state->capacity = room;
    }
    state->resources[state->count++] = (struct resource){command->handle, kind};
    return true;
}

static uint32_t encode(struct game_web *s, struct game_frame *frame, bool live) {
    struct web_state *state = s->state;
    frame->generation = s->generation;
    for (uint32_t i = 0; i < frame->count; ++i) {
        struct game_command *command = &frame->commands[i];
        if (command->op == GAME_PRESENT)
            command->present.surface = 0;
        if (!observe(state, command))
            return web_result(s, "E0101");
    }
    bool ok = live ? web_encode_frame(frame, &state->output) : web_encode_owned(frame, &state->output);
    if (!ok)
        state->poisoned = true;
    return web_result(s, ok ? nullptr : "Could not serialize the GPU frame");
}

uint32_t web_frame(struct game_web *s, struct game_frame *frame) {
    return encode(s, frame, false);
}

WEB_EXPORT(frame) uint32_t session_frame(struct game_web *s, uint32_t id, float phase) {
    if (!s->made || id || !s->attached)
        return web_result(s, s->made ? "E0107" : "E0100");
    if (!(phase >= 0 && phase <= 1))
        return web_result(s, "E0112");
    struct game_frame frame = {};
    s->view.phase = phase;
    ++s->view.submission;
    const char *error = game_web_draw(s, &frame, s->view);
    uint32_t result = error ? web_result(s, error) : encode(s, &frame, true);
    game_frame_drop(&frame);
    if (!result)
        s->state->dirty = false;
    return result;
}

WEB_EXPORT(detach) uint32_t session_detach(struct game_web *s, uint32_t id) {
    if (id || !s->attached)
        return web_result(s, "E0107");
    struct game_frame frame = {};
    for (uint32_t i = s->state->count; i; --i) {
        const struct resource *r = &s->state->resources[i - 1];
        if (!game_frame_push(
                &frame, (struct game_command){.op = GAME_DESTROY, .handle = r->handle, .destroy = r->kind})) {
            game_frame_drop(&frame);
            return web_result(s, "E0101");
        }
    }
    uint32_t result = web_frame(s, &frame);
    game_frame_drop(&frame);
    if (!result) {
        web_encoded_detach(&s->state->output);
        s->attached = false;
#if EXACT_WORLD_PLANT_LIFE
        struct web_plant *garden = s->game;
        plant_visual_detach(garden->visual);
#else
        game_web_rebuild(s);
#endif
    }
    return result;
}

WEB_EXPORT(rebuild) uint32_t session_rebuild(struct game_web *s, uint32_t generation) {
    if (generation <= s->generation)
        return web_result(s, "E0115");
    s->generation = s->view.generation = generation;
    s->state->dirty = true;
    s->state->count = 0;
    if (s->made)
        game_web_rebuild(s);
    return web_result(s, nullptr);
}

WEB_EXPORT(next_tick) uint64_t session_next_tick(struct game_web *s) {
    return s->made && !s->state->poisoned ? s->tick : UINT64_MAX;
}

WEB_EXPORT(stamp) void session_stamp(struct game_web *s, double at) {
    s->state->stamped = isfinite(at);
    s->state->stamp = at;
}

// Resume releases the loaded controls just before the first new input or
// advance. Inspection between load and that point still sees the saved world.
static bool resume(struct game_web *s) {
#if EXACT_WORLD_PLANT_LIFE
    if (s->state->resume) {
        if (!web_holding(s) || !web_release_saved(s, s->state->output.bytes, s->state->output.length))
            return false;
        s->state->resume = false;
        s->state->nudged = true;
    }
#else
    (void)s;
#endif
    return true;
}

static bool flush(struct game_web *s) {
    return !s->inputs->stamped_count || (resume(s) && web_flush(s, 0, 0));
}

WEB_EXPORT(input) uint32_t session_input(struct game_web *s) {
    bool stamped = s->state->stamped;
    s->state->stamped = false;
    if (!s->made)
        return web_result(s, "E0100");
    if (!stamped && !resume(s))
        return web_result(s, "E0101");
    if (!web_queue_event(s->inputs, s->bytes, s->length, s->tick, stamped, s->state->stamp))
        return refuse(s, web_input_problem(s));
    s->state->nudged = true;
    return web_result(s, nullptr);
}

static bool arriving(struct game_web *s) {
#if EXACT_WORLD_PLANT_LIFE
    return !web_plant_arrived(s);
#else
    (void)s;
    return false;
#endif
}

// Pending argument changes affect the clock immediately. They become the
// world's saved arguments only when the first unpaused tick admits them.
bool web_paused(const struct game_web *s) {
    bool value = s->paused;
#if EXACT_WORLD_PLANT_LIFE
    const struct web_inputs *in = s->inputs;
    for (uint32_t i = 0; i < in->count && in->queue[i].at == s->tick; ++i)
        if (in->queue[i].kind == WEB_ARGUMENTS)
            value = in->queue[i].message.payload[0];
#endif
    return value;
}

static const char *advance(struct game_web *s, uint64_t count, double now, uint32_t *ran) {
    if (ran && !count)
        return nullptr;
#if EXACT_WORLD_PLANT_LIFE
    if (arriving(s))
        return web_plant_advance_assets(s);
    if (!resume(s))
        return "E0101";
    uint64_t before = s->tick;
#endif
    bool placed = ran && s->inputs->stamped_count;
    for (uint64_t left = count; left; --left) {
        if (ran && !web_flush(s, now, left))
            return "E0101";
        s->state->nudged = false;
        if (web_paused(s)) {
#if EXACT_WORLD_PLANT_LIFE
            if (placed)
                web_plant_sound_deliver(s->game, 1);
#endif
            if (ran)
                *ran += placed ? 1 : (uint32_t)left;
            break;
        }
        const char *error = web_input_tick(s, placed || left == 1);
        if (error) {
            s->state->poisoned = true;
            return error;
        }
        if (ran)
            ++*ran;
        ++s->tick;
        s->state->settled = false;
#if EXACT_WORLD_PLANT_LIFE
        if (placed)
            web_plant_sound_deliver(s->game, 1);
#endif
        if (placed && web_paused(s))
            break;
    }
#if EXACT_WORLD_PLANT_LIFE
    if (!placed)
        web_plant_sound_deliver(s->game, s->tick - before > 1 ? 2 : 1);
#endif
    return nullptr;
}

WEB_EXPORT(advance) uint32_t session_advance(struct game_web *s, uint64_t count) {
    if (!s->made)
        return web_result(s, "E0100");
    if (!flush(s))
        return web_result(s, "E0101");
    return web_result(s, advance(s, count, 0, nullptr));
}

WEB_EXPORT(clock) uint32_t session_clock(struct game_web *s, uint32_t how) {
    if (how & 1) {
        if (!flush(s))
            return web_result(s, "E0101");
        // Suspension skips wall time without losing the fraction already earned.
        s->state->running = false;
    }
    if (how & 2)
        s->state->nudged = true;
    return web_result(s, nullptr);
}

WEB_EXPORT(live) uint32_t session_live(struct game_web *s, double now) {
    if (!s->made)
        return web_result(s, "E0100");
    if (!(isfinite(now) && now >= 0))
        return web_result(s, "E0119");
    struct web_state *state = s->state;
#if EXACT_WORLD_VECTOR_SWARM
    state->nudged = true;
#endif
    uint32_t ran = 0;
    float phase = 1;
    bool waiting = arriving(s);
#if EXACT_WORLD_PLANT_LIFE
    if (waiting) {
        state->running = false;
        state->owed = 0;
        const char *error = web_plant_advance_assets(s);
        if (error)
            return web_result(s, error);
    }
#endif
    if (!waiting) {
        double nanos = now * 1e6 + 0.5;
        uint64_t ns = nanos >= 0x1p64 ? UINT64_MAX : (uint64_t)nanos;
        uint64_t elapsed = state->running && ns > state->last ? ns - state->last : 0;
        if (!state->running || ns > state->last)
            state->last = ns;
        state->running = true;
        const uint64_t limit = (uint64_t)CAP * SECOND;
        uint64_t added = elapsed > limit ? limit : elapsed * game_web_hz();
        state->owed += added > limit ? limit : added;
        uint32_t due = state->owed / SECOND;
        state->owed %= SECOND;
        phase = (float)((double)state->owed * 1e-9);
        if (phase >= 1)
            phase = 0x1.fffffep-1f;
        const char *error = advance(s, due, now, &ran);
        if (error)
            return web_result(s, error);
    }
    uint8_t *out = web_output(s, 9);
    if (!out)
        return 1;
    if (state->settled)
        phase = 1;
    bool moving = !web_paused(s);
    bool draw = state->dirty;
#if EXACT_WORLD_PLANT_LIFE
    draw |= moving;
#endif
    draw &= s->attached && !waiting;
    const struct web_inputs *in = s->inputs;
    bool pending = moving && (in->stamped_count || (!waiting && (in->count || in->move_count)));
    bool rest = !pending && !state->nudged && !draw;
    if (rest) {
        state->running = false;
        state->owed = 0;
        state->settled = true;
    }
#if EXACT_WORLD_VECTOR_SWARM
    // The GPU overlay animates independently of view dirtiness.
    out[0] = 1;
#else
    out[0] = draw | (rest ? 2 : 0);
#endif
    memcpy(out + 1, &phase, sizeof phase);
    memcpy(out + 5, &ran, sizeof ran);
    return web_result(s, nullptr);
}

static void hex16(uint8_t *out, uint64_t hash) {
    for (unsigned i = 0; i < 16; ++i) {
        out[15 - i] = "0123456789abcdef"[hash & 15];
        hash >>= 4;
    }
}

WEB_EXPORT(hash) uint32_t session_hash(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    uint8_t *out = web_output(s, 16);
    if (!out)
        return 1;
    hex16(out, game_web_hash(s));
    return web_result(s, nullptr);
}

WEB_EXPORT(state) uint32_t session_state(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    static const char prefix[] = "{\"tick\":";
    static const char middle[] = ",\"hash\":\"";
    static const char suffix[] = "\",\"cap\":4,\"game\":{}}";
    uint64_t tick = s->tick;
    char digits[20];
    size_t start = sizeof digits;
    do {
        digits[--start] = (char)('0' + tick % 10);
        tick /= 10;
    } while (tick);
    size_t n = sizeof digits - start;
    uint8_t *out = web_output(s, sizeof prefix + n + sizeof middle + 16 + sizeof suffix - 3);
    if (!out)
        return 1;
    memcpy(out, prefix, sizeof prefix - 1);
    out += sizeof prefix - 1;
    memcpy(out, digits + start, n);
    out += n;
    memcpy(out, middle, sizeof middle - 1);
    out += sizeof middle - 1;
    hex16(out, game_web_hash(s));
    memcpy(out + 16, suffix, sizeof suffix - 1);
    return web_result(s, nullptr);
}

WEB_EXPORT(save) uint32_t session_save(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    if (!flush(s))
        return web_result(s, "E0101");
    return web_result(s, game_web_save(s));
}

static struct web_problem load_problem(const struct game_web *s) {
    if (s->length < 8 || memcmp(s->bytes, "EXACT3GS", 8))
        return (struct web_problem){.code = "E0114", .cause = "E0150"};
    uint8_t header[28] = {};
    size_t prefix = s->length < sizeof header ? s->length : sizeof header;
    memcpy(header, s->bytes, prefix);
    uint32_t version;
    uint64_t length = s->length;
#if EXACT_WORLD_PLANT_LIFE
    // load_supplied checks identity after appending an empty content table
    // and its four-byte length. This can extend a truncated save's header.
    if (prefix + 4 < sizeof header)
        header[prefix + 4] = 4;
    length += 8;
#endif
    memcpy(&version, header + 8, 4);
    if (length >= 12 && (version < 3 || version > 5))
        return (struct web_problem){"E0114", "E0151", 2, {version, 5}, {}};
    if (length >= 28) {
        uint64_t identity[2];
        memcpy(identity, header + 12, sizeof identity);
#if EXACT_WORLD_PLANT_LIFE
        bool same = identity[0] == PLANT_LOGIC && identity[1] == plant_balance_digest();
#else
        bool same = identity[0] == VECTOR_SWARM_LOGIC && identity[1] == VECTOR_SWARM_CONTENT;
#endif
        if (!same)
            return (struct web_problem){"E0116", nullptr, 2, {identity[0], identity[1]}, {}};
    }
    return (struct web_problem){"E0114", "E0120", 1, {length}, {}};
}

WEB_EXPORT(load) uint32_t session_load(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    s->state->stamped = false;
    const char *error = game_web_load(s);
    if (error && !strcmp(error, "E0114"))
        return refuse(s, load_problem(s));
    if (!error)
        web_history_reset(s);
    return web_result(s, error);
}

#if EXACT_WORLD_PLANT_LIFE
WEB_EXPORT(resume_live) uint32_t session_resume_live(struct game_web *s) {
    if (!s->made)
        return web_result(s, "E0100");
    s->state->resume = true;
    return web_result(s, nullptr);
}
#endif
