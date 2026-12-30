// game/{host/src/queue,session/src/clock,hosted/src/lib}.rs
#if EXACT_WORLD_CHRONOBOUNCE
#include "host-private.h"
struct chrono_host *chrono_host_new(void) {
    struct chrono_host *h = calloc(1, sizeof *h);
    if (!h) return nullptr;
    chronobounce_init(&h->simulation, 0);
    h->time.focused = true;
    h->time.origin = GAME_ORIGIN_APP;
    return h;
}

void chrono_host_drop(struct chrono_host *h) {
    if (!h) return;
    chrono_host_reset_gpu(h);
    hosted_queue_clear(&h->time.queue);
    free(h);
}

bool chrono_host_post(struct chrono_host *h, uint64_t stamp, struct game_text text) {
    return hosted_post(&h->time, stamp, text, chronobounce_parse_post);
}

bool chrono_host_focus(struct chrono_host *h, uint64_t stamp, bool focused) {
    return hosted_focus(&h->time, stamp, focused);
}

size_t chrono_host_pending(const struct chrono_host *h, size_t *bytes) {
    if (bytes) *bytes = h->time.queue.bytes;
    return h->time.queue.count;
}

void chrono_host_stop(struct chrono_host *h) {
    hosted_stop(&h->time);
}

void chrono_host_away(struct chrono_host *h, uint64_t wall) {
    hosted_away(&h->time, wall);
}

void chrono_host_return(struct chrono_host *h, uint64_t wall) {
    hosted_return(&h->time, wall);
}

static void advance(struct chrono_host *h, uint64_t now, uint32_t ticks) {
    struct game_message messages[HOSTED_SLOTS + 1];
    size_t next = 0;
    for (uint32_t left = ticks; left; --left) {
        struct game_input input = {.tick = h->simulation.tick};
        hosted_admit(&h->time, now, left, CHRONOBOUNCE_HZ, &next, &input, messages, nullptr);
        chronobounce_tick(&h->simulation, &input);
        h->time.returning = 0;
    }
    if (ticks) hosted_queue_clear(&h->time.queue);
}

void chrono_host_scale(struct game_view *view, float scale, uint8_t thermal) {
    hosted_scale(view, scale, thermal);
}

const char *chrono_host_frame(struct chrono_host *h, struct game_frame *frame, struct game_view view,
                              uint64_t input_ns) {
    if (!h || !frame || !view.width || !view.height) return "invalid chronobounce frame";
    if (h->time.away) return "restore the world before drawing";
    uint32_t ticks = hosted_ticks_due(&h->time, input_ns, CHRONOBOUNCE_HZ, &view.phase);
    advance(h, input_ns, ticks);
    return chrono_visual_draw(h, frame, view);
}

struct game_text chrono_host_record(struct chrono_host *h) {
    char text[sizeof h->record];
    size_t n = chronobounce_hud_json(&h->simulation, GAME_TEXT(""), text, sizeof text);
    if (!n || !strcmp(text, h->record)) return (struct game_text){};
    memcpy(h->record, text, n + 1);
    return (struct game_text){h->record, (uint32_t)n};
}
#endif
