// game/render-core/src/{spatial,phases}.rs and spatial/{cell,geometry}.rs
#if EXACT_WORLD_PLANT_LIFE
#include "solids.h"
#include "../game-math.h"
#include "../plant-life/draw.h"
#include <float.h>
#include <stdlib.h>
#include <string.h>

enum { CHUNK = 512, CELL = 16 };
#define OVERFLOW (1u << 31)

static float max_abs(float a, float b) {
    return __builtin_fabsf(a) > __builtin_fabsf(b) ? __builtin_fabsf(a) : __builtin_fabsf(b);
}

static uint32_t spread(uint32_t v) {
    v = (v | v << 16) & 0x030000ff;
    v = (v | v << 8) & 0x0300f00f;
    v = (v | v << 4) & 0x030c30c3;
    return (v | v << 2) & 0x09249249;
}

static uint32_t morton(const float cell[3], float radius) {
    if (radius > CELL * .5f
        || !(cell[0] >= -1024 && cell[0] < 1024 && cell[1] >= -256 && cell[1] < 256 && cell[2] >= -1024
             && cell[2] < 1024))
        return OVERFLOW;
    uint32_t x = (int32_t)cell[0] + 1024, y = (int32_t)cell[1] + 256, z = (int32_t)cell[2] + 1024;
    return spread(x & 511) | spread(z & 511) << 1 | spread(y) << 2 | (x & 512) << 18 | (z & 512) << 19
           | (x & 1024) << 19 | (z & 1024) << 20;
}

static float radius(const float b[2][3], const float pivot[3], const float scale[3]) {
    float sum = 0;
    for (int a = 0; a < 3; a++) {
        float r = max_abs(b[0][a] - pivot[a], b[1][a] - pivot[a]) * scale[a];
        sum += r * r;
    }
    return game_sqrt(sum);
}

static bool fixed(const struct game_3d_pose *p, int axis) {
    return p->rotation[(axis + 1) % 3] == 0 && p->rotation[(axis + 2) % 3] == 0;
}

static uint32_t cell_at(const float b[2][3], const struct game_3d_pose *now, float pivot[3]) {
    float cells[3];
    // An offset on a common rotation axis remains fixed during interpolation.
    for (int a = 0; a < 3; a++) {
        int j = (a + 1) % 3, k = (a + 2) % 3;
        if (b[0][j] == -b[1][j] && b[0][k] == -b[1][k] && fixed(now, a))
            pivot[a] = b[0][a] * .5f + b[1][a] * .5f;
        cells[a] = __builtin_floorf((now->translation[a] + pivot[a] * now->scale[a]) / CELL);
    }
    return morton(cells, radius(b, pivot, now->scale));
}

uint32_t game_spatial_key(const float b[2][3], const struct game_3d_pose *now) {
    float pivot[3] = {};
    return cell_at(b, now, pivot);
}

static void place(struct solid_row *row, const float b[2][3], const struct game_3d_pose *old,
                  const struct game_3d_pose *now) {
    float pivot[3] = {}, magnitude = 0;
    row->cell = cell_at(b, now, pivot);
    for (int a = 0; a < 3; a++)
        if (!fixed(old, a))
            pivot[a] = 0;
    float r = max_abs(radius(b, pivot, now->scale), radius(b, pivot, old->scale));
    float (*limits)[3] = row->world.limit;
    for (int a = 0; a < 3; a++) {
        // Cover both endpoints and the reflected-scale snap.
        float start = old->translation[a] + pivot[a] * old->scale[a];
        float snap = old->translation[a] + pivot[a] * now->scale[a];
        float end = now->translation[a] + pivot[a] * now->scale[a];
        float lo = start < snap ? start : snap, hi = start > snap ? start : snap;
        lo = end < lo ? end : lo;
        hi = end > hi ? end : hi;
        if (row->cell != OVERFLOW) {
            lo = __builtin_floorf(lo / CELL) * CELL;
            hi = (__builtin_floorf(hi / CELL) + 1) * CELL;
        }
        magnitude = max_abs(magnitude, max_abs(lo, hi));
        magnitude = max_abs(magnitude, max_abs(old->translation[a], now->translation[a]));
        limits[0][a] = lo;
        limits[1][a] = hi;
    }
    float pad = r * 1.0001f + .0001f + magnitude * .000002f;
    for (int a = 0; a < 3; a++) {
        limits[0][a] -= pad;
        limits[1][a] += pad;
    }
}

