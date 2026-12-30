// game/render-core/src/{gpu,records}.rs
#ifndef EXACT_RENDER_CORE_SOLIDS_H
#define EXACT_RENDER_CORE_SOLIDS_H
#include "render-3d.h"
#include "render-internal.h"

enum solid_pass { SUN_DEPTH, VIEW_DEPTH, LIT_SCENE, LIT_SCENE_SUN };
struct solid_target {
    uint32_t texture, view;
};
struct solid_bounds {
    float limit[2][3];
};
struct solid_geometry {
    uint32_t vertex, index, vertex_bytes, index_bytes;
    struct solid_bounds bounds;
};
struct solid_record {
    uint32_t pose, payload, word0, word1, clip;
};
struct solid_row {
    const struct game_3d_instance *instance;
    uint32_t original, cell, depth;
    uint8_t passes;
    bool model;
    struct solid_bounds world;
};
struct solid_table {
    uint32_t handle, capacity, written;
    uint8_t *mirror;
};
struct game_solid_state {
    void *post;
    struct solid_target sun[2], color, msaa, depth;
    struct game_binding pools[8];
    uint32_t reads[6];
    struct solid_geometry *geometry;
    uint32_t mesh_count;
    uint32_t shader, own_layout, sun_layout, layout, lit_layout, sampler, sky, triangle;
    uint32_t own, core, inputs;
    // Pass, primitive or model, alpha mode, culling mode.
    uint32_t pipelines[4][2][3][3];
    struct solid_table before, now, records, order, payloads;
    struct solid_table grid, lamps;
    uint32_t *grid_words;
    float *lamp_rows;
    struct solid_record *encoded;
    struct solid_row *rows;
    uint32_t *ordered;
    uint32_t scratch_count;
};

struct solid_frame {
    struct game_render_state *state;
    struct game_solid_state *held;
    const struct game_3d_scene *scene;
    struct game_frame *frame;
    float phase;
    float cascades[2][16];
    uint32_t opaque;
};

struct solid_globals {
    float matrix[16], viewport[2], phase;
    uint32_t instance_base;
    float reads[4][16];
    uint32_t time[4];
};

static_assert(sizeof(struct game_3d_pose) == 40);
static_assert(sizeof(struct game_3d_payload) == 128);
static_assert(sizeof(struct solid_record) == 20);
static_assert(sizeof(struct solid_globals) == 352);

#define EMIT(...)                                                                                            \
    do {                                                                                                     \
        if (!game_frame_push(f->frame, (struct game_command){__VA_ARGS__}))                                  \
            return false;                                                                                    \
    } while (0)
bool game_solids_prepare(struct solid_frame *f, bool fresh, bool resized);
void game_solids_order(struct solid_frame *f);
bool game_solids_pipelines(struct solid_frame *f, bool shadows);
bool game_solids_pass(struct solid_frame *f, enum solid_pass pass, uint32_t cascade);
#endif
