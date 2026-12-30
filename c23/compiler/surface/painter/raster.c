// gpu/painter/src/{path,stroke,raster}.rs. Overlay paths use the identity transform.
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "raster.h"
#include "../game-math.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

struct point { float x, y; };
struct path { struct point *v; size_t n, cap; };
struct edge {
    struct point a, b;
    int direction;
    size_t order;
};
struct edges { struct edge *v; size_t n, cap; };

static void *reserve(void *data, size_t *cap, size_t need, size_t size) {
    if (need <= *cap)
        return data;
    if (need > SIZE_MAX / 2 / size)
        return nullptr;
    size_t n = need < 16 ? 32 : need * 2;
    void *grown = realloc(data, n * size);
    if (grown)
        *cap = n;
    return grown;
}

static struct point add(struct point a, struct point b) {
    return (struct point){a.x + b.x, a.y + b.y};
}

static struct point sub(struct point a, struct point b) {
    return (struct point){a.x - b.x, a.y - b.y};
}

static struct point scale(struct point v, float k) {
    return (struct point){v.x * k, v.y * k};
}

static struct point normal(struct point v) {
    return (struct point){-v.y, v.x};
}

static float dot(struct point a, struct point b) {
    return a.x * b.x + a.y * b.y;
}

static float cross(struct point a, struct point b) {
    return a.x * b.y - a.y * b.x;
}

static struct point unit(struct point v) {
    return scale(v, 1.0f / game_sqrt(dot(v, v)));
}

static bool same(struct point a, struct point b) {
    return a.x == b.x && a.y == b.y;
}

static bool append(struct path *p, struct point q) {
    if (!isfinite(q.x) || !isfinite(q.y))
        return false;
    if (p->n && same(q, p->v[p->n - 1]))
        return true;
    struct point *v = reserve(p->v, &p->cap, p->n + 1, sizeof *v);
    if (!v)
        return false;
    p->v = v;
    v[p->n++] = q;
    return true;
}

static bool arc(struct path *p, struct point center, struct point a, struct point b, unsigned depth) {
    struct point mid = scale(add(a, b), 0.5f);
    float k = fmaxf(fabsf(mid.x), fabsf(mid.y));
    struct point bisector = normal(a);
    if (k != 0) {
        struct point dir = {mid.x / k, mid.y / k};
        bisector = scale(dir, game_sqrt(dot(a, a) / dot(dir, dir)));
    }
    struct point error = sub(bisector, mid);
    // The squared Frobenius norm of the identity transform is two.
    if (dot(error, error) * 2 > 0.015625f * 0.015625f && depth < 16)
        return arc(p, center, a, bisector, depth + 1) && arc(p, center, bisector, b, depth + 1);
    return append(p, add(center, b));
}

static bool contour(struct path *p, struct paint_shape s) {
    float x = s.x, y = s.y, r = s.radius, w = s.width, h = s.height;
    if (s.kind == PAINT_DIAMOND) {
        float half = s.width > 0 ? s.width * 0.5f : r * 0.78f;
        return append(p, (struct point){x, y - r}) && append(p, (struct point){x + half, y})
               && append(p, (struct point){x, y + r}) && append(p, (struct point){x - half, y});
    }
    if (s.kind == PAINT_RECT)
        return append(p, (struct point){x, y}) && append(p, (struct point){x + w, y})
               && append(p, (struct point){x + w, y + h}) && append(p, (struct point){x, y + h});
    if (s.kind == PAINT_CIRCLE) {
        x -= r;
        y -= r;
        w = h = r * 2;
    }
    if (!isfinite(r) || r < 0)
        return false;
    if (r > 0)
        r *= fminf(1, fminf(fabsf(w) / (r + r), fabsf(h) / (r + r)));
    float rx = copysignf(r, w), ry = copysignf(r, h);
    struct point centers[] = {{x + w - rx, y + ry}, {x + w - rx, y + h - ry},
                              {x + rx, y + h - ry}, {x + rx, y + ry}};
    struct point radius[] = {{0, -ry}, {rx, 0}, {0, ry}, {-rx, 0}, {0, -ry}};
    if (!append(p, (struct point){x + rx, y}))
        return false;
    for (unsigned i = 0; i < 4; i++) {
        if (!append(p, add(centers[i], radius[i])))
            return false;
        if (r && !arc(p, centers[i], radius[i], radius[i + 1], 0))
            return false;
    }
    return true;
}

