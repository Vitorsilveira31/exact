// game/3d/src/{model_draw,producer,lamps}.rs
#if EXACT_WORLD_PLANT_LIFE
#include "report.h"
#include "../plant-life/draw.h"
#include "../plant-life/look.h"
#include <float.h>
#include <stdlib.h>
#include <string.h>

struct bounds { float at[2][3]; };
struct record {
    uint64_t key, owner;
    uint32_t index, cell;
    bool model, mirrored;
};

static int compare(const void *a, const void *b) {
    const struct record *left = a, *right = b;
    if (left->model != right->model)
        return left->model ? -1 : 1;
    if (left->mirrored != right->mirrored)
        return left->mirrored ? 1 : -1;
    if (left->key >> 32 != right->key >> 32)
        return left->key < right->key ? -1 : 1;
    if (left->cell != right->cell)
        return left->cell < right->cell ? -1 : 1;
    if (left->key != right->key)
        return left->key < right->key ? -1 : 1;
    if (left->owner != right->owner)
        return left->owner < right->owner ? -1 : 1;
    return (left->index > right->index) - (left->index < right->index);
}

static void primitive(const struct game_3d_mesh *mesh, struct bounds *b) {
    for (unsigned axis = 0; axis < 3; ++axis) {
        b->at[0][axis] = FLT_MAX;
        b->at[1][axis] = -FLT_MAX;
    }
    const uint8_t *vertex = mesh->vertices;
    for (uint32_t i = 0; i < mesh->vertex_count; ++i, vertex += mesh->stride) {
        float position[3];
        memcpy(position, vertex, sizeof position);
        for (unsigned axis = 0; axis < 3; ++axis) {
            float c = position[axis];
            if (b->at[0][axis] > c) b->at[0][axis] = c;
            if (b->at[1][axis] < c) b->at[1][axis] = c;
        }
    }
}

static bool mirrored(const float scale[3]) {
    return (scale[0] < 0) ^ (scale[1] < 0) ^ (scale[2] < 0);
}

static struct plant_quat rotation(const float q[4]) {
    return (struct plant_quat){q[0], q[1], q[2], q[3]};
}

static struct plant_pose pose_at(const struct game_3d_scene *scene, uint32_t i, float phase) {
    const struct game_3d_pose *b = &scene->now[i];
    const struct game_3d_pose *a = scene->previous ? &scene->previous[i] : b;
    float t[3], s[3];
    bool snap = mirrored(a->scale) != mirrored(b->scale);
    for (unsigned j = 0; j < 3; j++) {
        t[j] = game_pose_mix(a->translation[j], b->translation[j], phase);
        s[j] = snap ? b->scale[j] : game_pose_mix(a->scale[j], b->scale[j], phase);
    }
    return (struct plant_pose){
        .translation = v(t[0], t[1], t[2]),
        .rotation = plant_rotation_at(rotation(a->rotation), rotation(b->rotation), phase),
        .scale = v(s[0], s[1], s[2]),
    };
}

static bool project_at(const struct web_report *r, struct plant_pose p, const float at[3], float pixel[3]) {
    struct plant_vec3 local = times(p.scale, v(at[0], at[1], at[2]));
    struct plant_vec3 world = add(plant_rotate(p.rotation, local), p.translation);
    return web_project(r, (float[]){world.x, world.y, world.z}, pixel);
}

static bool place_box(struct web_report *report, struct plant_pose pose, const float limits[2][3], uint32_t rgba) {
    float rect[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};
    float pixel[3];
    for (unsigned i = 0; i < 8; ++i) {
        float corner[3] = {limits[i & 1][0], limits[i >> 1 & 1][1], limits[i >> 2][2]};
        // A solid is absent if any corner is behind the camera.
        if (!project_at(report, pose, corner, pixel))
            return true;
        for (unsigned a = 0; a < 2; ++a) {
            if (pixel[a] < rect[a]) rect[a] = pixel[a];
            if (pixel[a] > rect[2 + a]) rect[2 + a] = pixel[a];
        }
    }
    float centre[3];
    for (unsigned i = 0; i < 3; ++i)
        centre[i] = (limits[0][i] + limits[1][i]) * .5f;
    return !project_at(report, pose, centre, pixel) || web_place(report, rect, pixel[2], rgba);
}

static uint32_t colour(const float *channels, bool lamp) {
    uint32_t rgba = lamp ? 0xff000000 : 0;
    for (unsigned i = 0; i < (lamp ? 3u : 4u); ++i) {
        float value = 255 * channels[i] + (lamp ? 0 : .5f);
        uint32_t byte = !(value > 0) ? 0 : value < 255 ? (uint32_t)value : 255;
        rgba |= byte << (8 * i);
    }
    return rgba;
}

bool web_report_plant(struct web_report *report, const struct game_3d_scene *scene,
                      const struct plant_visual *visual, float phase) {
    struct bounds shapes[PLANT_DISC + 1];
    if (scene->mesh_count < PLANT_DISC + 1)
        return false;
    for (unsigned i = 0; i <= PLANT_DISC; ++i)
        primitive(&scene->meshes[i], &shapes[i]);
    struct record *records = calloc(scene->instance_count, sizeof *records);
    if (!records && scene->instance_count)
        return false;
    for (uint32_t i = 0; i < scene->instance_count; ++i) {
        const struct game_3d_instance *item = &scene->instances[i];
        records[i] = (struct record){
            .index = i,
            .model = item->mesh > PLANT_DISC,
            .mirrored = mirrored(scene->now[item->pose].scale),
        };
        records[i].key = plant_report_key(visual, i, &records[i].owner);
        const float (*bounds)[3] = records[i].model ? item->bounds : shapes[item->mesh].at;
        records[i].cell = game_spatial_key(bounds, &scene->now[item->pose]);
    }
    if (scene->instance_count > 1)
        qsort(records, scene->instance_count, sizeof *records, compare);
    for (uint32_t i = 0; i < scene->instance_count; ++i) {
        const struct game_3d_instance *item = &scene->instances[records[i].index];
        struct plant_pose pose = pose_at(scene, item->pose, phase);
        // Model reports use Placed's default white, regardless of the material.
        const float (*limits)[3] = records[i].model ? item->bounds : shapes[item->mesh].at;
        uint32_t tint = records[i].model ? UINT32_MAX : colour(scene->payloads[item->material].slots, false);
        if (!place_box(report, pose, limits, tint)) {
            free(records);
            return false;
        }
    }
    free(records);
    for (uint32_t i = 0; i < scene->plant->lamp_count; ++i) {
        const struct plant_lamp *l = &scene->plant->lamps[i];
        float p[3];
        if (web_project(report, (float[]){l->at.x, l->at.y, l->at.z}, p)) {
            float rect[] = {p[0] - 1, p[1] - 1, p[0] + 1, p[1] + 1};
            if (!web_place(report, rect, p[2], colour(l->colour, true)))
                return false;
        }
    }
    return true;
}
#endif
