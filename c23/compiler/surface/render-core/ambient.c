// game/fixtures/plant-life/src/indirect_ambient.rs
#if EXACT_WORLD_PLANT_LIFE && !defined(__wasm__)
#include "ambient.h"
#include "render-internal.h"
#include "../game-math.h"
#include "../plant-life/balance.h"

#pragma STDC FP_CONTRACT OFF

enum {
    MOTE_COUNT = 96,
    INDEX_COUNT = 6,
    VERTICES = 0x24000000,
    INDICES,
    CULL_PARAMS,
    VIEW_PARAMS,
    SEEDS,
    VISIBLE,
    INDIRECT,
    CULL = VERTICES,
    MOTE = VERTICES + 1,
};

struct mote_seed {
    float x, y, radius, phase;
    float drift_x, drift_y, pulse, warm;
};
static_assert(sizeof(struct mote_seed) == 32);
enum { MOTE_BYTES = MOTE_COUNT * sizeof(struct mote_seed) };

// The hour-long time cycle bounds every input to this operation.
static float fraction(float x) {
    float whole = (float)(int32_t)x;
    return x - (x < whole ? whole - 1.0f : whole);
}

static struct mote_seed seed(uint32_t index) {
    float f = (float)index;
    return (struct mote_seed){
        .x = fraction(f * 0.618034f + 0.13f) * 1.84f - 0.92f,
        .y = fraction(f * 0.754878f + 0.29f) * 1.48f - 0.74f,
        .radius = 0.011f + 0.014f * fraction(f * 0.381966f),
        .phase = fraction(f * 0.430160f) * 0x1.921fb6p+2f,
        .drift_x = (fraction(f * 0.271828f) - 0.5f) * 0.04f,
        .drift_y = 0.012f + fraction(f * 0.141593f) * 0.024f,
        .pulse = 1.2f + fraction(f * 0.577216f) * 2.2f,
        .warm = fraction(f * 0.866025f),
    };
}

static uint32_t visible(float time, float twilight) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < MOTE_COUNT; ++i) {
        struct mote_seed s = seed(i);
        float raw_x = s.x + time * s.drift_x + game_sin(time * 0.65f + s.phase) * 0.06f;
        float raw_y = s.y + time * s.drift_y + game_cos(time * 0.52f + s.phase * 1.3f) * 0.05f;
        float x = fraction(raw_x * 0.5f + 0.5f) * 2.0f - 1.0f;
        float y = fraction(raw_y * 0.5f + 0.5f) * 2.0f - 1.0f;
        if (x < -0.94f || x > 0.94f || y < -0.78f || y > 0.80f)
            continue;
        float twinkle = 0.5f + 0.5f * game_sin(time * s.pulse + s.phase * 2.1f);
        float day = 0.26f + 0.30f * twinkle;
        float night = 0.38f + 0.56f * twinkle * twinkle;
        if (day + (night - day) * twilight >= 0.14f)
            ++count;
    }
    return count;
}

static bool emit(struct game_frame *frame, const struct game_command *commands, size_t count) {
    for (size_t i = 0; i < count; ++i)
        if (!game_emit(frame, commands[i]))
            return false;
    return true;
}

