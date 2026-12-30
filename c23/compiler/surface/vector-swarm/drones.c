// game/fixtures/vector-swarm/src/overlay.rs
#if EXACT_WORLD_VECTOR_SWARM
#include "drones.h"
#include "../game-math.h"

enum {
    VERTICES = 0x20000000u,
    INDICES,
    CULL_PARAMS,
    VIEW_PARAMS,
    INPUT_DRONES,
    VISIBLE_INSTANCES,
    INDIRECT_ARGS,
    CULL = VERTICES,
    MESH = VERTICES + 1,
    MESH_PIPE = VERTICES,
    INDEX_COUNT = 18,
    VERTEX_BYTES = 7 * 12,
    INDEX_BYTES = INDEX_COUNT * 2,
    INSTANCE_BYTES = VECTOR_SWARM_MAX_DRONES * 32,
};
static_assert(VECTOR_SWARM_MAX_DRONES == 64);

#define EMIT(...)                                                                                            \
    do {                                                                                                     \
        if (!game_frame_push(frame, (struct game_command){__VA_ARGS__}))                                     \
            return false;                                                                                    \
    } while (0)

static bool mesh_buffers(struct game_frame *frame) {
    float vertices[7][3] = {};
    for (unsigned i = 0; i < 6; ++i) {
        float angle = ((float)i / 6.0f) * 0x1.921fb6p+2f;
        float r = i % 2 == 0 ? 1.0f : 0.48f;
        vertices[i + 1][0] = game_cos(angle) * r;
        vertices[i + 1][1] = game_sin(angle) * r;
        vertices[i + 1][2] = r;
    }
    const uint16_t indices[INDEX_COUNT] = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 5, 0, 5, 6, 0, 6, 1};
    EMIT(.op = GAME_CREATE_BUFFER, .handle = VERTICES,
         .buffer = {sizeof vertices, GAME_VERTEX_BUFFER | GAME_COPY_DST});
    EMIT(.op = GAME_WRITE_BUFFER, .handle = VERTICES, .write_buffer = {0, vertices, sizeof vertices});
    EMIT(.op = GAME_CREATE_BUFFER, .handle = INDICES, .buffer = {sizeof indices, GAME_INDEX | GAME_COPY_DST});
    EMIT(.op = GAME_WRITE_BUFFER, .handle = INDICES, .write_buffer = {0, indices, sizeof indices});

    const uint32_t uniform = GAME_UNIFORM_BUFFER | GAME_COPY_DST;
    const uint32_t storage = GAME_STORAGE_BUFFER | GAME_COPY_DST;
    EMIT(.op = GAME_CREATE_BUFFER, .handle = CULL_PARAMS, .buffer = {16, uniform});
    EMIT(.op = GAME_CREATE_BUFFER, .handle = VIEW_PARAMS, .buffer = {16, uniform});
    EMIT(.op = GAME_CREATE_BUFFER, .handle = INPUT_DRONES, .buffer = {INSTANCE_BYTES, storage});
    EMIT(.op = GAME_CREATE_BUFFER, .handle = VISIBLE_INSTANCES, .buffer = {INSTANCE_BYTES, storage});

    // The culler overwrites only instance_count, including when no drone survives.
    const uint32_t args[5] = {INDEX_COUNT, 0, 0, 0, 0};
    EMIT(.op = GAME_CREATE_BUFFER, .handle = INDIRECT_ARGS, .buffer = {sizeof args, storage | GAME_INDIRECT});
    EMIT(.op = GAME_WRITE_BUFFER, .handle = INDIRECT_ARGS, .write_buffer = {0, args, sizeof args});
    return true;
}

