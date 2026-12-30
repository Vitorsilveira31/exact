// game/3d/src/particles.rs
#if EXACT_WORLD_PLANT_LIFE
#include "report.h"
#include "../plant-life/draw.h"
#include <math.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

static uint32_t tint(const float colour[4]) {
    uint32_t rgba = 0;
    for (unsigned i = 0; i < 4; ++i) {
        float unit = fminf(1, fmaxf(0, colour[i]));
        rgba |= (uint32_t)(unit * 255 + 0.5f) << (8 * i);
    }
    return rgba;
}

static bool place(struct web_report *report, const struct plant_context *plant, uint32_t i, float phase) {
    const struct plant_emitter *e = &plant->emitters[i];
    struct plant_vec3 at = e->at;
    float center[] = {at.x, at.y, at.z};
    // World-space bursts keep their spawn point. Streams follow their owner's pose.
    if (!e->burst && plant->emitter_previous) {
        struct plant_vec3 old = plant->emitter_previous[i];
        center[0] = game_pose_mix(old.x, at.x, phase);
        center[1] = game_pose_mix(old.y, at.y, phase);
        center[2] = game_pose_mix(old.z, at.z, phase);
    }
    float projected[3];
    if (!web_project(report, center, projected))
        return true;
    float rect[] = {projected[0], projected[1], projected[0], projected[1]};
    float radius = fmaxf(0.05f, fmaxf(e->size[0], e->size[1]));
    struct plant_vec3 extent =
        e->spawn == PLANT_SPAWN_BOX
            ? e->half_size
            : (struct plant_vec3){e->radius, e->spawn == PLANT_SPAWN_CONE ? 0 : e->radius, e->radius};
    float half[] = {fmaxf(extent.x, radius), fmaxf(extent.y, radius), fmaxf(extent.z, radius)};
    for (unsigned mask = 0; mask < 8; ++mask) {
        float corner[3], pixel[3];
        for (unsigned axis = 0; axis < 3; ++axis)
            corner[axis] = center[axis] + ((mask >> axis) & 1 ? half[axis] : -half[axis]);
        if (!web_project(report, corner, pixel))
            continue;
        rect[0] = fminf(rect[0], pixel[0]);
        rect[1] = fminf(rect[1], pixel[1]);
        rect[2] = fmaxf(rect[2], pixel[0]);
        rect[3] = fmaxf(rect[3], pixel[1]);
    }
    return web_place(report, rect, projected[2], tint(e->colour[0]));
}

bool web_report_particles(struct web_report *report, const struct game_3d_scene *scene, float phase,
                          uint64_t tick) {
    // The report walks one record per emitter by blend key, independent of particle age.
    (void)tick;
    const struct plant_context *plant = scene->plant;
    if (!plant || !plant->emitter_count)
        return true;
    if (!plant->emitters)
        return false;
    for (unsigned blend = 0; blend < 2; ++blend)
        for (uint32_t i = 0; i < plant->emitter_count; ++i)
            if (plant->emitters[i].additive == blend && !place(report, plant, i, phase))
                return false;
    return true;
}
#endif
