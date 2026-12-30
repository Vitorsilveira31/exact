// game/host/src/queue.rs, game/session/src/clock.rs and game/hosted/src/lib.rs
#ifndef EXACT_SURFACE_HOSTED_FRAME_H
#define EXACT_SURFACE_HOSTED_FRAME_H
#include "../render-core/render.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { HOSTED_SLOTS = 64, HOSTED_BYTES = 65536, HOSTED_SECOND = 1000000000 };
typedef bool (*hosted_encode)(struct game_text, uint8_t *, struct game_message *);

struct hosted_event {
    uint64_t stamp;
    bool focus, focused;
    struct game_text text;
    uint8_t origin;
    struct game_message message;
    bool physical, released;
    uint32_t key;
    bool down;
    struct game_pointer pointer;
};

struct hosted_queue {
    struct hosted_event events[HOSTED_SLOTS + 1];
    size_t count, bytes, carried;
};

struct hosted_frame {
    struct hosted_queue queue;
    bool focused, running, away;
    uint8_t origin;
    uint64_t since, returning, last_save, last, owed;
    uint32_t held, pressed, released;
    bool pointing;
    struct game_pointer pointer;
};

static inline void hosted_queue_clear(struct hosted_queue *q) {
    for (size_t i = 0; i < q->count; ++i)
        free((void *)q->events[i].text.at);
    q->count = q->bytes = q->carried = 0;
}

static inline bool hosted_queue_add(struct hosted_queue *q, struct hosted_event event,
                                    bool extra, hosted_encode encode) {
    if (q->count >= HOSTED_SLOTS + (size_t)extra || event.text.length > HOSTED_BYTES - q->bytes)
        return false;
    if (!event.focus && !event.physical) {
        if (event.text.length && !event.text.at)
            return false;
        uint32_t cursor = 0, code;
        while (cursor < event.text.length)
            if (!game_next_scalar(event.text, &cursor, &code))
                return false;
        // The queue moves entries while sorting. A post and its decoded payload
        // share one allocation so neither slice has to follow the moved entry.
        size_t n = event.text.length;
        char *copy = malloc(n + 4 + (n < 13 ? 13 : n));
        if (!copy)
            return false;
        if (n)
            memcpy(copy, event.text.at, n);
        event.text.at = copy;
        struct game_text body = game_read_origin(event.text, &event.origin);
        uint8_t *payload = (uint8_t *)copy + n;
        if (encode) {
            if (!encode(body, payload, &event.message)) {
                free(copy);
                return false;
            }
        } else {
            for (unsigned k = 0; k < 4; ++k)
                payload[k] = body.length >> (8 * k);
            memcpy(payload + 4, body.at, body.length);
            event.message = (struct game_message){.payload = payload, .size = body.length + 4};
        }
        q->bytes += n;
    }
    size_t i = q->count++;
    while (i > q->carried && q->events[i - 1].stamp > event.stamp) {
        q->events[i] = q->events[i - 1];
        --i;
    }
    q->events[i] = event;
    return true;
}

static inline bool hosted_post(struct hosted_frame *h, uint64_t stamp, struct game_text text,
                               hosted_encode encode) {
    struct hosted_event e = {.stamp = stamp, .text = text};
    return hosted_queue_add(&h->queue, e, false, encode);
}

static inline bool hosted_focus(struct hosted_frame *h, uint64_t stamp, bool focused) {
    struct hosted_event e = {.stamp = stamp, .focus = true, .focused = focused};
    return hosted_queue_add(&h->queue, e, !focused, nullptr);
}

static inline bool hosted_pointer(struct hosted_frame *h, uint64_t stamp, struct game_pointer pointer) {
    struct hosted_event e = {.stamp = stamp, .physical = true, .released = h->away, .pointer = pointer};
    return hosted_queue_add(&h->queue, e, false, nullptr);
}

static inline bool hosted_key(struct hosted_frame *h, uint64_t stamp, uint32_t key, bool down) {
    struct hosted_event e = {.stamp = stamp, .physical = true, .released = h->away, .key = key, .down = down};
    return key && hosted_queue_add(&h->queue, e, false, nullptr);
}

static inline void hosted_stop(struct hosted_frame *h) {
    h->running = false;
    h->owed = 0;
}

static inline void hosted_release_devices(struct hosted_frame *h) {
    h->held = h->pressed = h->released = 0;
    h->pointer = (struct game_pointer){};
    h->pointing = false;
    for (size_t i = 0; i < h->queue.count; ++i)
        if (h->queue.events[i].physical)
            h->queue.events[i].released = true;
}

static inline void hosted_away(struct hosted_frame *h, uint64_t wall) {
    if (!h->away)
        h->since = wall;
    h->away = true;
    hosted_release_devices(h);
    hosted_stop(h);
}

static inline uint64_t hosted_elapsed(uint64_t already, uint64_t wall, uint64_t start) {
    uint64_t delta = wall > start ? wall - start : 0;
    return delta > UINT64_MAX - already ? UINT64_MAX : already + delta;
}

static inline void hosted_return(struct hosted_frame *h, uint64_t wall) {
    if (h->away)
        h->returning = hosted_elapsed(h->returning, wall, h->since);
    h->away = false;
}

