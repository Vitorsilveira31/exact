// game/3d/src/shapes.rs and game/fixtures/plant-life/src/look.rs
#if EXACT_WORLD_PLANT_LIFE
#include "solids.h"
#include "../game-math.h"
#include <assert.h>
#include <stdlib.h>

#pragma STDC FP_CONTRACT OFF

struct vertex {
    float position[3], normal[3];
    uint8_t color[4];
};
static_assert(sizeof(struct vertex) == 28);

struct solid {
    struct vertex *vertices;
    uint32_t *indices;
    uint32_t next, written, count, forward;
};

static bool allocate(struct solid *shape, uint32_t count, uint32_t forward) {
    struct vertex *v = malloc(count * sizeof *v + 2 * forward * sizeof(uint32_t));
    if (!v)
        return false;
    *shape = (struct solid){
        .vertices = v, .indices = (uint32_t *)(v + count), .count = count, .forward = forward,
    };
    return true;
}

static void finish(struct solid *shape, struct game_3d_mesh *mesh) {
    assert(shape->next == shape->count && shape->written == shape->forward);
    *mesh = (struct game_3d_mesh){
        .vertices = shape->vertices, .indices = shape->indices,
        .vertex_count = shape->count, .index_count = 2 * shape->forward, .stride = sizeof(struct vertex),
    };
}

static struct vertex *vertex(struct solid *shape) {
    assert(shape->next < shape->count);
    struct vertex *v = &shape->vertices[shape->next++];
    *v = (struct vertex){.color = {255, 255, 255, 255}};
    return v;
}

static void triangle(struct solid *shape, uint32_t a, uint32_t b, uint32_t c) {
    assert(shape->written + 3 <= shape->forward && a < shape->count && b < shape->count && c < shape->count);
    uint32_t *front = shape->indices + shape->written;
    uint32_t *back = front + shape->forward;
    front[0] = back[0] = a;
    front[1] = back[2] = b;
    front[2] = back[1] = c;
    shape->written += 3;
}

