// game/3d/src/cascade.rs, Plant Life's two standard directional shadow maps.
#if EXACT_WORLD_PLANT_LIFE
#include "cascade.h"
#include "render-3d.h"
#include "../plant-life/draw.h"

typedef struct plant_vec3 vec3;
enum { MAP_SIZE = 2048, DISTANCE = 40, GUARD_TEXELS = 5 };

static vec3 add(vec3 a, vec3 b) {
    return (vec3){a.x + b.x, a.y + b.y, a.z + b.z};
}

static vec3 scale(vec3 a, float m) {
    return (vec3){a.x * m, a.y * m, a.z * m};
}

static float dot(vec3 a, vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static vec3 cross(vec3 a, vec3 b) {
    return (vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static vec3 normalize(vec3 v) {
    float len = game_sqrt(dot(v, v));
    if (!(len > 0) || !__builtin_isfinite(len)) return (vec3){};
    return (vec3){v.x / len, v.y / len, v.z / len};
}

static vec3 rotate(struct plant_quat rotation, vec3 v) {
    vec3 q = {rotation.x, rotation.y, rotation.z};
    vec3 t = scale(cross(q, v), 2);
    return add(add(v, scale(t, rotation.w)), cross(q, t));
}

bool game_cascade_splits(float near_plane, float ends[4]) {
    if (!(near_plane > 0 && near_plane < DISTANCE)) return false;
    // With two cascades the only interior logarithmic split is the square root.
    ends[0] = 0.7f * near_plane + 0.3f * near_plane;
    ends[1] = 0.7f * near_plane * game_sqrt(DISTANCE / near_plane)
            + 0.3f * (near_plane + (DISTANCE - near_plane) * 0.5f);
    ends[2] = ends[3] = DISTANCE;
    return true;
}

static void matrix_row(float *row, vec3 axis, float offset, float span) {
    vec3 scaled = scale(axis, 1 / span);
    row[0] = scaled.x;
    row[4] = scaled.y;
    row[8] = scaled.z;
    row[12] = -offset / span;
}

static float snap(float value, float texel) {
    return game_round(value / texel) * texel;
}

bool game_cascades(const struct game_3d_scene *scene, float aspect, float matrices[2][16]) {
    if (!scene->plant || !scene->plant->sky.shadows || !(aspect > 0) || !__builtin_isfinite(aspect))
        return false;
    const struct plant_camera *camera = &scene->plant->camera;
    float ends[4];
    if (!game_cascade_splits(camera->framing.near_plane, ends)) return false;
    float dy = plant_camera_tangent(camera->framing.lens_angle);
    float dx = dy * aspect;
    const float *sun = scene->plant->sky.sun_direction;
    vec3 toward = normalize((vec3){-sun[0], -sun[1], -sun[2]});
    if (dot(toward, toward) == 0) return false;
    vec3 up = __builtin_fabsf(toward.y) < 0.99f ? (vec3){0, 1, 0} : (vec3){1, 0, 0};
    vec3 x = normalize(cross(up, toward)), y = cross(toward, x);
    struct plant_quat q = camera->pose.rotation;
    vec3 right = rotate(q, (vec3){1, 0, 0});
    vec3 upward = rotate(q, (vec3){0, 1, 0});
    vec3 back = rotate(q, (vec3){0, 0, 1});
    for (unsigned i = 0; i < 2; i++) {
        vec3 corners[8], centre = {};
        for (unsigned j = 0; j < 8; j++) {
            float depth = ends[i + j / 4];
            corners[j] = (vec3){(j & 2 ? dx : -dx) * depth, (j & 1 ? dy : -dy) * depth, -depth};
            centre = add(centre, corners[j]);
        }
        centre = scale(centre, 0.125f);
        float radius = 0;
        for (unsigned j = 0; j < 8; j++) {
            vec3 delta = add(corners[j], scale(centre, -1));
            float distance = game_sqrt(dot(delta, delta));
            if (distance > radius) radius = distance;
        }
        const float pad = 1 / (1 - 2.f * GUARD_TEXELS / MAP_SIZE);
        radius = __builtin_ceilf(radius * pad * 16) / 16;
        vec3 world = add(camera->pose.translation, scale(right, centre.x));
        world = add(add(world, scale(upward, centre.y)), scale(back, centre.z));
        float texel = 2 * radius / MAP_SIZE;
        float low = snap(dot(toward, world) - radius, texel);
        float high = dot(toward, world) + radius + DISTANCE;
        float *m = matrices[i];
        matrix_row(m, x, snap(dot(x, world), texel), radius);
        matrix_row(m + 1, y, snap(dot(y, world), texel), radius);
        matrix_row(m + 2, toward, low, high - low);
        m[3] = m[7] = m[11] = 0;
        m[15] = 1;
    }
    return true;
}
#endif