static bool create_pipelines(struct game_frame *frame) {
    const uint32_t count = VECTOR_SWARM_MAX_DRONES, indices = INDEX_COUNT;
    EMIT(.op = GAME_CREATE_BAKED_SHADER_MODULE, .handle = CULL,
         .shader = {GAME_TEXT("vector-swarm.cull"), &count, 1});
    EMIT(.op = GAME_CREATE_BAKED_SHADER_MODULE, .handle = MESH,
         .shader = {GAME_TEXT("vector-swarm.mesh"), &indices, 1});

    const struct game_binding_layout compute_layout[] = {
        {0, GAME_COMPUTE, GAME_UNIFORM},
        {1, GAME_COMPUTE, GAME_STORAGE_READ},
        {2, GAME_COMPUTE, GAME_STORAGE_READ_WRITE},
        {3, GAME_COMPUTE, GAME_STORAGE_READ_WRITE},
    };
    const struct game_binding compute[] = {
        {0, GAME_BUFFER, CULL_PARAMS, 0, 16},
        {1, GAME_BUFFER, INPUT_DRONES, 0, INSTANCE_BYTES},
        {2, GAME_BUFFER, VISIBLE_INSTANCES, 0, INSTANCE_BYTES},
        {3, GAME_BUFFER, INDIRECT_ARGS, 0, 20},
    };
    const uint32_t cull = CULL, mesh = MESH;
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = CULL, .group_layout = {compute_layout, 4});
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = CULL, .group = {CULL, compute, 4});
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = CULL, .pipeline_layout = {&cull, 1});
    EMIT(.op = GAME_CREATE_COMPUTE_PIPELINE, .handle = CULL,
         .compute_pipeline = {CULL, CULL, GAME_TEXT("cull_main")});

    const struct game_binding_layout vertex_layout[] = {
        {0, GAME_VERTEX, GAME_UNIFORM},
        {1, GAME_VERTEX, GAME_STORAGE_READ},
    };
    const struct game_binding vertex[] = {
        {0, GAME_BUFFER, VIEW_PARAMS, 0, 16},
        {1, GAME_BUFFER, VISIBLE_INSTANCES, 0, INSTANCE_BYTES},
    };
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = MESH, .group_layout = {vertex_layout, 2});
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = MESH, .group = {MESH, vertex, 2});
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = MESH, .pipeline_layout = {&mesh, 1});
    const struct game_attribute attributes[] = {{GAME_FLOAT32X2, 0, 0}, {GAME_FLOAT32, 8, 1}};
    const struct game_vertex_layout layout = {.stride = 12, .attributes = attributes, .count = 2};
    EMIT(.op = GAME_CREATE_RENDER_PIPELINE, .handle = MESH_PIPE,
         .pipeline = {.layout = MESH,
                      .shader = MESH,
                      .vertex = GAME_TEXT("vs_drone"),
                      .fragment = GAME_TEXT("fs_drone"),
                      .vertices = &layout,
                      .vertex_count = 1,
                      .format = frame->format,
                      .blend = true,
                      .color = {GAME_SRC_ALPHA, GAME_ONE_MINUS_SRC_ALPHA, 0},
                      .alpha = {GAME_ONE, GAME_ONE_MINUS_SRC_ALPHA, 0},
                      .write_mask = 15,
                      .topology = GAME_TRIANGLE_LIST,
                      .samples = 1});
    return true;
}

bool vector_swarm_draw_drones(struct game_frame *frame, const struct vector_swarm *sim, bool fresh,
                              bool indirect, uint32_t *alive) {
    if (!frame->view || !frame->width || !frame->height)
        return false;
    if (fresh && (!mesh_buffers(frame) || !create_pipelines(frame)))
        return false;
    struct vector_swarm_drone drones[VECTOR_SWARM_MAX_DRONES];
    uint32_t count = vector_swarm_snapshot(sim, drones);
    float input[VECTOR_SWARM_MAX_DRONES][8];
    uint32_t active = 0;
    for (uint32_t i = 0; i < count; i++) {
        const struct vector_swarm_drone *drone = &drones[i];
        active += drone->alive;
        input[i][0] = drone->x;
        input[i][1] = drone->y;
        input[i][2] = drone->radius;
        input[i][3] = (float)drone->kind;
        input[i][4] = drone->vx;
        input[i][5] = drone->vy;
        input[i][6] = drone->alive ? 1.0f : 0.0f;
        input[i][7] = 0;
    }
    const struct vector_swarm_arena *arena = &sim->arena;
    float aspect = (float)frame->width / (float)frame->height;
    float time = (float)arena->phase_ticks / 60.0f;
    const struct {
        uint32_t count;
        float aspect, time;
        uint32_t direct_count;
    } cull = {count, aspect, time, indirect ? 0 : active};
    static_assert(sizeof cull == 16);
    const float view[] = {aspect, arena->pulse_radius, arena->pulse_alpha, time};
    EMIT(.op = GAME_WRITE_BUFFER, .handle = CULL_PARAMS, .write_buffer = {0, &cull, sizeof cull});
    EMIT(.op = GAME_WRITE_BUFFER, .handle = VIEW_PARAMS, .write_buffer = {0, view, sizeof view});
    if (count)
        EMIT(.op = GAME_WRITE_BUFFER, .handle = INPUT_DRONES, .write_buffer = {0, input, count * 32});

    EMIT(.op = GAME_BEGIN_COMPUTE_PASS);
    EMIT(.op = GAME_SET_COMPUTE_PIPELINE, .handle = CULL);
    EMIT(.op = GAME_SET_COMPUTE_BIND_GROUP, .handle = CULL);
    EMIT(.op = GAME_DISPATCH_WORKGROUPS, .dispatch = {1, 1, 1});
    EMIT(.op = GAME_END_COMPUTE_PASS);

    EMIT(.op = GAME_BEGIN_RENDER_PASS, .pass = {.view = frame->view});
    EMIT(.op = GAME_SET_PIPELINE, .handle = MESH_PIPE);
    EMIT(.op = GAME_SET_BIND_GROUP, .handle = MESH);
    EMIT(.op = GAME_SET_VERTEX_BUFFER, .handle = VERTICES, .set_buffer = {.size = VERTEX_BYTES});
    EMIT(.op = GAME_SET_INDEX_BUFFER, .handle = INDICES, .set_buffer = {.size = INDEX_BYTES});
    if (indirect)
        EMIT(.op = GAME_DRAW_INDEXED_INDIRECT, .handle = INDIRECT_ARGS);
    else if (active)
        EMIT(.op = GAME_DRAW_INDEXED, .draw = {.count = INDEX_COUNT, .instances = active});
    EMIT(.op = GAME_END_RENDER_PASS);
    *alive = active;
    return true;
}
#endif
