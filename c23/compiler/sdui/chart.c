// sdui/host/src/chart.rs, runtime.rs and ffi.rs (LLP 1210.000 D6).
#include "../base/flags.h"
#if EXACT_SDUI
#include "chart.h"
#include "host.h"
#include "codec.h"
#include "vector.h"

enum { LINE, BAR, AREA, SCATTER, PIE, SPARKLINE };
static const uint32_t accent[][2] = {
    {0x2563ebff, 0x60a5faff},
    {0x0d9488ff, 0x2dd4bfff},
    {0xd97706ff, 0xfbbf24ff},
    {0xdc2626ff, 0xf87171ff},
    {0x7c3aedff, 0xa78bfaff},
};

static struct record_geometry wedge(float cx, float cy, float radius, double start, double sweep) {
    int steps = (int)ceil(sweep / 1.5707963267948966);
    steps = steps < 1 ? 1 : steps > 4 ? 4 : steps;
    double step = sweep / steps;
    double k = (4.0 / 3.0) * tan(step * 0.25);
    struct record_geometry shape = {.kind = RECORD_GEOMETRY_PATH};
    leaf_line(&shape.path, cx, cy);
    leaf_line(&shape.path, cx + radius * (float)cos(start), cy + radius * (float)sin(start));
    for (int i = 0; i < steps; i++) {
        double end = start + step;
        double sa = sin(start), ca = cos(start), sb = sin(end), cb = cos(end);
        PUSH(&shape.path, (struct record_seg){
            .kind = RECORD_SEG_CUBIC,
            .cubic = {cx + radius * (float)(ca - k * sa), cy + radius * (float)(sa + k * ca),
                      cx + radius * (float)(cb + k * sb), cy + radius * (float)(sb - k * cb),
                      cx + radius * (float)cb, cy + radius * (float)sb}});
        start = end;
    }
    PUSH(&shape.path, (struct record_seg){.kind = RECORD_SEG_CLOSE});
    return shape;
}

static void target(struct builder *out, float x, float y, uint16_t series_idx, uint32_t i,
                   struct sdui_point p, uint8_t fmt) {
    // The native hosts sort their lookup tables. Accessibility reads the original series order.
    if (out->length)
        put_byte(out, '\n');
    put_format(out, "{:.2}|{:.2}|{}|{}|", x, y, series_idx, i);
    char label[64];
    put(out, sdui_format_buffer(p.x, SDUI_FIXED0, label));
    put(out, TEXT(": "));
    put(out, sdui_format_buffer(p.y, fmt, label));
    put_format(out, "|{:e}|{:e}", p.x, p.y);
}

static float project_y(double y, double min, double range, float height, float pad) {
    return pad + (1.0f - (float)((y - min) / range)) * height;
}

bool sdui_lower_chart(uint8_t mark, uint16_t series_idx, struct slice name, struct sdui_point_list points,
                      uint8_t fmt, float width, float height, bool targets, struct sdui_chart *out) {
    if (!(width > 0 && height > 0 && width <= RUNTIME_MAX_COORD && height <= RUNTIME_MAX_COORD)
        || !points.count || points.count > SDUI_MAX_SERIES_POINTS_PER || mark > SPARKLINE)
        return false;
    double min_x = INFINITY, max_x = -INFINITY, min_y = INFINITY, max_y = -INFINITY, total = 0;
    EACH (point, points) {
        if (!isfinite(point->x) || !isfinite(point->y))
            return false;
        min_x = fmin(min_x, point->x);
        max_x = fmax(max_x, point->x);
        min_y = fmin(min_y, point->y);
        max_y = fmax(max_y, point->y);
        total += fmax(point->y, 0);
    }
    if (mark == BAR || mark == AREA)
        min_y = fmin(min_y, 0);
    if (mark == BAR)
        max_y = fmax(max_y, 0);
    double dx = max_x - min_x, dy = max_y - min_y;
    if (fabs(dx) < 1e-12)
        dx = 1;
    if (fabs(dy) < 1e-12)
        dy = 1;
    float pad = mark == SPARKLINE ? 2 : 8;
    float plot_w = fmaxf(width - 2 * pad, 1), plot_h = fmaxf(height - 2 * pad, 1);
    float base = project_y(min_y, min_y, dy, plot_h, pad);
    double angle = -1.5707963267948966;
    struct leaf_vector record = {};
    struct record_geometry line = {.kind = RECORD_GEOMETRY_PATH};
    struct record_geometry area = {.kind = RECORD_GEOMETRY_PATH};
    struct builder hits = {};
    for (uint32_t i = 0; i < points.count; i++) {
        struct sdui_point p = points.at[i];
        float x = pad + (float)((p.x - min_x) / dx) * plot_w;
        float y = project_y(p.y, min_y, dy, plot_h, pad);
        if (mark == PIE) {
            double sweep = fmax(p.y, 0) / (total <= 1e-12 ? 1.0 : total) * 6.283185307179586;
            if (sweep <= 1e-5)
                continue;
            float cx = width * 0.5f, cy = height * 0.5f;
            float radius = fmaxf(fminf(plot_w, plot_h) * 0.5f, 1);
            const uint32_t *color = accent[i % 5];
            sdui_vector_shape(&record, wedge(cx, cy, radius, angle, sweep), color[0], color[1], 0);
            double mid = angle + sweep * 0.5;
            x = cx + (radius * 0.65f) * (float)cos(mid);
            y = cy + (radius * 0.65f) * (float)sin(mid);
            angle += sweep;
        } else if (mark == BAR) {
            float slot = plot_w / points.count;
            float w = fmaxf(slot * 0.72f, 1);
            float zero = project_y(0, min_y, dy, plot_h, pad);
            float h = p.y == 0 ? 0 : fmaxf(fabsf(zero - y), 1);
            x = pad + (i + 0.5f) * slot;
            struct record_geometry rect = {
                .kind = RECORD_GEOMETRY_RECT,
                .rect = {x - w * 0.5f, p.y > 0 ? zero - h : zero, w, h,
                         fminf(2, w * 0.25f), fminf(2, h * 0.25f)}};
            sdui_vector_shape(&record, rect, accent[0][0], accent[0][1], 0);
        } else if (mark == SCATTER) {
            struct record_geometry dot = {.kind = RECORD_GEOMETRY_ELLIPSE, .ellipse = {x, y, 3.5f, 3.5f}};
            sdui_vector_shape(&record, dot, accent[0][0], accent[0][1], 0);
        } else {
            leaf_line(&line.path, x, y);
            if (mark == AREA) {
                if (!i)
                    leaf_line(&area.path, x, base);
                leaf_line(&area.path, x, y);
                if (i + 1 == points.count) {
                    leaf_line(&area.path, x, base);
                    PUSH(&area.path, (struct record_seg){.kind = RECORD_SEG_CLOSE});
                    sdui_vector_shape(&record, area, 0x2563eb40, 0x60a5fa40, 0);
                }
            }
        }
        if (targets)
            target(&hits, x, y, series_idx, i, p, fmt);
    }
    if (line.path.count)
        sdui_vector_shape(&record, line, accent[0][0], accent[0][1], mark == SPARKLINE ? 1.5f : 2);
    struct slice label = format("{} chart ({} points)", name, points.count);
    struct u8_list wire;
    TRY(sdui_vector_encode(&record, width, height, label, &wire));
    TRY(sdui_validate_vector(text_of_bytes(wire)));
    *out = (struct sdui_chart){wire, built(&hits)};
    return true;
}