static inline uint32_t hosted_ticks_due(struct hosted_frame *h, uint64_t now, uint32_t hz, float *phase) {
    uint64_t ns = h->running && now > h->last ? now - h->last : 0;
    if (!h->running || now >= h->last)
        h->last = now;
    h->running = true;
    uint64_t limit = UINT64_C(4) * HOSTED_SECOND;
    uint64_t added = ns > limit / hz ? limit : ns * hz;
    uint64_t balance = h->owed + added;
    h->owed = balance % HOSTED_SECOND;
    *phase = fminf((float)((double)h->owed * 1e-9), 0x1.fffffep-1f);
    return (uint32_t)(balance / HOSTED_SECOND);
}

static inline void hosted_admit(struct hosted_frame *h, uint64_t now, uint32_t left, uint32_t hz,
                                size_t *next, struct game_input *input, struct game_message *messages,
                                struct game_pointer *pointers) {
    input->messages = messages;
    input->pointers = pointers;
    h->pressed = h->released = 0;
    while (*next < h->queue.count) {
        const struct hosted_event *e = &h->queue.events[*next];
        uint64_t age = e->stamp < now ? now - e->stamp : 0;
        if (*next >= h->queue.carried && age < HOSTED_SECOND && age * hz / HOSTED_SECOND < left - 1)
            break;
        ++*next;
        if (e->focus) {
            h->focused = e->focused;
            if (!h->focused) {
                h->released |= h->held;
                h->held = 0;
                if (h->pointing && pointers) {
                    h->pointer.phase = GAME_POINTER_CANCEL;
                    pointers[input->pointer_count++] = h->pointer;
                    h->pointing = false;
                }
            }
        } else if (e->physical) {
            if (!h->focused || e->released)
                continue;
            if (e->key) {
                if (e->down) {
                    h->pressed |= e->key & ~h->held;
                    h->held |= e->key;
                } else {
                    h->released |= e->key & h->held;
                    h->held &= ~e->key;
                }
            } else if (pointers) {
                pointers[input->pointer_count++] = e->pointer;
                h->pointer = e->pointer;
                h->pointing = e->pointer.phase == GAME_POINTER_DOWN || e->pointer.phase == GAME_POINTER_MOVE;
            }
        } else {
            if (e->origin < h->origin)
                h->origin = e->origin;
            messages[input->message_count++] = e->message;
        }
    }
}

// Persist posts and focus in delivery order. Physical input never crosses mounts.
static inline uint8_t *hosted_encode_queue(const struct hosted_queue *q, size_t *len) {
    uint8_t *queue = malloc(1 + 4 * q->count + q->bytes);
    if (!queue)
        return nullptr;
    queue[0] = 0x80;
    size_t cursor = 1;
    for (size_t i = 0; i < q->count; ++i) {
        const struct hosted_event *e = &q->events[i];
        if (e->physical)
            continue;
        ++queue[0];
        uint32_t size = e->focus ? UINT32_MAX - e->focused : e->text.length;
        for (unsigned k = 0; k < 4; ++k)
            queue[cursor++] = size >> (8 * k);
        if (!e->focus) {
            memcpy(queue + cursor, e->text.at, size);
            cursor += size;
        }
    }
    *len = cursor;
    return queue;
}

static inline bool hosted_restore_queue(struct hosted_queue *q, const uint8_t *bytes, size_t n,
                                        hosted_encode encode) {
    if (!bytes || !n)
        return false;
    bool tagged = bytes[0] >= 0x80, loss = false;
    size_t count = bytes[0] & 0x7f;
    if (count > HOSTED_SLOTS + 1 || n > 1 + count * 4 + HOSTED_BYTES)
        return false;
    size_t cursor = 1;
    for (size_t i = 0; i < count; ++i) {
        if (n - cursor < 4)
            return false;
        uint32_t len = 0;
        for (unsigned k = 0; k < 4; ++k)
            len |= (uint32_t)bytes[cursor++] << (8 * k);
        struct hosted_event event = {};
        if (tagged && len >= UINT32_MAX - 1) {
            event.focus = true;
            event.focused = len != UINT32_MAX;
            loss |= !event.focused;
        } else {
            if (len > n - cursor)
                return false;
            event.text = (struct game_text){(const char *)bytes + cursor, len};
            cursor += len;
        }
        if (!hosted_queue_add(q, event, loss, encode))
            return false;
    }
    q->carried = count;
    return cursor == n;
}

static inline void hosted_scale(struct game_view *view, float scale, uint8_t thermal) {
    if (!thermal || thermal > 3 || !isfinite(scale) || scale <= 0) return;
    const float factors[] = {1, 0.85f, 0.75f, 0.5f};
    float w = view->width / scale, h = view->height / scale;
    float smaller = fminf(w, h);
    if (!isfinite(w) || !isfinite(h) || !(smaller > 0)) return;
    float reduced = fminf(scale, fmaxf(scale * factors[thermal], 1 / smaller));
    uint32_t width = (uint32_t)(w * reduced + 0.5f), height = (uint32_t)(h * reduced + 0.5f);
    if ((view->width >= 2 && width < 2) || (view->height >= 2 && height < 2)) {
        reduced = fminf(scale, 2 / smaller);
        width = (uint32_t)(w * reduced + 0.5f);
        height = (uint32_t)(h * reduced + 0.5f);
    }
    if (width && height && width <= view->width && height <= view->height) {
        view->width = width;
        view->height = height;
    }
}
#endif