// Stroke patches all wind in the same direction. Their union covers each pixel once,
// including where the grid lines cross.
static bool polygon(struct edges *out, const struct point *v, size_t n, bool stroke) {
    if (n < 3)
        return true;
    float area = 0;
    if (stroke)
        for (size_t i = 1; i < n; i++)
            area += cross(sub(v[i - 1], v[0]), sub(v[i], v[0]));
    struct edge *edges = reserve(out->v, &out->cap, out->n + n, sizeof *edges);
    if (!edges)
        return false;
    out->v = edges;
    for (size_t i = 0; i < n; i++) {
        size_t j = (i + 1) % n;
        struct point a = v[area < 0 ? n - 1 - i : i], b = v[area < 0 ? n - 1 - j : j];
        if (!isfinite(a.x) || !isfinite(a.y))
            return false;
        if (a.y == b.y)
            continue;
        edges[out->n] = a.y < b.y ? (struct edge){a, b, 1, out->n}
                                  : (struct edge){b, a, -1, out->n};
        out->n++;
    }
    return true;
}

static bool round_patch(struct edges *out, struct path *patch, struct point o, struct point a,
                        struct point b, const struct point *tip) {
    patch->n = 0;
    if (!append(patch, o) || !append(patch, add(o, a)))
        return false;
    if (tip && !arc(patch, o, a, *tip, 0))
        return false;
    return arc(patch, o, tip ? *tip : a, b, 0) && polygon(out, patch->v, patch->n, true);
}

static bool stroke_path(struct edges *out, struct path *patch, const struct path *p, float half, bool closed) {
    size_t n = p->n;
    if (closed && n && same(p->v[0], p->v[n - 1]))
        n--;
    if (n < 2)
        return true;
    size_t segments = closed ? n : n - 1;
    for (size_t i = 0; i < segments; i++) {
        struct point a = p->v[i], b = p->v[(i + 1) % n];
        struct point dir = unit(sub(b, a)), v = scale(normal(dir), half);
        struct point quad[] = {add(a, v), add(b, v), sub(b, v), sub(a, v)};
        if (!polygon(out, quad, 4, true))
            return false;
        if (!closed) {
            struct point start = scale(dir, -half), end = scale(dir, half);
            if (!i && !round_patch(out, patch, a, v, scale(v, -1), &start))
                return false;
            if (i + 1 == segments && !round_patch(out, patch, b, v, scale(v, -1), &end))
                return false;
        }
    }
    for (size_t i = closed ? 0 : 1; i < segments; i++) {
        struct point o = p->v[i];
        struct point before = unit(sub(o, p->v[(i + n - 1) % n]));
        struct point after = unit(sub(p->v[(i + 1) % n], o));
        float turn = cross(before, after);
        if (!turn && dot(before, after) > 0)
            continue;
        float side = turn > 0 ? -half : half;
        struct point a = scale(normal(before), side), b = scale(normal(after), side);
        struct point sum = add(a, b), tip = scale(before, half);
        if (!round_patch(out, patch, o, a, b, dot(sum, sum) > 0 ? nullptr : &tip))
            return false;
    }
    return true;
}

struct crossing { float x; size_t index; };
struct cell { float delta, partial; };
struct scan {
    struct game_painter *p;
    struct paint_color color;
    struct edge *local, *row;
    struct crossing *sweep;
    float *cuts;
    size_t count, cap;
    struct cell *cells;
    uint8_t *bytes;
};

static int order(float a, float b) {
    if (a == b)
        return !!signbit(b) - !!signbit(a);
    return a < b ? -1 : 1;
}

static int by_start(const void *left, const void *right) {
    const struct edge *a = left, *b = right;
    int cmp = order(a->a.y, b->a.y);
    return cmp ? cmp : (a->order > b->order) - (a->order < b->order);
}

static int by_x(const void *left, const void *right) {
    const struct crossing *a = left, *b = right;
    int cmp = order(a->x, b->x);
    return cmp ? cmp : (a->index > b->index) - (a->index < b->index);
}

static int by_cut(const void *a, const void *b) {
    return order(*(const float *)a, *(const float *)b);
}

static bool cut(struct scan *s, float value) {
    float *v = reserve(s->cuts, &s->cap, s->count + 1, sizeof *v);
    if (!v)
        return false;
    s->cuts = v;
    v[s->count++] = value;
    return true;
}

static float at(struct edge e, float y) {
    return e.a.x + (y - e.a.y) / (e.b.y - e.a.y) * (e.b.x - e.a.x);
}

static uint32_t clip(float x, uint32_t bound) {
    if (x <= 0)
        return 0;
    return x >= (float)bound ? bound : (uint32_t)x;
}

static uint8_t quant(float area) {
    return (uint8_t)game_round(fminf(fmaxf(area, 0), 1) * 255);
}

