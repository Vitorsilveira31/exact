// game/fixtures/vector-swarm-contract-web/src/lib.rs
#if EXACT_WORLD_VECTOR_SWARM && defined(__wasm__)
#include "worker.h"
#include "pending.h"
#include "../hosted/codec.h"
#include "../vector-swarm/save.h"
#include "../vector-swarm/drones.h"
#include "../vector-swarm/overlay.h"
#include <stdlib.h>
#include <string.h>

enum { COMPLETION_TEXTURE = PAINT_BASE + 1, FIRST_TAG = 0x10000000 };

struct flights {
    uint64_t slots[2], creating;
    bool fault;
};

struct swarm_page {
    struct vector_swarm sim;
    struct vector_swarm_telemetry telemetry;
    struct game_renderer renderer;
    struct swarm_overlay overlay;
    struct flights flights;
    uint64_t next_tag;
    uint32_t generation;
    bool made, ready;
    char hud[4097];
};

const char *game_web_new(struct game_web *s) {
    struct swarm_page *p = calloc(1, sizeof *p);
    if (!p)
        return "Could not allocate the swarm session";
    p->next_tag = FIRST_TAG;
    p->generation = s->generation;
    p->telemetry.glyph_backend = GAME_TEXT("WebCanvas2D");
    p->telemetry.painter_ready = true;
    s->game = p;
    return nullptr;
}

static void release_renderer(struct swarm_page *p) {
    swarm_overlay_drop(&p->overlay);
    game_renderer_drop(&p->renderer);
    p->flights = (struct flights){};
    p->ready = false;
}

void game_web_drop(struct game_web *s) {
    struct swarm_page *p = s->game;
    if (p) {
        release_renderer(p);
        free(p);
        s->game = nullptr;
    }
}

uint32_t game_web_hz(void) {
    return VECTOR_SWARM_HZ;
}

const char *game_web_arguments(struct game_web *s, const uint8_t *args, uint32_t len) {
    struct swarm_page *p = s->game;
    if (!p || !args || len != 4)
        return "E0104";
    memcpy(&p->sim.initial_drones, args, 4);
    return nullptr;
}

const char *game_web_make(struct game_web *s, const uint8_t *args, uint32_t len, uint64_t seed) {
    struct swarm_page *p = s->game;
    if (!p || p->made)
        return "The swarm session already has a world";
    const char *error = game_web_arguments(s, args, len);
    if (error)
        return error;
    vector_swarm_setup(&p->sim, p->sim.initial_drones);
    p->sim.seed = seed;
    p->telemetry.indirect_active = (s->capabilities & 1) != 0;
    p->made = true;
    return nullptr;
}

const char *game_web_tick(struct game_web *s, const struct game_input *input, bool last) {
    (void)last;
    struct swarm_page *p = s->game;
    if (!p || !p->made)
        return "No swarm simulation";
    return vector_swarm_tick(&p->sim, input) ? nullptr : "Vector swarm tick overflow";
}

void game_web_rebuild(struct game_web *s) {
    struct swarm_page *p = s->game;
    if (p) {
        release_renderer(p);
        p->generation = s->generation;
    }
}

const char *game_web_draw(struct game_web *s, struct game_frame *frame, struct game_view view) {
    struct swarm_page *p = s->game;
    if (!p || !p->made)
        return "No swarm simulation";
    if (p->generation != view.generation) {
        release_renderer(p);
        p->generation = view.generation;
    }
    const char *error = game_vector_swarm_frame(&p->renderer, frame, view);
    if (error)
        return error;
    struct vector_swarm_telemetry *t = &p->telemetry;
    if (!vector_swarm_draw_drones(frame, &p->sim, !p->ready, t->indirect_active, &t->last_visible_drones))
        return "Could not encode swarm drones";
    p->ready = true;
    // Browser queue submission and GPU completion are separate. Keep the
    // scene moving while both painter buffers are still in use.
    struct flights *f = &p->flights;
    unsigned slot = f->slots[0] ? 1 : 0;
    if (!f->fault && !f->creating && !f->slots[slot]) {
        bool fresh = !p->overlay.painter.ready;
        if (fresh
            && !game_frame_push(frame,
                                (struct game_command){.op = GAME_CREATE_TEXTURE,
                                                      .handle = COMPLETION_TEXTURE,
                                                      .texture = {1, 1, GAME_R8_UNORM, GAME_COPY_SRC, 1, 0}}))
            return "Could not allocate the painter completion texture";
        p->overlay.painter.slot = slot;
        error = swarm_overlay_draw(&p->overlay, &p->sim, frame, view, t);
        if (error)
            return error;
        if (p->next_tag == UINT64_MAX)
            return "Painter submission counter exhausted";
        uint64_t tag = p->next_tag++;
        if (!game_frame_push(frame, (struct game_command){.op = GAME_READ_TEXTURE,
                                                          .handle = COMPLETION_TEXTURE,
                                                          .readback = tag}))
            return "Could not track painter completion";
        f->slots[slot] = tag;
        if (fresh)
            f->creating = tag;
    } else if (t->frames_encoded != UINT64_MAX) {
        t->frames_encoded++;
    }
    return game_present(frame) ? nullptr : "Could not present the swarm";
}

const char *game_web_hud(struct game_web *s, bool snapshot, struct game_text *out) {
    struct swarm_page *p = s->game;
    if (!p || !p->made)
        return "No swarm simulation";
    *out = (struct game_text){};
    char next[sizeof p->hud];
    size_t n = vector_swarm_hud_json(&p->sim, &p->telemetry, next, sizeof next);
    if (!n || n >= sizeof next)
        return "Could not encode the swarm HUD";
    if (snapshot || strcmp(next, p->hud)) {
        memcpy(p->hud, next, n + 1);
        *out = (struct game_text){p->hud, n};
    }
    return nullptr;
}

