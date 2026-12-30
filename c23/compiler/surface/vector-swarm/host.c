// game/fixtures/vector-swarm/src/lib.rs and game/hosted/src/lib.rs (LLP 1239 D3)
#if EXACT_WORLD_VECTOR_SWARM
#include "host.h"
#include "drones.h"
#include "overlay.h"
#include "save.h"
#include "../hosted/frame.h"
#include "../painter/glyph.h"
#include <stdlib.h>
#include <string.h>

struct swarm_host {
    struct hosted_frame time;
    struct vector_swarm simulation;
    uint64_t tick;
    bool failed;
    struct game_renderer renderer;
    struct swarm_overlay overlay;
    uint32_t generation;
    enum game_format format;
    bool ready;
    struct vector_swarm_telemetry telemetry;
    char record[512];
#ifdef __ANDROID__
    const struct world_callbacks *callbacks;
#endif
};

struct swarm_host *swarm_host_new(void) {
    struct swarm_host *h = calloc(1, sizeof *h);
    if (h) {
        vector_swarm_setup(&h->simulation, 0);
        h->time.focused = true;
        h->time.origin = GAME_ORIGIN_APP;
        h->telemetry.glyph_backend = painter_glyph_backend(&h->overlay.painter);
    }
    return h;
}

void swarm_host_reset_gpu(struct swarm_host *h) {
    game_renderer_drop(&h->renderer);
    swarm_overlay_drop(&h->overlay);
    h->overlay = (struct swarm_overlay){};
    h->ready = false;
}

void swarm_host_drop(struct swarm_host *h) {
    if (!h)
        return;
    swarm_host_reset_gpu(h);
    hosted_queue_clear(&h->time.queue);
    free(h);
}

#ifdef __ANDROID__
void swarm_host_android(struct swarm_host *h, const struct world_callbacks *callbacks) {
    h->callbacks = callbacks;
    h->telemetry.glyph_backend = callbacks ? GAME_TEXT("AndroidCanvas") : GAME_TEXT("Fallback");
    swarm_overlay_android(&h->overlay, callbacks);
}
#endif

void swarm_host_indirect(struct swarm_host *h, bool available) {
    if (h->ready && h->telemetry.indirect_active != available)
        swarm_host_reset_gpu(h);
    h->telemetry.indirect_active = available;
}

static bool encode(struct game_text body, uint8_t *payload, struct game_message *out) {
    // The four accepted messages already have immutable Data encodings.
    (void)payload;
    return vector_swarm_parse_post(body, out);
}

bool swarm_host_post(struct swarm_host *h, uint64_t stamp, struct game_text text) {
    return !h->failed && hosted_post(&h->time, stamp, text, encode);
}

bool swarm_host_focus(struct swarm_host *h, uint64_t stamp, bool focused) {
    return !h->failed && hosted_focus(&h->time, stamp, focused);
}

bool swarm_host_pointer(struct swarm_host *h, uint64_t stamp, struct game_pointer pointer) {
    return !h->failed && hosted_pointer(&h->time, stamp, pointer);
}

size_t swarm_host_pending(const struct swarm_host *h, size_t *bytes) {
    if (bytes)
        *bytes = h->time.queue.bytes;
    return h->time.queue.count;
}

void swarm_host_stop(struct swarm_host *h) {
    hosted_stop(&h->time);
}

void swarm_host_away(struct swarm_host *h, uint64_t wall) {
    hosted_away(&h->time, wall);
}

void swarm_host_return(struct swarm_host *h, uint64_t wall) {
    hosted_return(&h->time, wall);
}

void swarm_host_scale(struct game_view *view, float scale, uint8_t thermal) {
    hosted_scale(view, scale, thermal);
}

static bool advance(struct swarm_host *h, uint64_t now, float *phase) {
    uint32_t ticks = hosted_ticks_due(&h->time, now, VECTOR_SWARM_HZ, phase);
    struct game_message messages[HOSTED_SLOTS + 2];
    struct game_pointer pointers[HOSTED_SLOTS + 2];
    size_t next = 0;
    for (uint32_t left = ticks; left; --left) {
        struct game_input input = {.tick = h->tick};
        // A suspended device retains its last sample. A restored contact has
        // only its view, so reconcile it at the origin before new samples.
        if (h->simulation.pointer_down && !h->time.pointing) {
            struct game_pointer cancel = h->time.pointer;
            cancel.phase = GAME_POINTER_CANCEL;
            cancel.view = h->simulation.pointer_view;
            pointers[input.pointer_count++] = cancel;
        }
        hosted_admit(&h->time, now, left, VECTOR_SWARM_HZ, &next, &input, messages, pointers);
        if (h->tick == UINT64_MAX || !vector_swarm_tick(&h->simulation, &input)) {
            h->failed = true;
            break;
        }
        h->tick++;
        h->time.returning = 0;
    }
    if (ticks)
        hosted_queue_clear(&h->time.queue);
    return !h->failed;
}