// Average fraction of a pixel to the left of a moving linear boundary.
static float ramp(float a, float b, uint32_t pixel) {
    float lo = fminf(a, b) - pixel, hi = fmaxf(a, b) - pixel;
    if (lo >= 1)
        return 1;
    if (hi <= 0)
        return 0;
    if (lo >= 0 && hi <= 1)
        return (lo + hi) * 0.5f;
    float l = fmaxf(lo, 0), r = fminf(hi, 1);
    return ((r - l) * (r + l) * 0.5f + fmaxf(hi - 1, 0)) / (hi - lo);
}

static bool spans(struct scan *s, uint32_t left, uint32_t y, uint32_t start, uint32_t end) {
    while (start < end) {
        uint8_t value = s->bytes[start];
        if (!value) {
            start++;
            continue;
        }
        uint32_t x = start++;
        bool solid = value == 255;
        while (start < end && s->bytes[start]) {
            solid &= s->bytes[start] == 255;
            ++start;
        }
        // Narrow strokes fit both antialiased edges and their solid interior in
        // one run for less space than two additional GPU instances.
        if (solid || start - x <= 72) {
            if (!painter_span(s->p, left + x, y, start - x, solid ? nullptr : s->bytes + x, s->color))
                return false;
            continue;
        }
        while (x < start) {
            uint32_t part = x;
            solid = s->bytes[x++] == 255;
            while (x < start && (s->bytes[x] == 255) == solid)
                ++x;
            if (!painter_span(s->p, left + part, y, x - part, solid ? nullptr : s->bytes + part, s->color))
                return false;
        }
    }
    return true;
}

static bool row(struct scan *s, size_t active, uint32_t left, uint32_t y, float top) {
    size_t count = 0;
    float bottom = top + 1;
    s->count = 0;
    if (!cut(s, top) || !cut(s, bottom))
        return false;
    for (size_t i = 0; i < active; i++) {
        struct edge e = s->local[i];
        if (e.a.y >= bottom || e.b.y <= top)
            continue;
        float start = fmaxf(e.a.y, top), end = fminf(e.b.y, bottom);
        if (!cut(s, start) || !cut(s, end))
            return false;
        for (size_t j = 0; j < count; j++) {
            struct edge f = s->row[j];
            float a = fmaxf(start, f.a.y), b = fminf(end, f.b.y);
            if (a >= b)
                continue;
            float u = at(e, a) - at(f, a), v = at(e, b) - at(f, b);
            if (((u < 0 && v > 0) || (u > 0 && v < 0)) && !cut(s, a + (b - a) * (u / (u - v))))
                return false;
        }
        s->row[count++] = e;
    }
    if (!count)
        return true;
    qsort(s->cuts, s->count, sizeof *s->cuts, by_cut);
    uint32_t width = s->p->frame->width - left, first = width, limit = 0;
    for (size_t i = 1; i < s->count; i++) {
        float a = s->cuts[i - 1], b = s->cuts[i], mid = (a + b) * 0.5f;
        if (a == b)
            continue;
        size_t n = 0;
        for (size_t j = 0; j < count; j++) {
            struct edge e = s->row[j];
            if (e.a.y <= a && e.b.y >= b)
                s->sweep[n++] = (struct crossing){at(e, mid), j};
        }
        qsort(s->sweep, n, sizeof *s->sweep, by_x);
        int winding = 0;
        for (size_t j = 0; j < n; j++) {
            struct edge e = s->row[s->sweep[j].index];
            bool inside = winding != 0;
            winding += e.direction;
            if (inside == (winding != 0))
                continue;
            float sign = winding ? b - a : a - b;
            float u = at(e, a), v = at(e, b);
            uint32_t start = clip(fminf(u, v), width), end = clip(ceilf(fmaxf(u, v)), width);
            if (start < first)
                first = start;
            if (end < width)
                s->cells[end].delta += sign;
            uint32_t next = end < width ? end + 1 : end;
            if (next > limit)
                limit = next;
            for (uint32_t x = start; x < end; x++)
                s->cells[x].partial += sign * (1 - ramp(u, v, x));
        }
    }
    // Summing in crossing order preserves the stable order of events in each column.
    float base = 0;
    for (uint32_t x = first; x < limit; x++) {
        base += s->cells[x].delta;
        s->bytes[x] = quant(base + s->cells[x].partial);
        s->cells[x] = (struct cell){};
    }
    return spans(s, left, y, first, limit);
}

