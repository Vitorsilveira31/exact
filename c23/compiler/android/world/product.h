// Android frame-thread boundary for an app's sole embedded world (LLP 1225.001 D2).
#ifndef EXACT_ANDROID_WORLD_PRODUCT_H
#define EXACT_ANDROID_WORLD_PRODUCT_H
#include <android/native_window.h>
#include <stddef.h>
#include <stdint.h>

struct world_bytes {
    const uint8_t *data;
    size_t size;
};

enum world_event_kind : uint8_t {
    WORLD_START, WORLD_STOP, WORLD_PAUSE, WORLD_RESUME, WORLD_FOCUS, WORLD_PRESSURE,
    WORLD_TOUCH, WORLD_CANCEL, WORLD_KEY, WORLD_BUTTON, WORLD_AXIS, WORLD_PAD_REMOVED
};
enum world_phase : uint8_t { WORLD_DOWN, WORLD_MOVE, WORLD_UP, WORLD_CANCELLED };

struct world_event {
    uint64_t input_ns, wall_ns;
    enum world_event_kind kind;
    int32_t device;
    union {
        bool focus;
        struct { uint8_t memory, thermal; } pressure;
        struct { int32_t id; enum world_phase phase; bool primary; float x, y; } touch;
        struct { int32_t code, scan, repeat; enum world_phase phase; } key;
        struct { uint8_t index; float value; } control;
    };
};

struct world_post {
    uint64_t input_ns;
    struct world_bytes text;
};
struct world_haptic {
    uint8_t kind;
    float intensity, sharpness;
};
struct world_view {
    uint32_t pixels[2];
    float scale, points[2], safe[4]; // Points, top, right, bottom, left.
};
struct world_frame {
    uint64_t input_ns, wall_ns;
    const struct world_event *events;
    size_t event_count;
    const struct world_post *posts;
    size_t post_count;
    bool attached, resumed, focused;
};
struct world_result {
    size_t consumed; // A prefix of posts. The other posts stay at the head of the inbox.
    bool presented, ended;
    uint64_t next_ns; // Absolute CLOCK_MONOTONIC, zero to park until a wake.
};

struct vulkan_bundle;
struct world_callbacks {
    void *context;
    // Only wake may run on another thread. No callback may outlive close.
    void (*wake)(void *);
    void (*record)(void *, struct world_bytes json);
    void (*haptics)(void *, const struct world_haptic *, size_t count);
    // The recipient copies the EXSL or EXOG result before returning.
    bool (*shape)(void *, struct world_bytes text, float size, bool bold, void *out,
                  void (*accept)(void *, struct world_bytes));
    bool (*glyph)(void *, uint32_t face, uint16_t glyph, float size, void *out,
                  void (*accept)(void *, struct world_bytes));
    // Verified before open. Owned by the frame thread until close returns.
    const struct vulkan_bundle *bundle;
};

// The archive owns the game and its Vulkan device. The host keeps the bundles alive until
// close and lends a window from attach through detach. On failure, return a static UTF-8 error.
struct exact_world_product {
    uint32_t version;
    const char *name;
    const char *(*open)(void **game, const char *files, struct world_bytes shaders,
                        struct world_bytes assets, const struct world_callbacks *host);
    const char *(*attach)(void *game, ANativeWindow *window, const struct world_view *view);
    void (*detach)(void *game);
    const char *(*frame)(void *game, const struct world_frame *input, struct world_result *output);
    void (*close)(void *game);
};

const struct exact_world_product *exact_world_game(void);
#endif
