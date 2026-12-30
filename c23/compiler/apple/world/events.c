// apple/world/src/{ffi,surface}.rs and gpu/surface/src/{steps,runner}.rs
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL || EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "world.h"
#include <math.h>
#include <time.h>

static uint64_t event_time(double seconds) {
    double ns = nearbyint(seconds * 1e9);
    if (seconds > 0 && ns < 0x1p64) return (uint64_t)ns;
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

static bool enqueue(world_host *h, struct world_event event) {
    if (!h) return false;
    bool focus = event.kind == WORLD_FOCUS;
    bool loss = focus && !event.down;
    bool move = event.kind == WORLD_POINT && event.phase == 1;
    bool gamepad = event.kind == WORLD_PAD_LEFT || event.kind == WORLD_PAD_AXIS || event.kind == WORLD_PAD_BUTTON;
    size_t charged = event.kind == WORLD_POST ? event.text.length : 0;
    pthread_mutex_lock(&h->mutex);
    struct world_batch *b = &h->batch;
    size_t limit = WORLD_INPUTS + loss - (move ? 16 : 0);
    bool accepted = h->ready && !h->ended && !h->closed && b->count + h->pending_count < limit &&
                    charged + b->bytes + h->pending_bytes <= WORLD_BYTES && (!gamepad || h->product->gamepad);
    if (loss && !h->focus && h->product) {
        accepted = true;
    } else if (accepted) {
        if (event.kind == WORLD_POST || event.kind == WORLD_FOCUS) event.stamp = event_time(0);
        if (focus) event.wall = world_wall(h);
        if (event.text.bytes) event.text = world_copy(event.text.bytes, event.text.length);
        b->inputs[b->count++] = event;
        b->bytes += charged;
        if (focus) h->focus = event.down;
        pthread_cond_signal(&h->changed);
    }
    pthread_mutex_unlock(&h->mutex);
    return accepted;
}

bool exact_world_set_focus(world_host *h, bool focused) {
    return enqueue(h, (struct world_event){.kind = WORLD_FOCUS, .down = focused});
}

bool exact_world_post_message(world_host *h, const uint8_t *text, size_t n) {
    if (!text || n > WORLD_BYTES || !valid_utf8((const char *)text, n)) return false;
    return enqueue(h, (struct world_event){.kind = WORLD_POST, .text = {(char *)text, n}});
}

void exact_world_pointer(world_host *h, uint8_t phase, double x, double y, double timestamp) {
    enqueue(h, (struct world_event){.kind = WORLD_POINTER, .phase = phase < 3 ? phase : 3,
                                    .x = x, .y = y, .stamp = event_time(timestamp)});
}

static bool key(world_host *h, const char *code, size_t n, bool down, double timestamp) {
    if (!code || !valid_utf8(code, n)) return false;
    return enqueue(h, (struct world_event){.kind = WORLD_HID, .text = {(char *)code, n},
                                          .down = down, .stamp = event_time(timestamp)});
}

void exact_world_key(world_host *h, const uint8_t *code, size_t n, bool down, double timestamp) {
    key(h, (const char *)code, n, down, timestamp);
}

bool exact_world_key_usage(world_host *h, uint32_t usage, bool down, double timestamp) {
    static const char *const names[] = {
        [0x04] = "KeyA", "KeyB", "KeyC", "KeyD", "KeyE", "KeyF", "KeyG", "KeyH", "KeyI",
        "KeyJ", "KeyK", "KeyL", "KeyM", "KeyN", "KeyO", "KeyP", "KeyQ", "KeyR", "KeyS", "KeyT",
        "KeyU", "KeyV", "KeyW", "KeyX", "KeyY", "KeyZ",
        [0x1e] = "Digit1", "Digit2", "Digit3", "Digit4", "Digit5", "Digit6", "Digit7", "Digit8",
        "Digit9", "Digit0", "Enter", "Escape", "Backspace", "Tab", "Space", "Minus", "Equal",
        "BracketLeft", "BracketRight", "Backslash",
        [0x33] = "Semicolon", "Quote", "Backquote", "Comma", "Period", "Slash",
        [0x4f] = "ArrowRight", "ArrowLeft", "ArrowDown", "ArrowUp",
        [0xe0] = "ControlLeft", "ShiftLeft", "AltLeft", "MetaLeft",
        "ControlRight", "ShiftRight", "AltRight", "MetaRight",
    };
    return usage < sizeof names / sizeof *names && names[usage] &&
           key(h, names[usage], strlen(names[usage]), down, timestamp);
}

bool exact_world_gamepad_ready(world_host *h, bool *enabled) {
    if (!h || !enabled) return false;
    pthread_mutex_lock(&h->mutex);
    bool ready = h->ready;
    if (ready) *enabled = h->product->gamepad && !h->ended;
    pthread_mutex_unlock(&h->mutex);
    return ready;
}

bool exact_world_gamepad_left(world_host *h, uint32_t pad, double timestamp) {
    return enqueue(h, (struct world_event){.kind = WORLD_PAD_LEFT, .pad = pad, .stamp = event_time(timestamp)});
}

bool exact_world_gamepad_button(world_host *h, uint32_t pad, uint8_t button, bool down, double timestamp) {
    return button <= 16 && enqueue(h, (struct world_event){.kind = WORLD_PAD_BUTTON, .pad = pad,
                                   .button = button, .down = down, .stamp = event_time(timestamp)});
}

bool exact_world_gamepad_axis(world_host *h, uint32_t pad, uint8_t axis, float value, double timestamp) {
    return axis <= 5 && isfinite(value) &&
           enqueue(h, (struct world_event){.kind = WORLD_PAD_AXIS, .pad = pad, .button = axis,
                                          .scale = value, .stamp = event_time(timestamp)});
}

#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
static size_t last_step(const struct world_steps *s, bool phased) {
    for (size_t i = s->length; i; --i)
        if ((s->events[i - 1].phase != 255) == phased) return i - 1;
    return SIZE_MAX;
}

static struct world_event join(struct world_event previous, struct world_event next) {
    next.dx += previous.dx;
    next.dy += previous.dy;
    next.scale *= previous.scale;
    return next;
}

static void step(struct world_steps *s, struct world_event event) {
    bool phased = event.phase != 255;
    size_t at = last_step(s, phased);
    if (s->length >= 6 && at != SIZE_MAX && !event.phase &&
        (s->events[at].phase == 2 || s->events[at].phase == 3)) {
        event = join(s->events[at], event);
        event.phase = 1;
        memmove(s->events + at, s->events + at + 1, (--s->length - at) * sizeof event);
        at = last_step(s, phased);
    }
    if (at != SIZE_MAX && s->events[at].phase == event.phase) {
        s->events[at] = join(s->events[at], event);
    } else {
        if (s->capacity == s->length) {
            s->capacity = s->capacity ? s->capacity * 2 : 8;
            s->events = heap_reallocate(s->events, s->capacity * sizeof event);
        }
        s->events[s->length++] = event;
    }
}

static bool gesture(world_host *h, struct world_event event) {
    if (!h || !h->product || !isfinite(event.x) || !isfinite(event.y)) return false;
    pthread_mutex_lock(&h->mutex);
    if (event.kind == WORLD_POINT) {
        h->batch.hovering = true;
        h->batch.hover = event;
    } else {
        step(event.kind == WORLD_WHEEL ? &h->batch.wheel : &h->batch.pinch, event);
    }
    world_request_locked(h);
    pthread_mutex_unlock(&h->mutex);
    return true;
}

bool exact_world_point(world_host *h, uint8_t phase, uint8_t contact, uint8_t button, uint8_t modifiers,
                       float x, float y, double timestamp) {
    if (phase >= 6 || !isfinite(x) || !isfinite(y)) return false;
    struct world_event e = {.kind = WORLD_POINT, .phase = phase, .contact = contact, .button = button,
                            .modifiers = modifiers & 15, .x = x, .y = y, .stamp = event_time(timestamp)};
    return phase >= 4 ? gesture(h, e) : enqueue(h, e);
}

void exact_world_wheel(world_host *h, uint8_t phase, bool momentum, bool precise,
                       float x, float y, float dx, float dy) {
    if (!isfinite(dx) || !isfinite(dy)) return;
    gesture(h, (struct world_event){.kind = WORLD_WHEEL, .phase = phase < 4 ? phase : 255,
                                    .momentum = momentum, .precise = precise, .x = x, .y = y,
                                    .dx = dx, .dy = dy});
}

void exact_world_pinch(world_host *h, uint8_t phase, float x, float y, float scale) {
    if (phase >= 4 || !isfinite(scale)) return;
    gesture(h, (struct world_event){.kind = WORLD_PINCH, .phase = phase, .x = x, .y = y, .scale = scale});
}

static bool hold_key(world_host *h, const struct world_event *event) {
    const struct world_text code = event->text;
    size_t i = 0;
    while (i < h->key_count && (h->keys[i].length != code.length ||
                                memcmp(h->keys[i].bytes, code.bytes, code.length))) ++i;
    if (event->down && i == h->key_count) {
        h->keys = heap_reallocate(h->keys, (i + 1) * sizeof *h->keys);
        h->keys[h->key_count++] = world_copy(code.bytes, code.length);
    } else if (!event->down) {
        if (i == h->key_count) return false;
        heap_release(h->keys[i].bytes);
        h->keys[i] = h->keys[--h->key_count];
    }
    return true;
}

static void release_inputs(world_host *h, bool hide) {
    for (size_t i = 0; i < 256; ++i) {
        if (!h->held[i]) continue;
        h->held[i] = false;
        h->contacts[i].phase = 3;
        h->product->input(h, h->state, &h->contacts[i]);
    }
    while (h->key_count) {
        struct world_event e = {.kind = WORLD_HID, .text = h->keys[--h->key_count]};
        h->product->input(h, h->state, &e);
        heap_release(e.text.bytes);
    }
    if (!hide) return;
    if (h->wheeling) {
        h->wheel.phase = 3;
        h->wheel.dx = h->wheel.dy = 0;
        h->product->input(h, h->state, &h->wheel);
    }
    if (h->pinching) {
        h->pinch.phase = 3;
        h->pinch.scale = 1;
        h->product->input(h, h->state, &h->pinch);
    }
    if (h->hovering) {
        h->hover.phase = 5;
        h->product->input(h, h->state, &h->hover);
    }
    h->wheeling = h->pinching = h->hovering = false;
}

static bool accept(world_host *h, struct world_event *e, bool hidden) {
    bool away = hidden || !h->focused;
    switch (e->kind) {
    case WORLD_POINT: {
        bool held = h->held[e->contact];
        if (e->phase == 5) {
            if (!h->hovering) return false;
            h->hovering = false;
        } else if (e->phase == 4) {
            if (hidden || held) return false;
            h->hover = *e;
            h->hovering = true;
        } else {
            if (e->phase == 0 ? away || held : !held) return false;
            h->contacts[e->contact] = *e;
            h->held[e->contact] = e->phase < 2;
        }
        break;
    }
    case WORLD_HID:
        if ((away && e->down) || !hold_key(h, e)) return false;
        break;
    case WORLD_POINTER:
        return false;
    case WORLD_WHEEL:
    case WORLD_PINCH: {
        if (hidden) return false;
        if (e->phase == 255) break;
        bool *held = e->kind == WORLD_WHEEL ? &h->wheeling : &h->pinching;
        if ((e->phase == 0) == *held) return false;
        *held = e->phase < 2;
        if (e->kind == WORLD_WHEEL) h->wheel = *e;
        else h->pinch = *e;
        break;
    }
    case WORLD_FOCUS:
        if (e->down == h->focused) return false;
        release_inputs(h, false);
        h->focused = e->down;
        break;
    case WORLD_POST:
        world_origin(h, e);
        break;
    default:
        break;
    }
    h->product->input(h, h->state, e);
    return true;
}

bool world_take_batch(world_host *h, struct world_batch *b, bool hidden, bool release_held) {
    if (release_held) release_inputs(h, true);
    bool due = b->hovering && accept(h, &b->hover, hidden);
    for (size_t i = 0; i < b->wheel.length; ++i) due |= accept(h, b->wheel.events + i, hidden);
    for (size_t i = 0; i < b->pinch.length; ++i) due |= accept(h, b->pinch.events + i, hidden);
    for (size_t i = 0; i < b->count; ++i) due |= accept(h, b->inputs + i, hidden);
    return due;
}

#else
bool world_take_batch(world_host *h, struct world_batch *b, bool hidden, bool release_held) {
    (void)hidden;
    (void)release_held;
    for (size_t i = 0; i < b->count; ++i) h->product->input(h, h->state, b->inputs + i);
    return b->count != 0;
}
#endif

void world_dispose_batch(struct world_batch *b) {
    for (size_t i = 0; i < b->count; ++i) heap_release(b->inputs[i].text.bytes);
    heap_release(b->wheel.events);
    heap_release(b->pinch.events);
}
#endif