static bool strips(struct scan *s, struct edges edges) {
    uint32_t w = s->p->frame->width, h = s->p->frame->height;
    if (!edges.n || !w || !h)
        return true;
    s->local = malloc(edges.n * sizeof *s->local);
    s->row = malloc(edges.n * sizeof *s->row);
    s->sweep = malloc(edges.n * sizeof *s->sweep);
    s->cells = calloc(w, sizeof *s->cells);
    s->bytes = malloc(w);
    if (!s->local || !s->row || !s->sweep || !s->cells || !s->bytes)
        return false;
    qsort(edges.v, edges.n, sizeof *edges.v, by_start);
    size_t next = 0, active = 0;
    for (uint32_t y = 0; y < h;) {
        if (!active) {
            if (next == edges.n)
                break;
            uint32_t begin = clip(edges.v[next].a.y, h) & ~3u;
            if (begin > y)
                y = begin;
        }
        uint32_t end = h - y < 4 ? h : y + 4;
        size_t retained = 0;
        for (size_t i = 0; i < active; i++)
            if (edges.v[i].b.y > y)
                edges.v[retained++] = edges.v[i];
        active = retained;
        while (next < edges.n && edges.v[next].a.y < end) {
            struct edge e = edges.v[next++];
            if (e.b.y > y)
                edges.v[active++] = e;
        }
        uint32_t left = w;
        for (size_t i = 0; i < active; i++) {
            struct edge e = edges.v[i];
            left = clip(fminf(e.a.x, e.b.x), left);
        }
        if (left < w) {
            for (size_t i = 0; i < active; i++) {
                struct edge e = edges.v[i];
                s->local[i] = e;
                s->local[i].a = sub(e.a, (struct point){left, y});
                s->local[i].b = sub(e.b, (struct point){left, y});
            }
            for (uint32_t dy = 0; dy < end - y; dy++)
                if (!row(s, active, left, y + dy, (float)dy))
                    return false;
        }
        y = end;
    }
    return true;
}

static bool axis_rect(struct scan *s, struct paint_shape shape) {
    float x = shape.x, y = shape.y, right = x + shape.width, bottom = y + shape.height;
    if (!isfinite(x) || !isfinite(y) || !isfinite(right) || !isfinite(bottom))
        return false;
    float x0 = fmaxf(0, fminf(x, right)), x1 = fminf(s->p->frame->width, fmaxf(x, right));
    float y0 = fminf(y, bottom), y1 = fmaxf(y, bottom);
    uint32_t h = s->p->frame->height, low = clip(y0, h), high = clip(ceilf(y1), h);
    if (x0 >= x1 || low >= high)
        return true;
    uint32_t first = (uint32_t)x0, last = clip(ceilf(x1), s->p->frame->width) - 1;
    float left = 1 - (x0 - first), rem = 1 - ((x1 - first) - (last - first));
    uint32_t width = last - first + 1;
    s->bytes = malloc(width);
    if (!s->bytes)
        return false;
    for (uint32_t row_y = low; row_y < high; row_y++) {
        uint32_t strip = row_y & ~3u;
        float top = (float)(row_y - strip);
        float dy = fminf(y1 - strip, top + 1) - fmaxf(y0 - strip, top);
        if (dy <= 0)
            continue;
        if (width == 1) {
            s->bytes[0] = quant(dy * left - dy * rem);
        } else {
            s->bytes[0] = quant(dy * left);
            memset(s->bytes + 1, quant(dy), width - 2);
            s->bytes[width - 1] = quant(dy - dy * rem);
        }
        if (!spans(s, first, row_y, 0, width))
            return false;
    }
    return true;
}

bool painter_shape(struct game_painter *p, struct paint_shape shape, float stroke, struct paint_color color) {
    if (!p || !p->frame || !isfinite(stroke) || stroke < 0)
        return false;
    painter_shape_start(p);
    struct scan s = {.p = p, .color = color};
    struct path path = {}, patch = {};
    struct edges edges = {};
    bool ok = true;
    if (shape.kind == PAINT_RECT && !stroke) {
        ok = axis_rect(&s, shape);
    } else {
        if (shape.kind == PAINT_LINES) {
            if (shape.count && !shape.lines)
                return false;
            for (uint32_t i = 0; ok && stroke && i < shape.count; i++) {
                struct paint_line line = shape.lines[i];
                path.n = 0;
                ok = append(&path, (struct point){line.x0, line.y0})
                     && append(&path, (struct point){line.x1, line.y1})
                     && stroke_path(&edges, &patch, &path, stroke * 0.5f, false);
            }
        } else {
            ok = contour(&path, shape);
            if (ok)
                ok = stroke ? stroke_path(&edges, &patch, &path, stroke * 0.5f, true)
                            : polygon(&edges, path.v, path.n, false);
        }
        if (ok)
            ok = strips(&s, edges);
    }
    free(s.local);
    free(s.row);
    free(s.sweep);
    free(s.cells);
    free(s.bytes);
    free(s.cuts);
    free(edges.v);
    free(path.v);
    free(patch.v);
    return ok;
}
#endif