uint64_t game_web_hash(struct game_web *s) {
    struct swarm_page *p = s->game;
    uint8_t *pending;
    size_t n;
    if (!p || !p->made || !web_pending(s, true, &pending, &n))
        return 0;
    uint8_t *anchors, *moves;
    size_t length, move_size;
    uint64_t hash = 0;
    if (web_hash_moves(s, &moves, &move_size) && web_hash_anchors(s, &anchors, &length)) {
        hash = swarm_sim_hash(&p->sim, s->tick, (struct hosted_section){pending, n},
                              (struct hosted_section){moves, move_size},
                              (struct hosted_section){anchors, length});
        free(anchors);
    }
    free(moves);
    free(pending);
    return hash;
}

const char *game_web_save(struct game_web *s) {
    struct swarm_page *p = s->game;
    uint8_t *pending, *bytes;
    size_t n, length;
    if (!p || !p->made || !web_pending(s, false, &pending, &n))
        return "Cannot save the swarm input queue";
    bool ok = swarm_sim_save(&p->sim, s->tick, (struct hosted_section){pending, n}, &bytes, &length);
    free(pending);
    if (!ok)
        return "Cannot save the swarm simulation";
    uint8_t *out = web_output(s, length);
    if (out)
        memcpy(out, bytes, length);
    free(bytes);
    return out ? nullptr : "Cannot allocate the swarm save";
}

const char *game_web_load(struct game_web *s) {
    struct swarm_page *p = s->game;
    struct hosted_section pending = {};
    struct vector_swarm restored;
    uint64_t tick;
    if (!p || !p->made || !swarm_sim_restore(&restored, &tick, &pending, s->bytes, s->length)
        || !web_pending_restore(s, tick, pending.bytes, pending.size))
        return "E0114";
    restored.pointer_down = web_pointer_held(s, &restored.pointer_view, restored.pointer_anchor);
    p->sim = restored;
    s->tick = tick;
    s->seed = restored.seed;
    return nullptr;
}

// gpu/device/src/replies.rs. Stage flight changes until the entire batch,
// including unused payloads, has passed wire validation.
static bool reply_bytes(struct codec *c, bool text) {
    uint64_t n = bits(c, 0, 8);
    if (c->failed || n > c->size - c->at)
        return false;
    if (text) {
        struct game_text value = {(const char *)c->read + c->at, (uint32_t)n};
        uint32_t at = 0, scalar;
        while (at < n)
            if (!game_next_scalar(value, &at, &scalar))
                return false;
    }
    c->at += n;
    return true;
}

static bool reply(struct flights *f, struct codec *c) {
    uint64_t submission = bits(c, 0, 8);
    bits(c, 0, 4); // device generation
    switch (bits(c, 0, 4)) {
    case 0: // Committed is an acknowledgement. Only the readback frees a slot.
        if (f->creating == submission)
            f->creating = 0;
        break;
    case 1:
        if (flag(c, false))
            bits(c, 0, 4);
        f->fault = true;
        return reply_bytes(c, true);
    case 2: {
        uint64_t id = bits(c, 0, 8);
        bits(c, 0, 4);
        bits(c, 0, 4);
        if (bits(c, 0, 4) > 15 || !reply_bytes(c, false))
            return false;
        for (unsigned i = 0; i < 2; i++)
            if (f->slots[i] && (f->slots[i] == id || f->slots[i] == submission)) {
                f->slots[i] = 0;
                break;
            }
        if (f->creating == id || f->creating == submission)
            f->creating = 0;
        break;
    }
    case 3:
        bits(c, 0, 8); // pipeline handle
        break;
    case 4:
        bits(c, 0, 4);
        if (flag(c, false))
            bits(c, 0, 8);
        break;
    case 5:
        bits(c, 0, 4);
        *f = (struct flights){.fault = true};
        break;
    case 6:
        bits(c, 0, 4);
        if (submission && (f->slots[0] == submission || f->slots[1] == submission))
            f->fault = true;
        return reply_bytes(c, true);
    case 8: {
        uint32_t outcome = bits(c, 0, 4);
        if (outcome > 2)
            return false;
        if (!outcome)
            bits(c, 0, 8);
        break;
    }
    case 9:
        bits(c, 0, 8);
        return reply_bytes(c, false);
    default:
        return false;
    }
    return !c->failed;
}

WEB_EXPORT(replies) uint32_t replies(struct game_web *s) {
    struct swarm_page *p = s->game;
    if (!p || !s->bytes || s->length < 24)
        return 0;
    size_t length = s->length - 8;
    struct codec c = {.read = s->bytes, .size = length};
    literal(&c, "EGRP");
    fixed(&c, 1, 4);
    uint64_t count = bits(&c, 0, 8);
    if (c.failed || count > (length - c.at) / 16)
        return 0;
    uint64_t checksum = UINT64_C(0xcbf29ce484222325), expected;
    memcpy(&expected, s->bytes + length, sizeof expected);
    for (size_t i = 0; i < length; i++)
        checksum = (checksum ^ s->bytes[i]) * UINT64_C(0x100000001b3);
    if (checksum != expected)
        return 0;
    struct flights next = p->flights;
    for (uint64_t i = 0; i < count; i++)
        if (!reply(&next, &c))
            return 0;
    if (!c.failed && c.at == length)
        p->flights = next;
    return 0;
}
#endif
