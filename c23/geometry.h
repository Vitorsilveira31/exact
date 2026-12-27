// Textflow's two offline data scenes. All geometry is in logical pixels.
// The browser build uses the same rotation and collision math as native.
#ifdef __wasm__
#define flow_sqrt __builtin_sqrt
#else
#include <math.h>
#define flow_sqrt sqrt
#endif
typedef struct {
    double x, y;
} Point;
enum { PARTS = 14, VERTICES = 12 };
typedef struct {
    Json list, rows[PARTS], cells[PARTS][8];
    char outline[PARTS][512], clip[PARTS][512];
} Scene;
static const double pi = 3.14159265358979323846;
static double flow_sin(double x) {
    x = modulo(x, 2 * pi);
    if (x > pi) x -= 2 * pi;
    if (x < -pi) x += 2 * pi;
    if (x > pi / 2) x = pi - x;
    if (x < -pi / 2) x = -pi - x;
    double sum = x, term = x;
    for (int k = 2; k <= 22; k += 2) {
        term *= -x * x / (k * (k + 1));
        sum += term;
    }
    return sum;
}
static double flow_cos(double x) { return flow_sin(x + pi / 2); }
static double positive(double x) { return x < 0 ? -x : x; }
// Preserve low bits of the squared lengths during long collision replays
// using Dekker's split into two halves. Coordinates are bounded by the page.
static double square_error(double x, double square) {
    double scaled = x * 134217729.;
    double hi = scaled - (scaled - x), lo = x - hi;
    return (hi * hi - square) + 2 * hi * lo + lo * lo;
}
static double flow_distance(double x, double y) {
    x = positive(x);
    y = positive(y);
    if (y > x) {
        double t = x;
        x = y;
        y = t;
    }
    double a = x * x, b = y * y;
    return flow_sqrt((square_error(y, b) + square_error(x, a) + b) + a);
}
static void scene_part(Scene *s, const char *id, double x, double y, double w, double h,
                       const char *shape, const char *clip, const char *color) {
    int j = s->list.count++;
    Json *v = s->cells[j];
    v[0] = (Json){.kind = J_STRING, .key = "id", .text = id};
    v[1] = (Json){.kind = J_NUMBER, .key = "x", .number = x};
    v[2] = (Json){.kind = J_NUMBER, .key = "y", .number = y};
    v[3] = (Json){.kind = J_NUMBER, .key = "w", .number = w};
    v[4] = (Json){.kind = J_NUMBER, .key = "h", .number = h};
    v[5] = (Json){.kind = J_STRING, .key = "outline", .text = shape};
    v[6] = (Json){.kind = J_STRING, .key = "clip", .text = clip};
    v[7] = (Json){.kind = J_STRING, .key = "color", .text = color};
    s->rows[j] = provider_object(v, 8);
    if (j)
        s->rows[j - 1].next = &s->rows[j];
    else
        s->list.first = s->rows;
}
static void reflect(double *x, double *v, double r, double edge) {
    *x += *v;
    if (*x < r) {
        *x = 2 * r - *x;
        *v = positive(*v);
    }
    if (*x > edge - r) {
        *x = 2 * (edge - r) - *x;
        *v = -positive(*v);
    }
}
static void scene_orbs(Scene *s, double ms, double width) {
    static const char *colors[] = {"light-dark(#bf684a, #db9776)", "light-dark(#769383, #9bb7a2)",
                                   "light-dark(#c4a769, #cdb77e)", "light-dark(#486b68, #7ea6a0)",
                                   "light-dark(#a58179, #cda499)", "light-dark(#869caa, #a3bbc8)"};
    static const char *ids[] = {"drift-1", "drift-2", "drift-3", "drift-4", "drift-5", "drift-6"};
    const double r[] = {43, 31, 24, 36, 20, 28};
    Point p[] = {{160, 74}, {426, 116}, {315, 248}, {540, 300}, {92, 330}, {440, 383}};
    Point v[] = {{1.1, .68}, {-.85, .72}, {1.02, -.64}, {-.62, -.83}, {1.22, -.45}, {-.82, -.72}};
    int steps = (int)((15000 + 15000 * flow_sin(modulo(ms, 60000) * 2 * pi / 60000)) / 16);
    for (int k = 0; k < steps; ++k) {
        for (int i = 0; i < 6; ++i) {
            reflect(&p[i].x, &v[i].x, r[i], 656);
            reflect(&p[i].y, &v[i].y, r[i], 440);
        }
        for (int i = 0; i < 6; ++i)
            for (int j = i + 1; j < 6; ++j) {
                double dx = p[j].x - p[i].x, dy = p[j].y - p[i].y, reach = r[i] + r[j];
                if (positive(dx) >= reach || positive(dy) >= reach) continue;
                double d = flow_distance(dx, dy);
                if (d >= reach || d < .0001) continue;
                double x = dx / d, y = dy / d, a = r[i] * r[i], b = r[j] * r[j], depth = reach - d;
                p[i].x -= x * depth * b / (a + b);
                p[i].y -= y * depth * b / (a + b);
                p[j].x += x * depth * a / (a + b);
                p[j].y += y * depth * a / (a + b);
                double approach = (v[j].x - v[i].x) * x + (v[j].y - v[i].y) * y;
                if (approach < 0) {
                    double impulse = 2 * approach / (a + b);
                    v[i].x += impulse * b * x;
                    v[i].y += impulse * b * y;
                    v[j].x -= impulse * a * x;
                    v[j].y -= impulse * a * y;
                }
            }
    }
    double scale = width / 656;
    for (int i = 0; i < 6; ++i) {
        double radius = r[i] * scale;
        scene_part(s, ids[i], p[i].x * scale - radius, p[i].y * scale - radius, 2 * radius, 2 * radius,
                   "circle()", "none", colors[i]);
    }
}
// Each local coordinate is nonnegative and bounded by the 900px page.
// At most 12 vertices of two 7-byte numbers fit each 512-byte buffer.
static char *fixed_coord(char *dst, double value) {
    int n = (int)(value * 1000 + .5);
    integer_text(dst, n / 1000);
    while (*dst)
        ++dst;
    *dst++ = '.';
    *dst++ = '0' + n / 100 % 10;
    *dst++ = '0' + n / 10 % 10;
    *dst++ = '0' + n % 10;
    return dst;
}
static char *flow_append(char *dst, const char *src) {
    while (*src)
        *dst++ = *src++;
    return dst;
}
static void scene_polygon(Scene *s, const char *id, Point *points, int count, double scale,
                          double offset, const char *ink) {
    double x = 1000, y = 1000, w = 0, h = 0;
    for (int j = 0; j < count; ++j) {
        points[j].x = points[j].x * scale + offset;
        points[j].y = points[j].y * scale - 40 * scale;
        x = choose(x, points[j].x, 1);
        y = choose(y, points[j].y, 1);
    }
    char *outline = s->outline[s->list.count], *clip = s->clip[s->list.count];
    char *a = flow_append(outline, "polygon("), *b = flow_append(clip, "path('");
    for (int j = 0; j < count; ++j) {
        double u = points[j].x - x, v = points[j].y - y;
        w = choose(w, u, 0);
        h = choose(h, v, 0);
        if (j) a = flow_append(a, ", ");
        b = flow_append(b, j ? " L " : "M ");
        a = flow_append(fixed_coord(a, u), "px ");
        a = flow_append(fixed_coord(a, v), "px");
        b = fixed_coord(b, u);
        *b++ = ' ';
        b = fixed_coord(b, v);
    }
    *flow_append(a, ")") = 0;
    *flow_append(b, " Z')") = 0;
    scene_part(s, id, x, y, w, h, outline, clip, ink);
}
static Point joint(Point p, double len, double angle) {
    return (Point){p.x + len * flow_sin(angle), p.y + len * flow_cos(angle)};
}
static void scene_dancer(Scene *s, double ms, double width) {
    double t = modulo(ms, 24000) / 1000 * 2 * pi / 6;
    double breath = flow_sin(t), bend = (1 - flow_cos(t * .5)) * .5, lean = .10 * flow_sin(t - .4);
    Point hip = {0, 221 + 10 * bend}, shoulder = {-15 * breath, 141 + 10 * bend};
    Point neck = {shoulder.x - 3 * breath, 120 + 10 * bend},
          head = {neck.x - 3 * breath, 99 + 10 * bend};
    Point ls = {shoulder.x - 20, shoulder.y}, rs = {shoulder.x + 20, shoulder.y};
    Point le = joint(ls, 52, -1.65 - .8 * flow_sin(t - .5)),
          re = joint(rs, 52, 1.9 + .75 * flow_sin(t + .4));
    Point lw = joint(le, 47, -1.1 - 1.1 * flow_sin(t - .9)),
          rw = joint(re, 47, 2.65 + .75 * flow_sin(t - .2));
    Point lh = {-13, hip.y}, rh = {13, hip.y};
    Point lk = joint(lh, 77, -.16 - .48 * bend + lean), rk = joint(rh, 77, .16 + .48 * bend + lean);
    Point la = joint(lk, 76, .10 + .48 * bend - lean), ra = joint(rk, 76, -.10 - .48 * bend - lean);
    double scale = choose(1, choose(.58, flow_sqrt(width / 656), 0), 1);
    const char *ink = "light-dark(#873e48, #d897a2)";
    scene_part(s, "dancer-head", head.x * scale + width / 2 - 19 * scale,
               head.y * scale - 40 * scale - 19 * scale, 38 * scale, 38 * scale, "circle()", "none",
               ink);
    struct {
        const char *id;
        Point a, b;
        double r;
    } segments[] = {{"dancer-neck", neck, shoulder, 8},
                    {"dancer-upper-arm-left", ls, le, 8},
                    {"dancer-forearm-left", le, lw, 6},
                    {"dancer-upper-arm-right", rs, re, 8},
                    {"dancer-forearm-right", re, rw, 6},
                    {"dancer-thigh-left", lh, lk, 12},
                    {"dancer-calf-left", lk, la, 8},
                    {"dancer-thigh-right", rh, rk, 12},
                    {"dancer-calf-right", rk, ra, 8},
                    {"dancer-foot-left", la, {la.x - 20, la.y + 5}, 5},
                    {"dancer-foot-right", ra, {ra.x + 20, ra.y + 5}, 5},
                    {"dancer-bodice", {shoulder.x, shoulder.y + 3}, {hip.x, hip.y - 13}, 17}};
    for (unsigned j = 0; j < sizeof segments / sizeof segments[0]; ++j) {
        Point p[VERTICES], a = segments[j].a, b = segments[j].b;
        double u = b.x - a.x, v = b.y - a.y, k = segments[j].r / flow_distance(u, v);
        for (int m = 0; m < 6; ++m) {
            double angle = pi * m / 5;
            double x = k * (v * flow_cos(angle) + u * flow_sin(angle));
            double y = k * (-u * flow_cos(angle) + v * flow_sin(angle));
            p[m] = (Point){b.x + x, b.y + y};
            p[m + 6] = (Point){a.x - x, a.y - y};
        }
        scene_polygon(s, segments[j].id, p, VERTICES, scale, width / 2, ink);
    }
    double swing = 12 * flow_sin(t - .5);
    Point skirt[] = {{-13, hip.y - 18},        {13, hip.y - 18},    {52 + swing, hip.y + 38},
                     {25 + swing, hip.y + 45}, {swing, hip.y + 41}, {-48 + swing, hip.y + 34}};
    scene_polygon(s, "dancer-skirt", skirt, 6, scale, width / 2, "light-dark(#b66268, #e1a7ae)");
}
[[maybe_unused]] static const Json *scene_geometry(const char *name, double ms, double width) {
    static Scene scene;
    scene.list = (Json){.kind = J_ARRAY};
    width = choose(900, choose(240, width, 0), 1);
    if (ms < 0) ms = 0;
    if (equal(name, "orbs")) scene_orbs(&scene, ms, width);
    if (equal(name, "dancer")) scene_dancer(&scene, ms, width);
    return &scene.list;
}
