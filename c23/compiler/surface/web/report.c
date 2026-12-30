// game/session/src/report.rs, game/render-core/src/view.rs
#include "report.h"
#include "../hosted/codec.h"
#include <stdlib.h>
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../plant-life/draw.h"
#endif

struct placed {
    float rect[4], depth;
    uint32_t colour;
    uint32_t x0, x1, y0, y1;
};

struct colour {
    uint32_t rgba, pixels;
    float perimeter;
};

struct web_report {
    uint32_t width, height;
    const float *matrix;
    struct placed *items;
    struct colour *colours;
    size_t count, distinct, room;
};

#if EXACT_WORLD_PLANT_LIFE
static float clip(const float m[16], const float p[3], unsigned row) {
    return m[row] * p[0] + m[4 + row] * p[1] + m[8 + row] * p[2] + m[12 + row];
}

bool web_project(const struct web_report *report, const float world[3], float xyz[3]) {
    const float *m = report->matrix;
    float w = clip(m, world, 3);
    if (w <= 0)
        return false;
    xyz[0] = (clip(m, world, 0) / w * .5f + .5f) * report->width;
    xyz[1] = (.5f - clip(m, world, 1) / w * .5f) * report->height;
    xyz[2] = clip(m, world, 2) / w;
    return true;
}
#endif

static uint32_t pixel_at(float edge, uint32_t limit) {
    float centre = __builtin_ceilf(edge - .5f);
    return !(centre > 0) ? 0 : centre >= limit ? limit : (uint32_t)centre;
}

bool web_place(struct web_report *report, const float rect[4], float depth, uint32_t rgba) {
    if (report->count == report->room) {
        if (report->room > SIZE_MAX / 2 / sizeof(struct placed))
            return false;
        size_t capacity = report->room ? 2 * report->room : 16;
        struct placed *items = realloc(report->items, capacity * sizeof *items);
        if (!items)
            return false;
        report->items = items;
        struct colour *colours = realloc(report->colours, capacity * sizeof *colours);
        if (!colours)
            return false;
        report->colours = colours;
        report->room = capacity;
    }
    size_t index = 0;
    while (index < report->distinct && report->colours[index].rgba != rgba)
        ++index;
    if (index == report->distinct)
        report->colours[report->distinct++] = (struct colour){.rgba = rgba};
    float width = __builtin_fabsf(rect[2] - rect[0]), height = __builtin_fabsf(rect[3] - rect[1]);
    report->colours[index].perimeter += 2 * (width + height);
    struct placed *item = &report->items[report->count++];
    memcpy(item->rect, rect, sizeof item->rect);
    item->depth = depth;
    item->colour = index;
    item->x0 = pixel_at(rect[0], report->width);
    item->x1 = pixel_at(rect[2], report->width);
    item->y0 = pixel_at(rect[1], report->height);
    item->y1 = pixel_at(rect[3], report->height);
    return true;
}

#if EXACT_WORLD_PLANT_LIFE
// Count each visible centre once. Working a strip at a time keeps the largest
// 8192-pixel view from needing a second full-size depth and colour buffer.
static bool visibility(struct web_report *r) {
    enum { ROWS = 32 };
    struct pixel {
        float depth;
        uint32_t colour;
    };
    if (!r->count)
        return true;
    struct pixel *pixels = malloc(r->width * ROWS * sizeof *pixels);
    if (!pixels)
        return false;
    uint32_t unpainted = 0;
    for (uint32_t top = 0; top < r->height; top += ROWS) {
        uint32_t end = top + ROWS < r->height ? top + ROWS : r->height;
        uint32_t size = (end - top) * r->width;
        memset(pixels, 0, size * sizeof *pixels);
        for (size_t i = 0; i < r->count; ++i) {
            const struct placed *p = &r->items[i];
            uint32_t first = p->y0 > top ? p->y0 : top;
            uint32_t last = p->y1 < end ? p->y1 : end;
            for (uint32_t y = first; y < last; ++y) {
                struct pixel *row = pixels + (y - top) * r->width;
                for (uint32_t x = p->x0; x < p->x1; ++x)
                    if (p->depth >= row[x].depth)
                        row[x] = (struct pixel){p->depth, p->colour + 1};
            }
        }
        for (uint32_t i = 0; i < size; ++i) {
            uint32_t colour = pixels[i].colour;
            if (colour)
                ++r->colours[colour - 1].pixels;
            else
                ++unpainted;
        }
    }
    free(pixels);
    for (size_t i = 0; i < r->distinct; ++i)
        if (!r->colours[i].rgba)
            r->colours[i].pixels += unpainted;
    return true;
}

