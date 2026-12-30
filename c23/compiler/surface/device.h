// gpu/device/src/types.rs. Native frames carry typed data directly instead of wire offsets.
#ifndef EXACT_GAME_DEVICE_H
#define EXACT_GAME_DEVICE_H
#include "game-input.h"
#include <stddef.h>

// Handles identify a (kind, index) in frame.generation. Zero denotes an absent resource.
enum game_kind : uint8_t {
    GAME_BUFFER,
    GAME_TEXTURE,
    GAME_TEXTURE_VIEW,
    GAME_SAMPLER,
    GAME_SHADER_MODULE,
    GAME_BIND_GROUP_LAYOUT,
    GAME_BIND_GROUP,
    GAME_PIPELINE_LAYOUT,
    GAME_RENDER_PIPELINE,
    GAME_COMPUTE_PIPELINE
};
enum game_usage : uint32_t {
    GAME_COPY_SRC = 1,
    GAME_COPY_DST = 2,
    GAME_INDEX = 4,
    GAME_VERTEX_BUFFER = 8,
    GAME_UNIFORM_BUFFER = 16,
    GAME_STORAGE_BUFFER = 32,
    GAME_INDIRECT = 64,
    GAME_TEXTURE_BINDING = 4,
    GAME_RENDER_ATTACHMENT = 8,
    GAME_TRANSIENT = 16
};
enum game_format : uint8_t {
    GAME_RGBA8_UNORM,
    GAME_RGBA8_SRGB,
    GAME_BGRA8_UNORM,
    GAME_BGRA8_SRGB,
    GAME_DEPTH32_FLOAT,
    GAME_R8_UNORM,
    GAME_RGBA16_FLOAT,
    GAME_RG16_FLOAT,
    GAME_R32_UINT,
    GAME_R32_FLOAT,
    GAME_ASTC4X4_UNORM,
    GAME_ASTC4X4_SRGB,
    GAME_ASTC8X8_UNORM,
    GAME_ASTC8X8_SRGB,
    GAME_BC7_UNORM,
    GAME_BC7_SRGB
};
enum game_stage : uint8_t { GAME_VERTEX, GAME_FRAGMENT, GAME_VERTEX_FRAGMENT, GAME_COMPUTE };
enum game_binding_kind : uint8_t {
    GAME_UNIFORM,
    GAME_STORAGE_READ,
    GAME_TEXTURE_SAMPLE,
    GAME_SAMPLER_BINDING,
    GAME_DEPTH_TEXTURE,
    GAME_COMPARISON_SAMPLER,
    GAME_TEXTURE_ARRAY,
    GAME_STORAGE_READ_WRITE,
    GAME_TEXTURE_UNFILTERABLE = 11,
    GAME_TEXTURE_UINT
};
enum game_vertex_format : uint8_t {
    GAME_FLOAT32,
    GAME_FLOAT32X2,
    GAME_FLOAT32X3,
    GAME_FLOAT32X4,
    GAME_UINT32,
    GAME_UNORM8X4
};
enum game_topology : uint8_t {
    GAME_POINT_LIST,
    GAME_LINE_LIST,
    GAME_LINE_STRIP,
    GAME_TRIANGLE_LIST,
    GAME_TRIANGLE_STRIP
};
enum game_compare : uint8_t {
    GAME_NEVER,
    GAME_LESS,
    GAME_EQUAL,
    GAME_LESS_EQUAL,
    GAME_GREATER,
    GAME_NOT_EQUAL,
    GAME_GREATER_EQUAL,
    GAME_ALWAYS
};
enum game_blend_factor : uint8_t {
    GAME_ZERO,
    GAME_ONE,
    GAME_SRC,
    GAME_ONE_MINUS_SRC,
    GAME_SRC_ALPHA,
    GAME_ONE_MINUS_SRC_ALPHA,
    GAME_DST,
    GAME_ONE_MINUS_DST,
    GAME_DST_ALPHA,
    GAME_ONE_MINUS_DST_ALPHA,
    GAME_CONSTANT,
    GAME_ONE_MINUS_CONSTANT
};
struct game_blend_component {
    enum game_blend_factor src, dst;
    uint8_t operation; // Add, subtract, reverse subtract, min, max
};
struct game_rect {
    uint32_t x, y, width, height;
};
struct game_viewport {
    float x, y, width, height, min_depth, max_depth;
};
struct game_attribute {
    enum game_vertex_format format;
    uint64_t offset;
    uint32_t location;
};
struct game_vertex_layout {
    uint64_t stride;
    bool instance;
    const struct game_attribute *attributes;
    uint32_t count;
};
struct game_binding_layout {
    uint32_t binding;
    enum game_stage visibility;
    enum game_binding_kind kind;
};
struct game_binding {
    uint32_t binding;
    enum game_kind kind; // Buffer, texture view or sampler
    uint32_t handle;
    uint64_t offset, size;
};
struct game_pipeline {
    uint32_t layout, shader;
    struct game_text vertex, fragment;
    const struct game_vertex_layout *vertices;
    uint32_t vertex_count;
    enum game_format format;
    bool blend;
    struct game_blend_component color, alpha;
    uint32_t write_mask;
    bool depth, depth_write;
    enum game_compare compare;
    enum game_topology topology;
    uint8_t samples, cull;
    bool clockwise;
#if EXACT_WORLD_PLANT_LIFE
    float bias_slope;
#endif
};
struct game_pass {
    uint32_t view, resolve, depth;
    bool clear, discard, clear_depth, discard_depth;
    float color[4], depth_value;
    const uint32_t *reads;
    uint32_t read_count, pass;
};
enum game_op : uint8_t {
    GAME_CREATE_BUFFER = 0,
    GAME_CREATE_TEXTURE,
    GAME_CREATE_TEXTURE_VIEW,
    GAME_CREATE_SAMPLER,
    GAME_CREATE_BIND_GROUP_LAYOUT = 5,
    GAME_CREATE_BIND_GROUP,
    GAME_CREATE_PIPELINE_LAYOUT,
    GAME_CREATE_RENDER_PIPELINE,
    GAME_DESTROY,
    GAME_WRITE_BUFFER,
    GAME_WRITE_TEXTURE,
    GAME_BEGIN_RENDER_PASS,
    GAME_SET_PIPELINE,
    GAME_SET_BIND_GROUP,
    GAME_SET_VERTEX_BUFFER,
    GAME_SET_INDEX_BUFFER,
    GAME_SET_VIEWPORT,
    GAME_SET_SCISSOR,
    GAME_DRAW,
    GAME_DRAW_INDEXED,
    GAME_DRAW_INDEXED_INDIRECT = 22,
    GAME_END_RENDER_PASS = 23,
#ifdef __wasm__
    GAME_READ_TEXTURE = 24,
#endif
    GAME_PRESENT = 25,
    GAME_CREATE_BAKED_SHADER_MODULE = 28,
    GAME_SET_BLEND_CONSTANT,
    GAME_COPY_TEXTURE,
    GAME_CREATE_COMPUTE_PIPELINE,
    GAME_BEGIN_COMPUTE_PASS,
    GAME_SET_COMPUTE_PIPELINE,
    GAME_SET_COMPUTE_BIND_GROUP,
    GAME_DISPATCH_WORKGROUPS,
    GAME_END_COMPUTE_PASS = 37
};
struct game_command {
    enum game_op op;
    uint32_t handle; // Resource created, destroyed, written or set
    union {
        struct {
            uint64_t size;
            uint32_t usage;
        } buffer;
        struct {
            uint32_t width, height;
            enum game_format format;
            uint32_t usage, samples, layers;
#if EXACT_WORLD_PLANT_LIFE
            uint32_t levels;
#endif
        } texture;
        uint32_t texture_view; // Source texture
        struct {
            uint8_t address, mag, min, mipmap;
#if EXACT_WORLD_PLANT_LIFE
            uint8_t anisotropy;
            bool comparison;
            enum game_compare compare;
#endif
        } sampler; // Clamp/Repeat/Mirror and Nearest/Linear
        struct {
            const struct game_binding_layout *entries;
            uint32_t count;
        } group_layout;
        struct {
            uint32_t layout;
            const struct game_binding *entries;
            uint32_t count;
        } group;
        struct {
            const uint32_t *groups;
            uint32_t count;
        } pipeline_layout;
        struct game_pipeline pipeline;
        struct {
            uint32_t layout, shader;
            struct game_text entry;
        } compute_pipeline;
        enum game_kind destroy;
        struct {
            uint64_t offset;
            const void *data;
            uint32_t size;
        } write_buffer;
        struct {
            struct game_rect region;
            const void *data;
            uint32_t size, bytes_per_row, layer;
#if EXACT_WORLD_PLANT_LIFE
            uint32_t level;
#endif
        } write_texture;
        struct game_pass pass;
        uint32_t group_index;
        struct {
            uint32_t slot;
            uint64_t offset, size;
            bool index32;
        } set_buffer;
        struct game_viewport viewport;
        struct game_rect scissor;
        struct {
            uint32_t first, count, first_instance, instances;
            int32_t base_vertex;
        } draw;
        uint64_t indirect_offset;
#ifdef __wasm__
        uint64_t readback;
#endif
        struct {
            uint32_t x, y, z;
        } dispatch;
        struct {
            uint32_t surface, texture;
        } present;
        struct {
            struct game_text name;
            const uint32_t *words;
            uint32_t count;
        } shader;
        float blend_constant[4];
        struct {
            uint32_t source;
            struct game_rect region;
            uint32_t target, x, y;
        } copy;
    };
};

struct game_frame {
    struct game_command *commands;
    uint32_t count, generation;
    uint64_t submission;
    uint32_t picture, view, width, height;
    enum game_format format;
    uint32_t capacity;
    struct game_frame_block *storage;
};

// A frame owns a copy of all command data until the host releases it after submission.
bool game_frame_push(struct game_frame *frame, struct game_command command);
void game_frame_drop(struct game_frame *frame);
bool game_present(struct game_frame *frame);
#endif
