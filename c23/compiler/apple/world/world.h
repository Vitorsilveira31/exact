// Session ownership and frame hand-off for the iOS surface host (LLP 1187.000).
#ifndef COMPILER_APPLE_WORLD_H
#define COMPILER_APPLE_WORLD_H
#include "../../../../apple/world/include/exact_world.h"
#include "../../../../apple/world/include/exact_world_surface.h"
#include "../../../engine/base.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>

enum { WORLD_BYTES = 65536, WORLD_INPUTS = 64, WORLD_MESSAGES = 64, WORLD_REFUSALS = 8 };
typedef struct ExactWorldHandle world_host;
struct world_metal;
struct world_text {
    char *bytes;
    size_t length;
};

enum world_kind {
    WORLD_POINT, WORLD_HID, WORLD_POINTER, WORLD_FOCUS, WORLD_WHEEL, WORLD_PINCH, WORLD_POST,
    WORLD_PAD_LEFT, WORLD_PAD_BUTTON, WORLD_PAD_AXIS,
};
struct world_event {
    enum world_kind kind;
    uint8_t phase, contact, button, modifiers;
    uint32_t pad;
    bool down, momentum, precise;
    double x, y;
    uint64_t stamp, wall;
    float dx, dy, scale;
    struct world_text text;
};
struct world_steps {
    struct world_event *events;
    size_t length, capacity;
};
struct world_batch {
    struct world_event inputs[WORLD_INPUTS + 1];
    size_t count, bytes;
    bool hovering;
    struct world_event hover;
    struct world_steps wheel, pinch;
};
struct world_view {
    uint32_t width, height;
    float scale, safe[4];
    uint64_t now, uptime;
    uint8_t thermal;
    bool read;
};
struct world_next {
    bool frame;
    uint64_t due;
};
struct world_value {
    const char *text;
    size_t length;
    double number;
};
struct world_product {
    const char *name;
    const char *arguments[2], *takes;
    bool number[2];
    size_t count;
    bool gamepad;
    const char *(*open)(world_host *h, void **state);
    const char *(*args)(world_host *h, void *state, const struct world_value *values);
    void (*input)(world_host *h, void *state, const struct world_event *event);
    const char *(*draw)(world_host *h, void *state, const struct world_view *view, struct world_next *next);
    void (*transition)(world_host *h, void *state, bool hidden, uint64_t suspend, uint64_t wall);
    size_t (*pending)(void *state, size_t *bytes);
    void (*close)(void *state);
};
extern const struct world_product world_meter, world_terminal, world_game;

struct ExactWorldAudioHandle {
    _Atomic size_t references;
    void *context;
    bool (*configure)(void *, uint32_t);
    uint32_t (*render)(void *, float *, float *, uint32_t, uint32_t);
    void (*pause)(void *, uint8_t, bool);
    void (*drop)(void *);
};
struct ExactWorldHandle {
    _Atomic size_t references;
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    uintptr_t context;
    ExactWorldWakeFn signal, release;
    const struct world_product *product;
    struct world_metal *metal;
    bool closed, ended, ready, visible, suspended, focus, hidden_since_draw;
    bool stopped_reading, requested, fresh;
    size_t pending_count, pending_bytes;
    uint64_t launch_wall, launch_continuous, away, suspend_save, closing;
    struct world_text directory;
    uint8_t pressure;
    uint64_t frames;
    struct world_view view;
    struct world_text args;
    struct world_batch batch;
    struct world_text messages[WORLD_MESSAGES], refusals[WORLD_REFUSALS];
    size_t message_count, message_bytes, refusal_count;
    struct world_text description, record;
    ExactWorldRows rows;
    ExactWorldAudioHandle *audio;
    ExactWorldAnchor anchors[128];
    ExactWorldHaptic haptics[32];
    size_t anchor_count, haptic_count;

    // Only the frame thread touches these.
    void *state;
    bool argued;
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
    bool focused, hovering, held[256], wheeling, pinching;
    struct world_event contacts[256], hover, wheel, pinch;
    struct world_text *keys;
    size_t key_count;
    unsigned origin;
    struct world_text published;
#endif
};

static inline struct world_text world_copy(const void *bytes, size_t size) {
    char *text = heap_allocate(size + 1);
    memcpy(text, bytes, size);
    text[size] = 0;
    return (struct world_text){text, size};
}
static inline void world_signal(world_host *h) {
    if (h->signal) h->signal(h->context);
}
static inline void world_request_locked(world_host *h) {
    h->requested = true;
    pthread_cond_signal(&h->changed);
}

uint64_t world_wall(const world_host *h);
void world_request(void *context);
void world_send(void *context, const char *bytes, size_t length);
void world_describe(world_host *h, const char *bytes, size_t length, float top, float height,
                    ptrdiff_t start, ptrdiff_t end);
void world_publish(world_host *h, const char *json, size_t length);
void world_origin(world_host *h, struct world_event *event);
void world_refuse(world_host *h, const char *message);
void world_refuse_text(world_host *h, struct world_text message);
void world_dispose_batch(struct world_batch *batch);
bool world_take_batch(world_host *h, struct world_batch *batch, bool hidden, bool release_held);
const char *world_apply_args(world_host *h, struct world_text args);
#endif
