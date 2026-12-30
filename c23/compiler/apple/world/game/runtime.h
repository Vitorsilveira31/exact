// gpu/metal/src/{lib,ffi,resources}.rs
#ifndef EXACT_GAME_METAL_RUNTIME_H
#define EXACT_GAME_METAL_RUNTIME_H
#include "metal.h"
#include "bundle.h"
#include "../../../surface/device.h"
#include <objc/runtime.h>
#include <stdatomic.h>
#include <stdlib.h>

#define GAME_METAL_COMPUTE (EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE)

#define MESSAGE(result, name, ...) \
    extern result name(void *, SEL __VA_OPT__(,) __VA_ARGS__) __asm__("_objc_msgSend")
MESSAGE(void *, object);
MESSAGE(void *, object_arg, const void *);
MESSAGE(void *, object_at, size_t);
MESSAGE(void *, object_error, void *, void **);
MESSAGE(size_t, integer);
MESSAGE(BOOL, flag);
MESSAGE(BOOL, supports, size_t);
MESSAGE(BOOL, responds, SEL);
MESSAGE(void, send);
MESSAGE(void, set_object, const void *);
MESSAGE(void, set_integer, size_t);
MESSAGE(void, set_flag, BOOL);
MESSAGE(void *, new_buffer, size_t, size_t);
MESSAGE(void *, new_texture, size_t, size_t, size_t, BOOL);

#define SEL_FOR(name) sel_registerName(name)
#define GET(receiver, name) object((receiver), SEL_FOR(name))
#define RELEASE(receiver) send((receiver), SEL_FOR("release"))

static inline void *color_attachment(void *descriptor) {
    return object_at(GET(descriptor, "colorAttachments"), SEL_FOR("objectAtIndexedSubscript:"), 0);
}

static inline struct slice text_of(struct game_text text) {
    return (struct slice){text.at, text.length};
}

enum { FLIGHT_COUNT = 3, GROUP_COUNT = 8, VERTEX_COUNT = 16 };
struct bound_item {
    struct game_binding binding;
    void *native;
};

struct resource {
    uint64_t key;
    void *native;
    union {
        struct { uint64_t size; uint32_t usage; } buffer;
        struct {
            uint32_t width, height, layers, usage, samples, levels;
            enum game_format format;
        } texture;
        struct slice shader;
        struct { struct game_binding_layout *entries; uint32_t count; } layout;
        struct { uint32_t *groups, count; } pipeline_layout;
        struct { struct bound_item *entries; uint32_t count, layout; } group;
        struct {
            void *depth_state;
            const struct game_metal_stage *vertex, *fragment, *compute;
            uint32_t groups[GROUP_COUNT];
            uint32_t group_count, samples;
            enum game_format format;
            enum game_topology topology;
            uint8_t cull;
            bool clockwise, depth;
#if EXACT_WORLD_PLANT_LIFE
            float bias_slope;
#endif
        } pipeline;
    };
};

struct metal_chunk {
    void *buffer;
    uint8_t *data;
    size_t room;
};

struct metal_uploads {
    struct metal_chunk *chunks;
    size_t used, count, cursor;
};

struct world_metal {
    void *layer, *device, *queue, *scaler, *no_depth, *flights[FLIGHT_COUNT];
    struct metal_uploads uploads[FLIGHT_COUNT];
#if GAME_METAL_COMPUTE
    void *clamp, *scratch[FLIGHT_COUNT];
    size_t cursor;
#endif
    _Atomic uint64_t extent;
    uint32_t flight, mismatches, generation;
    bool presented;
    struct game_metal_bundle shaders;
    struct resource *resources;
    size_t count, capacity;
};

struct metal_point { size_t x, y, z; };

struct resource *metal_resource(struct world_metal *gpu, enum game_kind kind, uint32_t handle);
void metal_resources_drop(struct world_metal *gpu);
size_t metal_pixel_format(enum game_format format);
const char *metal_update(struct world_metal *gpu, const struct game_command *cmd);
const char *metal_transfer(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at);
void metal_recycle(struct metal_uploads *uploads, bool closing);
const char *metal_copy(void *command, void *from, struct game_rect rect, void *to, uint32_t x, uint32_t y);
const char *metal_render(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at);
void *metal_function(void *device, struct slice bytes, const char *symbol);
#if GAME_METAL_COMPUTE
const char *metal_compute(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at);
#endif
#endif