static int32_t copy_chart(ExactSduiHost *host, uint32_t id, uint32_t index, float width, float height,
                          uint8_t *ptr, size_t cap, size_t *len, bool targets) {
    if (!host || !len)
        return EXACT_SDUI_ERR_INVALID_ARG;
    struct sdui_arena *arena = sdui_arena(host, id, false);
    if (!arena || !arena->widget)
        return EXACT_SDUI_ERR_INVALID_ARG;
    const struct sdui_graph *graph = arena->widget->graph;
    if (!graph || !arena->widget->skeleton)
        return EXACT_SDUI_ERR_INVALID_DATA;
    struct sdui_node_list nodes = arena->widget->skeleton->nodes;
    bool stack[512];
    bool *visible = nodes.count <= 512 ? stack : allocate(sizeof(bool) * nodes.count);
    struct sdui_chart selected = {};
    uint32_t charts = 0;
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct sdui_node *node = &nodes.at[i];
        uint16_t p = node->parent;
        visible[i] = p == UINT16_MAX || (p < i && visible[p]);
        if (!visible[i])
            continue;
        const struct sdui_attr *spec = nullptr;
        uint8_t fmt = SDUI_PLAIN;
        EACH (a, node->attrs) {
            if (a->kind == SDUI_VISIBILITY) {
                struct sdui_scalar value;
                int32_t code = sdui_eval(graph, &a->expr, &value);
                if (code)
                    return code;
                visible[i] = sdui_as_bool(value);
            } else if (a->kind == SDUI_CHART_SPEC)
                spec = a;
            else if (a->kind == SDUI_FORMAT_HINT)
                fmt = a->fmt;
        }
        if (!visible[i] || !spec)
            continue;
        uint16_t series = spec->series_idx;
        if (spec->mark > SPARKLINE || series >= graph->series.count)
            return EXACT_SDUI_ERR_INVALID_DATA;
        struct sdui_point_list points = sdui_series_points(graph, series);
        struct slice name = sdui_series_name(graph, series);
        struct sdui_chart chart;
        if (!sdui_lower_chart(spec->mark, series, name, points, fmt, width, height,
                              targets && index == charts, &chart))
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
        if (index == charts++)
            selected = chart;
    }
    if (index >= charts)
        return EXACT_SDUI_ERR_INVALID_ARG;
    if (!targets)
        return sdui_copy(selected.wire, ptr, cap, len);
    struct u8_list data = {};
    leaf_put_dword(&data, selected.wire.count);
    EXTEND(&data, selected.wire);
    EXTEND(&data, bytes_of_text(selected.targets));
    return sdui_copy(data, ptr, cap, len);
}

int32_t exact_sdui_widget_lower_chart(ExactSduiHost *host, uint32_t id, uint32_t index,
                                      float width, float height, uint8_t *ptr, size_t cap, size_t *len) {
    HOST_CALL;
    return copy_chart(host, id, index, width, height, ptr, cap, len, false);
}

int32_t exact_sdui_widget_lower_chart_scene(ExactSduiHost *host, uint32_t id, uint32_t index,
                                            float width, float height, uint8_t *ptr, size_t cap,
                                            size_t *len) {
    HOST_CALL;
    return copy_chart(host, id, index, width, height, ptr, cap, len, true);
}
#endif