static bool cube(struct game_3d_mesh *mesh) {
    struct solid shape;
    if (!allocate(&shape, 24, 36))
        return false;
    static const float corners[][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
    for (unsigned axis = 0; axis < 3; ++axis) {
        for (unsigned back = 0; back < 2; ++back) {
            unsigned u = (axis + 1 + back) % 3, v = (axis + 2 - back) % 3;
            float sign = back ? -1 : 1;
            uint32_t first = shape.next;
            for (unsigned i = 0; i < 4; ++i) {
                struct vertex *point = vertex(&shape);
                point->position[axis] = 0.5f * sign;
                point->position[u] = corners[i][0];
                point->position[v] = corners[i][1];
                for (unsigned k = 0; k < 3; ++k)
                    point->normal[k] = (float)(axis == k) * sign;
            }
            triangle(&shape, first, first + 1, first + 2);
            triangle(&shape, first, first + 2, first + 3);
        }
    }
    finish(&shape, mesh);
    return true;
}

struct angle { float sine, cosine; };

// Keep the poles and seam exact, including when the denominator is odd.
static struct angle turn(uint32_t n, uint32_t d) {
    static const struct angle cardinal[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    if (2 * n % d == 0)
        return cardinal[2 * n / d % 4];
    struct angle a;
    game_sin_cos(0x1.921fb6p1f * (float)n / (float)d, &a.sine, &a.cosine);
    return a;
}

static struct angle around(uint32_t segment, uint32_t count) {
    return turn(2 * (segment % count), count);
}

static void ring(struct solid *shape, uint32_t segments, float radius, struct angle angle, float lift) {
    for (uint32_t i = 0; i <= segments; ++i) {
        struct angle azimuth = around(i, segments);
        struct vertex *v = vertex(shape);
        v->normal[0] = angle.sine * azimuth.cosine;
        v->normal[1] = angle.cosine;
        v->normal[2] = angle.sine * azimuth.sine;
        v->position[0] = v->normal[0] * radius + 0.0f;
        v->position[1] = v->normal[1] * radius + lift;
        v->position[2] = v->normal[2] * radius + 0.0f;
    }
}

static void join_rings(struct solid *shape, uint32_t segments, uint32_t rings, bool poles) {
    uint32_t row = segments + 1;
    for (uint32_t r = 0; r + 1 < rings; ++r) {
        for (uint32_t i = 0; i < segments; ++i) {
            uint32_t a = r * row + i, b = a + row;
            if (!poles || r > 0)
                triangle(shape, a, a + 1, b + 1);
            if (!poles || r + 2 < rings)
                triangle(shape, a, b + 1, b);
        }
    }
}

static bool sphere(struct game_3d_mesh *mesh, float radius, uint32_t segments) {
    uint32_t intervals = segments / 2;
    struct solid shape;
    if (!allocate(&shape, (intervals + 1) * (segments + 1), 6 * (intervals - 1) * segments))
        return false;
    for (uint32_t r = 0; r <= intervals; ++r)
        ring(&shape, segments, radius, turn(r, intervals), 0);
    join_rings(&shape, segments, intervals + 1, true);
    finish(&shape, mesh);
    return true;
}

static bool sprout(struct game_3d_mesh *mesh, uint32_t stage) {
    enum { segments = 8, quarter = segments / 4, rings = 2 * (quarter + 1) };
    float radius = 0.05f + 0.03f * stage, half = 0.03f + 0.1f * stage;
    struct solid shape;
    if (!allocate(&shape, rings * (segments + 1), 6 * (rings - 2) * segments))
        return false;
    for (uint32_t r = 0; r <= quarter; ++r)
        ring(&shape, segments, radius, turn(r, 2 * quarter), half);
    for (uint32_t r = quarter; r <= 2 * quarter; ++r)
        ring(&shape, segments, radius, turn(r, 2 * quarter), -half);
    join_rings(&shape, segments, rings, true);
    for (uint32_t i = 0; i < shape.count; ++i)
        shape.vertices[i].position[1] += radius + half;
    finish(&shape, mesh);
    return true;
}

static bool cylinder(struct game_3d_mesh *mesh, float radius, float half, uint32_t segments) {
    struct solid shape;
    if (!allocate(&shape, 2 * (segments + 1) + 2 * (segments + 2), 12 * segments))
        return false;
    ring(&shape, segments, radius, (struct angle){1, 0}, half);
    ring(&shape, segments, radius, (struct angle){1, 0}, -half);
    join_rings(&shape, segments, 2, false);
    for (unsigned bottom = 0; bottom < 2; ++bottom) {
        uint32_t centre = shape.next;
        float sign = bottom ? -1 : 1;
        for (uint32_t i = 0; i <= segments + 1; ++i) {
            struct vertex *v = vertex(&shape);
            v->position[1] = half * sign;
            v->normal[0] = v->normal[2] = 0.0f * sign;
            v->normal[1] = sign;
            if (i) {
                struct angle a = around(i - 1, segments);
                v->position[0] = radius * a.cosine;
                v->position[2] = radius * a.sine;
            }
        }
        for (uint32_t i = 0; i < segments; ++i) {
            uint32_t a = centre + 1 + i;
            triangle(&shape, centre, bottom ? a : a + 1, bottom ? a + 1 : a);
        }
    }
    finish(&shape, mesh);
    return true;
}

void plant_solids_drop(struct game_3d_mesh meshes[PLANT_DISC + 1]) {
    for (unsigned i = 0; i <= PLANT_DISC; ++i) {
        free((void *)meshes[i].vertices);
        meshes[i] = (struct game_3d_mesh){};
    }
}

bool plant_solids(struct game_3d_mesh meshes[PLANT_DISC + 1]) {
    if (!cube(&meshes[PLANT_CUBE]) || !sphere(&meshes[PLANT_BALL], 0.5f, 14))
        return false;
    for (uint32_t stage = 0; stage < PLANT_FRUIT_BALL - PLANT_SPROUT; ++stage)
        if (!sprout(&meshes[PLANT_SPROUT + stage], stage))
            return false;
    return sphere(&meshes[PLANT_FRUIT_BALL], 0.2f, 10)
           && cylinder(&meshes[PLANT_DISC], 0.5f, 0.5f, 18);
}
#endif
