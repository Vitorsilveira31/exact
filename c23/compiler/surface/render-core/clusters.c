// game/3d/src/{clusters,lamps}.rs. Plant Life uses a centred perspective lens
// and point lights with identity rotations.
#if EXACT_WORLD_PLANT_LIFE
#include "clusters.h"
#include "cascade.h"
#include "render-3d.h"
#include "../plant-life/draw.h"
#include <float.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

typedef struct plant_vec3 vec3;
enum { X = 16, Y = 9, Z = 24, MAX_LIGHTS = 256, PER_CELL = 15 };
struct projection {
    vec3 eye;
    struct plant_quat inverse;
    float span[2], ends[Z + 1];
};

struct local_light {
    const struct plant_lamp *lamp;
    vec3 centre;
    float distance_squared;
    uint8_t from[3], to[3];
};

static uint32_t bits(float f) {
    return (union {float value; uint32_t word;}){.value = f}.word;
}

static vec3 cross(vec3 a, vec3 b) {
    return (vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static vec3 rotate(struct plant_quat rotation, vec3 v) {
    vec3 q = {rotation.x, rotation.y, rotation.z};
    vec3 t = cross(q, v);
    t = (vec3){2 * t.x, 2 * t.y, 2 * t.z};
    vec3 u = cross(q, t);
    return (vec3){v.x + t.x * rotation.w + u.x,
                  v.y + t.y * rotation.w + u.y,
                  v.z + t.z * rotation.w + u.z};
}

static bool project(const struct plant_context *ctx, float aspect, struct projection *p, uint32_t *grid) {
    struct plant_quat q = ctx->camera.pose.rotation;
    p->eye = ctx->camera.pose.translation;
    p->inverse = (struct plant_quat){-q.x, -q.y, -q.z, q.w};
    p->span[1] = plant_camera_tangent(ctx->camera.framing.lens_angle);
    p->span[0] = p->span[1] * aspect;
    float near = ctx->camera.framing.near_plane;
    if (!(near > 0 && p->span[0] > 0 && p->span[1] > 0)
        || !__builtin_isfinite(p->span[0]) || !__builtin_isfinite(p->span[1]))
        return false;
    float far = near > 500 ? near * 2 : 1000;
    float ratio = far / near;
    if (!__builtin_isfinite(ratio))
        return false;
    vec3 fwd = rotate(q, (vec3){-0.f, -0.f, -1.f});
    grid[0] = bits(p->eye.x);
    grid[1] = bits(p->eye.y);
    grid[2] = bits(p->eye.z);
    grid[3] = bits(near);
    grid[4] = bits(fwd.x);
    grid[5] = bits(fwd.y);
    grid[6] = bits(fwd.z);
    // The producer always registers two cascades, even when the sun is off.
    float splits[4];
    if (!game_cascade_splits(near, splits))
        return false;
    for (unsigned i = 0; i < 4; ++i)
        grid[12 + i] = bits(splits[i]);
    p->ends[0] = near;
    for (unsigned i = 1; i <= Z; ++i) {
        p->ends[i] = near * game_pow_ratio(ratio, (float)i / Z);
        grid[15 + i] = bits(p->ends[i]);
    }
    return true;
}

static unsigned slice(const struct projection *p, float depth) {
    unsigned z = 0;
    while (z + 1 < Z && p->ends[z + 1] <= depth)
        ++z;
    return z;
}

static bool bounds(const struct projection *p, struct local_light *light) {
    vec3 v = light->centre;
    float r = light->lamp->radius, d = -v.z;
    if (d + r < p->ends[0])
        return false;
    light->from[2] = slice(p, d - r);
    light->to[2] = slice(p, d + r) + 1;
    float front = d - r < p->ends[0] ? p->ends[0] : d - r;
    for (unsigned a = 0; a < 2; ++a) {
        float n = a ? Y : X, c = a ? v.y : v.x, sign = a ? -1 : 1;
        float low = FLT_MAX, high = -FLT_MAX;
        for (int side = -1; side <= 1; side += 2) {
            // A sphere can miss a side plane even when its box intersects it.
            float slope = side * p->span[a];
            float out = (c - slope * d) * side;
            if (out > 0 && out * out > r * r * (1 + slope * slope))
                return false;
            float edge = c + side * r;
            for (unsigned i = 0; i < 2; ++i) {
                float depth = i ? d + r : front;
                float cell = (edge / (depth * p->span[a]) * sign * .5f + .5f) * n;
                if (cell < low) low = cell;
                if (cell > high) high = cell;
            }
        }
        if (high < 0 || low > n)
            return false;
        light->from[a] = low < 0 ? 0 : low >= n ? n - 1 : (unsigned)low;
        light->to[a] = high >= n ? n : (unsigned)high + 1;
    }
    return true;
}

static bool valid(float v) {
    return __builtin_isfinite(v) && v >= 0;
}

static bool collect(const struct plant_context *ctx, const struct projection *p,
                    struct local_light *lights, unsigned *count) {
    uint32_t active = 0;
    for (uint32_t i = 0; i < ctx->lamp_count; ++i) {
        const struct plant_lamp *l = &ctx->lamps[i];
        if (!valid(l->radius) || !valid(l->strength)
            || !valid(l->colour[0]) || !valid(l->colour[1]) || !valid(l->colour[2]))
            return false;
        active += l->radius > 0;
    }
    *count = 0;
    for (uint32_t i = 0; i < ctx->lamp_count; ++i) {
        const struct plant_lamp *l = &ctx->lamps[i];
        if (l->radius == 0)
            continue;
        vec3 v = {l->at.x - p->eye.x, l->at.y - p->eye.y, l->at.z - p->eye.z};
        struct local_light light = {.lamp = l, .centre = rotate(p->inverse, v)};
        bool visible = bounds(p, &light);
        // A clipped light keeps its GPU index unless we have to select the nearest 256.
        unsigned at = *count;
        if (active > MAX_LIGHTS) {
            if (!visible)
                continue;
            light.distance_squared = v.x * v.x + v.y * v.y + v.z * v.z;
            while (at && light.distance_squared < lights[at - 1].distance_squared) {
                if (at < MAX_LIGHTS)
                    lights[at] = lights[at - 1];
                --at;
            }
        } else if (!visible) {
            light.to[2] = 0;
        }
        if (at < MAX_LIGHTS) {
            lights[at] = light;
            if (*count < MAX_LIGHTS)
                ++*count;
        }
    }
    return true;
}

static float edge(unsigned i, float n, float span, float depth) {
    return ((float)i / n * 2 - 1) * span * depth;
}

static float distance_to(float c, float lo, float hi) {
    return c - (c < lo ? lo : c > hi ? hi : c);
}

static float score(const struct projection *p, const struct local_light *light, unsigned x, unsigned y, unsigned z) {
    const struct plant_lamp *l = light->lamp;
    vec3 c = light->centre;
    float depth = -c.z;
    if (depth < p->ends[z])
        depth = p->ends[z];
    if (z + 1 < Z && depth > p->ends[z + 1])
        depth = p->ends[z + 1];
    float dz = -depth - c.z;
    float dx = distance_to(c.x, edge(x, X, p->span[0], depth), edge(x + 1, X, p->span[0], depth));
    float dy = distance_to(c.y, edge(y + 1, Y, -p->span[1], depth), edge(y, Y, -p->span[1], depth));
    float d2 = dz * dz + dx * dx + dy * dy;
    float ratio = d2 / (l->radius * l->radius);
    float window = 1 - ratio * ratio;
    if (!(window > 0))
        window = 0;
    float colour = l->colour[0] > l->colour[1] ? l->colour[0] : l->colour[1];
    if (colour < l->colour[2])
        colour = l->colour[2];
    return colour * l->strength * window * window / (d2 < 0.0001f ? 0.0001f : d2);
}

static void strongest(const struct projection *p, const struct local_light *lights,
                      unsigned x, unsigned y, unsigned z, uint8_t *indices, unsigned n) {
    // Candidates arrive in index order. Equal scores retain the lower index.
    float best[PER_CELL];
    for (unsigned i = 0; i < n; ++i) {
        uint8_t index = indices[i];
        float value = score(p, &lights[index], x, y, z);
        unsigned j = i < PER_CELL ? i : PER_CELL;
        while (j && best[j - 1] < value) {
            if (j < PER_CELL) {
                best[j] = best[j - 1];
                indices[j] = indices[j - 1];
            }
            --j;
        }
        if (j < PER_CELL) {
            best[j] = value;
            indices[j] = index;
        }
    }
}

bool game_clusters(const struct game_3d_scene *scene, float aspect, uint32_t *grid, float *lamps) {
    if (!scene || !scene->plant || !grid || !lamps || (scene->plant->lamp_count && !scene->plant->lamps))
        return false;
    struct projection p;
    if (!project(scene->plant, aspect, &p, grid))
        return false;
    struct local_light lights[MAX_LIGHTS];
    unsigned count;
    if (!collect(scene->plant, &p, lights, &count))
        return false;
    // Intersecting the three axis masks materializes the same box membership
    // as a 256-bit set per cell, with less temporary storage for a fresh frame.
    uint64_t masks[X + Y + Z][MAX_LIGHTS / 64] = {};
    const unsigned start[] = {0, X, X + Y};
    for (unsigned i = 0; i < count; ++i) {
        const struct local_light *light = &lights[i];
        const struct plant_lamp *l = light->lamp;
        float *data = lamps + 16 * i;
        data[0] = l->at.x;
        data[1] = l->at.y;
        data[2] = l->at.z;
        data[3] = l->radius;
        data[4] = l->colour[0];
        data[5] = l->colour[1];
        data[6] = l->colour[2];
        data[7] = l->strength;
        data[10] = data[11] = data[12] = -1;
        for (unsigned a = 0; a < 3; ++a)
            for (unsigned j = light->from[a]; j < light->to[a]; ++j)
                masks[start[a] + j][i / 64] |= UINT64_C(1) << (i % 64);
    }
    if (!count)
        return true;
    unsigned words = (count + 63) / 64;
    for (unsigned z = 0; z < Z; ++z) {
        for (unsigned y = 0; y < Y; ++y) {
            for (unsigned x = 0; x < X; ++x) {
                uint8_t indices[MAX_LIGHTS];
                unsigned n = 0;
                for (unsigned w = 0; w < words; ++w) {
                    uint64_t members = masks[x][w] & masks[X + y][w] & masks[X + Y + z][w];
                    while (members) {
                        indices[n++] = w * 64 + __builtin_ctzll(members);
                        members &= members - 1;
                    }
                }
                if (!n)
                    continue;
                if (n > PER_CELL) {
                    strongest(&p, lights, x, y, z, indices, n);
                    n = PER_CELL;
                }
                uint8_t *cell = (uint8_t *)grid + 160 + 16 * ((z * Y + y) * X + x);
                cell[0] = n;
                for (unsigned i = 0; i < n; ++i)
                    cell[1 + i] = indices[i];
            }
        }
    }
    return true;
}
#endif