static bool resources(struct game_frame *frame) {
    const float vertices[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    const uint16_t indices[INDEX_COUNT] = {0, 1, 2, 0, 2, 3};
    struct mote_seed seeds[MOTE_COUNT];
    for (uint32_t i = 0; i < MOTE_COUNT; ++i)
        seeds[i] = seed(i);
    const uint32_t uniform = GAME_UNIFORM_BUFFER | GAME_COPY_DST;
    const uint32_t storage = GAME_STORAGE_BUFFER | GAME_COPY_DST;
    const uint32_t count = MOTE_COUNT, index_count = INDEX_COUNT, cull = CULL, mote = MOTE;
    const struct game_binding_layout compute[] = {
        {0, GAME_COMPUTE, GAME_UNIFORM},
        {1, GAME_COMPUTE, GAME_STORAGE_READ},
        {2, GAME_COMPUTE, GAME_STORAGE_READ_WRITE},
        {3, GAME_COMPUTE, GAME_STORAGE_READ_WRITE},
    };
    const struct game_binding inputs[] = {
        {0, GAME_BUFFER, CULL_PARAMS, 0, 16},
        {1, GAME_BUFFER, SEEDS, 0, MOTE_BYTES},
        {2, GAME_BUFFER, VISIBLE, 0, MOTE_BYTES},
        {3, GAME_BUFFER, INDIRECT, 0, 20},
    };
    const struct game_binding_layout render[] = {
        {0, GAME_VERTEX, GAME_UNIFORM},
        {1, GAME_VERTEX, GAME_STORAGE_READ},
    };
    const struct game_binding instances[] = {
        {0, GAME_BUFFER, VIEW_PARAMS, 0, 16},
        {1, GAME_BUFFER, VISIBLE, 0, MOTE_BYTES},
    };
    const struct game_attribute position = {.format = GAME_FLOAT32X2};
    const struct game_vertex_layout quad = {.stride = 8, .attributes = &position, .count = 1};
    const struct game_pipeline pipeline = {
        .layout = MOTE,
        .shader = MOTE,
        .vertex = GAME_TEXT("vs_ambient_mote"),
        .fragment = GAME_TEXT("fs_ambient_mote"),
        .vertices = &quad,
        .vertex_count = 1,
        .format = frame->format,
        .blend = true,
        .color = {GAME_SRC_ALPHA, GAME_ONE, 0},
        .alpha = {GAME_ZERO, GAME_ONE, 0},
        .write_mask = 15,
        .topology = GAME_TRIANGLE_LIST,
        .samples = 1,
    };
    const struct game_command commands[] = {
        {.op = GAME_CREATE_BUFFER,
         .handle = VERTICES,
         .buffer = {sizeof vertices, GAME_VERTEX_BUFFER | GAME_COPY_DST}},
        {.op = GAME_WRITE_BUFFER, .handle = VERTICES, .write_buffer = {0, vertices, sizeof vertices}},
        {.op = GAME_CREATE_BUFFER, .handle = INDICES, .buffer = {sizeof indices, GAME_INDEX | GAME_COPY_DST}},
        {.op = GAME_WRITE_BUFFER, .handle = INDICES, .write_buffer = {0, indices, sizeof indices}},
        {.op = GAME_CREATE_BUFFER, .handle = CULL_PARAMS, .buffer = {16, uniform}},
        {.op = GAME_CREATE_BUFFER, .handle = VIEW_PARAMS, .buffer = {16, uniform}},
        {.op = GAME_CREATE_BUFFER, .handle = SEEDS, .buffer = {MOTE_BYTES, storage}},
        {.op = GAME_WRITE_BUFFER, .handle = SEEDS, .write_buffer = {0, seeds, sizeof seeds}},
        {.op = GAME_CREATE_BUFFER, .handle = VISIBLE, .buffer = {MOTE_BYTES, storage}},
        {.op = GAME_CREATE_BUFFER, .handle = INDIRECT, .buffer = {20, storage | GAME_INDIRECT}},
        {.op = GAME_CREATE_BAKED_SHADER_MODULE,
         .handle = CULL,
         .shader = {GAME_TEXT("plant-life.ambient-cull"), &count, 1}},
        {.op = GAME_CREATE_BAKED_SHADER_MODULE,
         .handle = MOTE,
         .shader = {GAME_TEXT("plant-life.ambient-mote"), &index_count, 1}},
        {.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = CULL, .group_layout = {compute, 4}},
        {.op = GAME_CREATE_BIND_GROUP, .handle = CULL, .group = {CULL, inputs, 4}},
        {.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = CULL, .pipeline_layout = {&cull, 1}},
        {.op = GAME_CREATE_COMPUTE_PIPELINE,
         .handle = CULL,
         .compute_pipeline = {CULL, CULL, GAME_TEXT("cull_ambient_main")}},
        {.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = MOTE, .group_layout = {render, 2}},
        {.op = GAME_CREATE_BIND_GROUP, .handle = MOTE, .group = {MOTE, instances, 2}},
        {.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = MOTE, .pipeline_layout = {&mote, 1}},
        {.op = GAME_CREATE_RENDER_PIPELINE, .handle = MOTE, .pipeline = pipeline},
    };
    return emit(frame, commands, sizeof commands / sizeof *commands);
}

const char *game_ambient(struct game_frame *frame, const struct game_3d_scene *scene, bool fresh) {
    if (!frame->picture || !frame->view)
        return "Missing Plant Life picture for the ambient pass.";
    if (fresh && !resources(frame))
        return "Cannot allocate the Plant Life ambient buffers and pipelines.";
    float aspect = (float)(frame->width ? frame->width : 1) / (float)(frame->height ? frame->height : 1);
    uint64_t now = scene->away > UINT64_MAX - scene->tick ? UINT64_MAX : scene->tick + scene->away;
    uint64_t day = plant_seconds(PLANT_DAY_S);
    float time = (float)(now % plant_seconds(3600)) / (float)PLANT_HZ;
    float phase = (float)(now % day) / (float)day;
    float twilight = (0.25f - game_sin(phase * 0x1.921fb6p+2f)) / 0.5f;
    twilight = twilight < 0 ? 0 : twilight > 1 ? 1 : twilight;
    const struct {
        uint32_t count;
        float seconds, twilight, aspect;
    } params = {MOTE_COUNT, time, twilight, aspect};
    static_assert(sizeof params == 16);
    const float view[] = {aspect, twilight, time, 0};
    const uint32_t args[5] = {INDEX_COUNT};
    const struct game_command commands[] = {
        {.op = GAME_WRITE_BUFFER, .handle = CULL_PARAMS, .write_buffer = {0, &params, sizeof params}},
        {.op = GAME_WRITE_BUFFER, .handle = VIEW_PARAMS, .write_buffer = {0, view, sizeof view}},
        {.op = GAME_WRITE_BUFFER, .handle = INDIRECT, .write_buffer = {0, args, sizeof args}},
        {.op = GAME_BEGIN_COMPUTE_PASS},
        {.op = GAME_SET_COMPUTE_PIPELINE, .handle = CULL},
        {.op = GAME_SET_COMPUTE_BIND_GROUP, .handle = CULL},
        {.op = GAME_DISPATCH_WORKGROUPS, .dispatch = {(MOTE_COUNT + 63) / 64, 1, 1}},
        {.op = GAME_END_COMPUTE_PASS},
        {.op = GAME_BEGIN_RENDER_PASS, .pass = {.view = frame->view}},
        {.op = GAME_SET_PIPELINE, .handle = MOTE},
        {.op = GAME_SET_BIND_GROUP, .handle = MOTE},
        {.op = GAME_SET_VERTEX_BUFFER, .handle = VERTICES, .set_buffer = {.size = 4 * 8}},
        {.op = GAME_SET_INDEX_BUFFER, .handle = INDICES, .set_buffer = {.size = INDEX_COUNT * 2}},
    };
    if (!emit(frame, commands, sizeof commands / sizeof *commands))
        return "Cannot encode the Plant Life ambient pass.";
    struct game_command draw = {.op = GAME_DRAW_INDEXED_INDIRECT, .handle = INDIRECT};
    if (!scene->indirect)
        draw = (struct game_command){.op = GAME_DRAW_INDEXED,
                                     .draw = {.count = INDEX_COUNT, .instances = visible(time, twilight)}};
    if ((scene->indirect || draw.draw.instances) && !game_emit(frame, draw))
        return "Cannot encode the Plant Life ambient draw.";
    if (!game_emit(frame, (struct game_command){.op = GAME_END_RENDER_PASS}))
        return "Cannot finish the Plant Life ambient pass.";
    return nullptr;
}
#endif