static const char *draw(struct swarm_host *h, struct game_frame *frame, struct game_view view) {
    if (h->ready && h->generation != view.generation)
        swarm_host_reset_gpu(h);
#ifdef __ANDROID__
    if (!h->ready)
        swarm_overlay_android(&h->overlay, h->callbacks);
#endif
    const char *error = game_vector_swarm_frame(&h->renderer, frame, view);
    if (error)
        return error;
    struct vector_swarm_telemetry next = h->telemetry;
    if (!vector_swarm_draw_drones(frame, &h->simulation, !h->ready, next.indirect_active,
                                  &next.last_visible_drones))
        return "could not encode the vector swarm drones";
    error = swarm_overlay_draw(&h->overlay, &h->simulation, frame, view, &next);
    if (error)
        return error;
    if (!game_present(frame))
        return "could not present the vector swarm frame";
    h->generation = view.generation;
    h->format = view.format;
    h->ready = true;
    h->telemetry = next;
    return nullptr;
}

const char *swarm_host_frame(struct swarm_host *h, struct game_frame *frame, struct game_view view,
                             uint64_t input_ns) {
    if (!h || !frame || !view.width || !view.height)
        return "invalid vector swarm frame";
    if (h->time.away)
        return "restore the world before drawing";
    if (h->ready
        && (view.generation < h->generation
            || (view.generation == h->generation && h->format != view.format)))
        return "use a new device generation to change the vector swarm target";
    if (h->failed || !advance(h, input_ns, &view.phase))
        return "vector swarm tick overflow";
    const char *error = draw(h, frame, view);
    if (error)
        swarm_host_reset_gpu(h);
    return error;
}

struct game_text swarm_host_record(struct swarm_host *h) {
    char text[sizeof h->record];
    size_t n = vector_swarm_hud_json(&h->simulation, &h->telemetry, text, sizeof text);
    if (!n || n >= sizeof text || !strcmp(text, h->record))
        return (struct game_text){};
    memcpy(h->record, text, n + 1);
    return (struct game_text){h->record, (uint32_t)n};
}

bool swarm_host_save(struct swarm_host *h, uint64_t wall, uint8_t **out, size_t *length) {
    if (!h || h->failed || !out || !length || wall < h->time.last_save)
        return false;
    size_t size;
    uint8_t *queue = hosted_encode_queue(&h->time.queue, &size);
    if (!queue)
        return false;
    struct hosted_save save = {.since = h->time.away ? h->time.since : wall,
                               .returning = h->time.returning,
                               .least_origin = h->time.origin,
                               .focused = h->time.focused,
                               .queue = {queue, size}};
    bool ok = vector_swarm_save(&h->simulation, h->tick, &save, out, length);
    free(queue);
    if (ok) {
        hosted_release_devices(&h->time);
        h->time.last_save = wall;
    }
    return ok;
}

bool swarm_host_load(struct swarm_host *h, uint64_t wall, const uint8_t *bytes, size_t length) {
    struct hosted_save save = {};
    struct vector_swarm simulation = {};
    uint64_t tick;
    if (!h || !bytes || !vector_swarm_restore(&simulation, &tick, &save, bytes, length))
        return false;
    struct hosted_frame time = {.focused = save.focused,
                                .origin = save.least_origin,
                                .returning = hosted_elapsed(save.returning, wall, save.since)};
    if (!hosted_restore_queue(&time.queue, save.queue.bytes, save.queue.size, encode)) {
        hosted_queue_clear(&time.queue);
        return false;
    }
    hosted_queue_clear(&h->time.queue);
    h->time = time;
    h->simulation = simulation;
    h->tick = tick;
    h->failed = false;
    h->record[0] = 0;
    return true;
}
#endif