static bool outside(const float matrix[16], const struct solid_bounds *b) {
    for (uint32_t n = 0; n < 6; n++) {
        double best = 0, magnitude = 0;
        bool flushable = false;
        for (uint32_t c = 0; c < 4; c++) {
            float v = matrix[4 * c + n / 2], w = n == 5 ? 0 : matrix[4 * c + 3];
            if ((v && __builtin_fabsf(v) < FLT_MIN) || (w && __builtin_fabsf(w) < FLT_MIN))
                flushable = true;
            double inward = (double)w + (n == 1 || n == 3 || n == 4 ? -v : v);
            float lo = c == 3 ? 1 : b->limit[0][c], hi = c == 3 ? 1 : b->limit[1][c];
            best += inward * (inward >= 0 ? hi : lo);
            magnitude += ((double)__builtin_fabsf(v) + __builtin_fabsf(w)) * max_abs(lo, hi);
        }
        // Allow for rounding of both four-term clip dots before cancellation.
        if (!flushable && magnitude < FLT_MAX && best < -8 * (FLT_EPSILON * magnitude + FLT_MIN))
            return true;
    }
    return false;
}

float game_pose_mix(float a, float b, float phase) {
    if (phase == 1 || phase == 0)
        return phase == 1 ? b : a;
    if (max_abs(a, b) >= 1e38f)
        return (a * .5f + (b * .5f - a * .5f) * phase) * 2;
    return a + (b - a) * phase;
}

uint32_t game_depth_key(const float m[16], const float a[3], const float b[3], float phase) {
    float p[3];
    for (unsigned i = 0; i < 3; ++i)
        p[i] = game_pose_mix(a[i], b[i], phase);
    float w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
    float d = w > 0 ? (m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]) / w : -FLT_MAX;
    uint32_t bits;
    memcpy(&bits, &d, sizeof bits);
    return bits ^ (bits >> 31 ? UINT32_MAX : OVERFLOW);
}

static int compare_row(const void *a, const void *b) {
    const struct solid_row *left = a, *right = b;
    if (left->depth != right->depth)
        return left->depth < right->depth ? -1 : 1;
    if (left->model != right->model)
        return left->model ? -1 : 1;
    const struct game_3d_instance *x = left->instance, *y = right->instance;
#define ORDER(field)                                                                                         \
    if (x->field != y->field)                                                                                \
    return x->field < y->field ? -1 : 1
    ORDER(mesh);
    ORDER(first);
    ORDER(count);
    ORDER(base_vertex);
    ORDER(flags);
    ORDER(cull);
#undef ORDER
    if (!left->depth && left->cell != right->cell)
        return left->cell < right->cell ? -1 : 1;
    return (left->original > right->original) - (left->original < right->original);
}

void game_solids_order(struct solid_frame *f) {
    const struct game_3d_scene *scene = f->scene;
    struct solid_row *rows = f->held->rows;
    f->opaque = scene->instance_count;
    for (uint32_t i = 0; i < scene->instance_count; i++) {
        const struct game_3d_instance *item = rows[i].instance;
        const struct game_3d_pose *now = &scene->now[item->pose];
        const struct game_3d_pose *old = scene->previous ? &scene->previous[item->pose] : now;
        const float (*b)[3] = rows[i].model ? item->bounds : f->held->geometry[item->mesh].bounds.limit;
        place(&rows[i], b, old, now);
        if ((item->flags & 3) == 2) {
            rows[i].depth =
                game_depth_key(scene->view_projection, old->translation, now->translation, f->phase);
            --f->opaque;
        }
    }
    qsort(rows, scene->instance_count, sizeof *rows, compare_row);
    for (uint32_t first = 0, end; first < scene->instance_count; first = end) {
        struct solid_bounds bounds = rows[first].world;
        end = first + 1;
        while (end < scene->instance_count && end % CHUNK
               && rows[end].instance->mesh == rows[first].instance->mesh
               && rows[end].instance->first == rows[first].instance->first
               && (rows[end].cell >> 31) == (rows[first].cell >> 31)) {
            for (int a = 0; a < 3; ++a) {
                float lo = rows[end].world.limit[0][a], hi = rows[end].world.limit[1][a];
                if (lo < bounds.limit[0][a])
                    bounds.limit[0][a] = lo;
                if (hi > bounds.limit[1][a])
                    bounds.limit[1][a] = hi;
            }
            end++;
        }
        uint8_t passes = outside(scene->view_projection, &bounds) ? 0 : 4;
        if (scene->plant->sky.shadows)
            for (unsigned k = 0; k < 2; k++)
                if (!outside(f->cascades[k], &bounds))
                    passes |= 1u << k;
        for (uint32_t i = first; i < end; ++i)
            rows[i].passes = passes;
    }
}
#endif
