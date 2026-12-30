// game/render-core/src/{frame,lit}.rs and game/fixtures/plant-life/src/host.rs
#if EXACT_WORLD_PLANT_LIFE
#include "solids.h"
#include "ambient.h"
#include "cascade.h"
#include "particles.h"
#include "post.h"
#include "../plant-life/draw.h"
#include <stdlib.h>

static const char *scene_passes(struct solid_frame *f, bool fresh, bool resized) {
    const struct game_3d_scene *scene = f->scene;
    bool shadows = scene->plant->sky.shadows;
    if (shadows && !game_cascades(scene, (float)f->frame->width / f->frame->height, f->cascades))
        return "Cannot fit the garden's two sun cascades";
    if (!game_solids_prepare(f, fresh, resized))
        return "Cannot prepare the garden's geometry, materials or lights";
    if (!game_solids_pipelines(f, shadows))
        return "Cannot create the garden's solid pipelines";
    const char *error =
        game_particles(f->frame, scene, fresh, f->state->core_layout, f->state->globals, true, f->phase);
    if (error)
        return error;
    if (shadows && (!game_solids_pass(f, SUN_DEPTH, 0) || !game_solids_pass(f, SUN_DEPTH, 1)))
        return "Cannot encode the garden's sun shadows";
    if (!game_solids_pass(f, VIEW_DEPTH, 0) || !game_solids_pass(f, shadows ? LIT_SCENE_SUN : LIT_SCENE, 0))
        return "Cannot encode the garden's depth and color passes";
    struct game_scene_targets targets = {
        .color = f->held->color.texture,
        .color_view = f->held->color.view,
        .depth = f->state->depth,
        .depth_view = f->state->depth_view,
        .globals = f->state->globals,
        .core_layout = f->state->core_layout,
        .phase = f->phase,
    };
    error = game_post(f->frame, scene, &targets, fresh, resized, &f->held->post);
#ifdef __wasm__
    return error;
#else
    return error ? error : game_ambient(f->frame, scene, fresh);
#endif
}

const char *game_3d_frame(struct game_renderer *renderer, struct game_frame *frame, struct game_view view,
                          const struct game_3d_scene *scene) {
    if (!scene || !scene->plant || !scene->assets || !scene->payloads || scene->payload_count <= 236
        || (scene->pose_count && !scene->now) || (scene->mesh_count && !scene->meshes)
        || (scene->instance_count && !scene->instances))
        return "Missing Plant Life scene data";
    struct game_render_state next;
    bool fresh;
    const char *error = game_render_begin(renderer, frame, view, &next, &fresh);
    if (error)
        return error;
    bool resized = fresh || renderer->state->width != next.width || renderer->state->height != next.height;
    if (fresh) {
        next.solids = calloc(1, sizeof *next.solids);
        if (!next.solids)
            return "Cannot allocate the Plant Life renderer";
    }
    struct solid_frame f = {
        .state = &next,
        .held = next.solids,
        .frame = frame,
        .scene = scene,
        .phase = view.phase,
    };
    error = scene_passes(&f, fresh, resized);
    if (!error) {
        if (fresh)
            game_renderer_drop(renderer);
        error = game_render_commit(renderer, &next);
    }
    if (error) {
        // A partially encoded frame cannot leave a reusable resource cache.
        if (fresh)
            game_solids_drop(next.solids);
        else
            game_renderer_drop(renderer);
    }
    return error;
}
#endif