static int by_rgba(const void *a, const void *b) {
    uint32_t left = __builtin_bswap32(((const struct colour *)a)->rgba);
    uint32_t right = __builtin_bswap32(((const struct colour *)b)->rgba);
    return (left > right) - (left < right);
}

static const char *collect(struct game_web *s, struct web_report *r, float phase) {
    struct web_plant *p = s->game;
    struct game_view view = s->view;
    view.phase = phase;
    const struct game_3d_scene *scene;
    const char *error = plant_report_scene(&p->visual, p->assets, p->world, view, &scene);
    if (error)
        return error;
    r->matrix = scene->view_projection;
    if (!web_report_plant(r, scene, p->visual, phase)
        || !web_report_particles(r, scene, phase, s->tick) || !visibility(r))
        return "Could not build the garden report";
    if (r->distinct > 1)
        qsort(r->colours, r->distinct, sizeof *r->colours, by_rgba);
    return nullptr;
}
#else
// The sprite producer owns only the 20 by 20 backdrop. The drone and HUD
// overlays run after the producer pass and do not contribute report rows.
static const char *collect(struct game_web *s, struct web_report *r, float phase) {
    (void)s;
    (void)phase;
    float x = 1 / ((float)r->width / r->height);
    float rect[4] = {(-10 * x * .5f + .5f) * r->width, (.5f - 5) * r->height,
                     (10 * x * .5f + .5f) * r->width, (.5f + 5) * r->height};
    if (!web_place(r, rect, .5f, UINT32_C(0xff140906)))
        return "Could not build the swarm report";
    const struct placed *p = r->items;
    r->colours[0].pixels = (p->x1 - p->x0) * (p->y1 - p->y0);
    return nullptr;
}
#endif

static bool encode(struct game_web *s, struct web_report *r, float phase) {
    uint64_t size = 29 + 16 * (uint64_t)r->count + 12 * (uint64_t)r->distinct;
    if (size > SIZE_MAX)
        return false;
    struct codec c = {.write = web_output(s, size), .size = size};
    if (!c.write)
        return false;
    fixed(&c, 1, 1);
    fixed(&c, r->width, 4);
    fixed(&c, r->height, 4);
    fixed(&c, s->tick, 8);
    number(&c, &phase);
    fixed(&c, r->count, 4);
    for (size_t i = 0; i < r->count; ++i)
        for (unsigned k = 0; k < 4; ++k)
            number(&c, &r->items[i].rect[k]);
    fixed(&c, r->distinct, 4);
    for (size_t i = 0; i < r->distinct; ++i) {
        fixed(&c, r->colours[i].rgba, 4);
        fixed(&c, r->colours[i].pixels, 4);
        number(&c, &r->colours[i].perimeter);
    }
    return !c.failed && c.at == c.size;
}

WEB_EXPORT(report) uint32_t web_report_bytes(struct game_web *s, uint32_t id, float phase) {
    if (!s->made)
        return web_result(s, "E0100");
    if (id || !s->attached)
        return web_result(s, "E0107");
    if (!(phase >= 0 && phase <= 1))
        return web_result(s, "E0113");
    struct web_report r = {.width = s->view.width, .height = s->view.height};
    const char *error = collect(s, &r, phase);
    if (!error && !encode(s, &r, phase))
        error = "Could not encode the look report";
    free(r.colours);
    free(r.items);
    return web_result(s, error);
}
