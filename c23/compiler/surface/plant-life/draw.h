// Plant Life borrows the selected models for the lifetime of the visual.
#ifndef EXACT_PLANT_LIFE_DRAW_H
#define EXACT_PLANT_LIFE_DRAW_H
#include "../render-core/render.h"
#include "picture.h"

struct plant_visual;
struct game_3d_mesh;
struct game_3d_scene;

// The camera pose and lens already include the view's interpolation phase.
struct plant_context {
    struct plant_camera camera;
    const struct plant_camera *previous_camera;
    struct plant_sky_light sky;
    const struct plant_lamp *lamps;
    uint32_t lamp_count;
    const struct plant_emitter *emitters;
    const struct plant_vec3 *emitter_previous;
    uint32_t emitter_count;
};

float plant_camera_tangent(float lens_angle);
struct plant_quat plant_rotation_at(struct plant_quat a, struct plant_quat b, float t);

// Capture the preceding tick before the final step in a batch of simulation ticks.
const char *plant_visual_capture(struct plant_visual **visual, const struct plant_world *w);

// The returned meshes belong to the visual and borrow vertices from its asset family.
const char *plant_visual_meshes(struct plant_visual **visual, const struct game_asset_family *assets,
                               const struct game_3d_mesh **meshes, uint32_t *count);

// The scene is borrowed until the next capture, report or draw.
const char *plant_report_scene(struct plant_visual **visual, const struct game_asset_family *assets,
                               const struct plant_world *w, struct game_view view, const struct game_3d_scene **out);
uint64_t plant_report_key(const struct plant_visual *visual, uint32_t instance, uint64_t *owner);

// Pass a zeroed frame. Success includes presentation of the garden.
const char *plant_draw(struct plant_visual **visual, struct game_asset_family *assets, struct plant_world *w,
                       struct game_frame *frame, struct game_view view);
#if defined(__wasm__)
void plant_visual_invalidate(struct plant_visual *visual);
void plant_visual_detach(struct plant_visual *visual);
#endif
void plant_visual_drop(struct plant_visual *visual);
#endif
