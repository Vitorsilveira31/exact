// game/3d/src/{shapes,model_draw,encode}.rs and game/render-core/src/{poses,records}.rs
#ifndef EXACT_GAME_RENDER_3D_H
#define EXACT_GAME_RENDER_3D_H
#include "render.h"

struct plant_context;
struct game_asset_family;

struct game_3d_pose {
    float translation[3], rotation[4], scale[3];
};
struct game_3d_payload {
    float slots[32];
};
struct game_3d_mesh {
    const void *vertices;
    const uint32_t *indices;
    uint32_t vertex_count, index_count, stride; // 28 bytes for primitives, 36 for textured models
};
struct game_3d_instance {
    uint32_t mesh, first, count;
    int32_t base_vertex;
    uint32_t pose, material, flags, over; // A zero override leaves the model's material intact.
    uint8_t cull;                         // None, front, back
    float bounds[2][3];                   // Mesh-local bounds of one model part.
};
struct game_3d_scene {
    float view_projection[16];
    uint64_t tick, away;
    bool indirect;
    const struct game_3d_pose *previous, *now;
    uint32_t pose_count;
    const struct game_3d_mesh *meshes;
    uint32_t mesh_count;
    const struct game_3d_instance *instances;
    uint32_t instance_count;
    const struct game_3d_payload *payloads; // Slot zero holds the lights.
    uint32_t payload_count;
    const struct plant_context *plant;
    const struct game_asset_family *assets;
};

struct game_scene_targets {
    uint32_t color, color_view, depth, depth_view;
    uint32_t globals, core_layout;
    float phase;
};

float game_pose_mix(float a, float b, float phase);
uint32_t game_spatial_key(const float bounds[2][3], const struct game_3d_pose *now);
uint32_t game_depth_key(const float m[16], const float a[3], const float b[3], float phase);

// Scene arrays are borrowed during encoding. The caller may append overlays before game_present.
const char *game_3d_frame(struct game_renderer *renderer, struct game_frame *frame, struct game_view view,
                          const struct game_3d_scene *scene);
#endif
