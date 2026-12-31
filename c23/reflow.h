// Measured typography and geometry for apps/reflow. Each provider owns its
// output until its next evaluation. No browser shaping or host callbacks.
#ifdef EX_REFLOW
#include "reflow-prose.h"
#include "reflow-font.h"
#define RF_FIELDS(out, ...)                                                                             \
    build_object(&(out), (Json[]){__VA_ARGS__}, (int)(sizeof((Json[]){__VA_ARGS__}) / sizeof(Json)))
static Json rf_num(const char *key, double n) {
    return (Json){.key = key, .kind = J_NUMBER, .number = n};
}
static Json rf_str(const char *key, const char *s) {
    return (Json){.key = key, .kind = J_STRING, .text = s};
}
static Json rf_array(const char *key, Json *list, int n) {
    for (int i = 0; i < n; ++i)
        list[i].next = i + 1 < n ? list + i + 1 : NULL;
    return (Json){.key = key, .kind = J_ARRAY, .first = n ? list : NULL, .count = n};
}
static const char *rf_id(char *out, const char *key, int index) {
    char tmp[24];
    int n = append_text(out, 24, 0, key);
    append_text(out, 24, n, integer_text(tmp, index));
    return out;
}
static float rf_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static int rf_pixel(float x) { return (int)(x + 0.5f); }
static float rf_root(float x) { return (float)flow_sqrt(x < 0 ? 0 : x); }
static double rf_bounce(double x, double hi) {
    if (hi <= 0) return 0;
    double v = modulo(x, 2 * hi);
    if (v < 0) v += 2 * hi;
    return (int)((v > hi ? 2 * hi - v : v) + 0.5);
}
[[maybe_unused]] static const Json *reflow_balls(double elapsed, double w, double h) {
    static ObjectStorage objects[3], root;
    static Json rows[3];
    static const struct {
        const char *id, *color;
        int r;
        double vx, vy, x, y;
    } data[] = {{"ball-1", "light-dark(#c2603f, #e39a77)", 58, .061, .043, 40, 30},
                {"ball-2", "light-dark(#4f7d6a, #93bda6)", 40, -.047, .071, 360, 200},
                {"ball-3", "light-dark(#b89a48, #d9c27a)", 30, .083, -.052, 200, 120}};
    for (int i = 0; i < 3; ++i) {
        int d = 2 * data[i].r;
        rows[i] = *RF_FIELDS(objects[i], rf_str("id", data[i].id),
                             rf_num("x", rf_bounce(data[i].x + elapsed * data[i].vx, w - d)),
                             rf_num("y", rf_bounce(data[i].y + elapsed * data[i].vy, h - d)),
                             rf_num("r", data[i].r), rf_str("color", data[i].color));
    }
    return RF_FIELDS(root, rf_str("text", rf_BALLS), rf_array("balls", rows, 3));
}
// Rust's format!("{:.2}") rounds ties to even. All design coordinates
// are nonnegative, and the source scale is a single-precision value.
static int rf_decimal(char *out, int n, float value) {
    char tmp[24];
    double scaled = 100.0 * value;
    int q = (int)scaled;
    if (scaled - q > .5 || (scaled - q == .5 && (q & 1))) ++q;
    n = append_text(out, 1536, n, integer_text(tmp, q / 100));
    if (n > 1531) {
        overflow = 1;
        return n;
    }
    out[n++] = '.';
    out[n++] = '0' + q / 10 % 10;
    out[n++] = '0' + q % 10;
    out[n] = 0;
    return n;
}
static void rf_outline(char *out, const short points[][2], int count, float scale, bool path) {
    int n = append_text(out, 1536, 0, path ? "path('" : "polygon(");
    for (int i = 0; i < count; ++i) {
        n = append_text(out, 1536, n, path ? (i ? " L " : "M ") : (i ? ", " : ""));
        n = rf_decimal(out, n, points[i][0] * scale);
        n = append_text(out, 1536, n, path ? " " : "px ");
        n = rf_decimal(out, n, points[i][1] * scale);
        if (!path) n = append_text(out, 1536, n, "px");
    }
    append_text(out, 1536, n, path ? " Z')" : ")");
}
[[maybe_unused]] static const Json *reflow_dragon(float width, float dx, float dy, float height) {
    static ObjectStorage root;
    static char polygon[1536], path[1536], belly[1536];
    static float last;
    float s = rf_clamp((width - 24) / 400, .5f, 1), w = 400 * s, h = 250 * s;
    if (last != s) {
        rf_outline(polygon, rf_BODY, 62, s, false);
        rf_outline(path, rf_BODY, 62, s, true);
        rf_outline(belly, rf_BELLY, 12, s, true);
        last = s;
    }
    return RF_FIELDS(root, rf_str("text", rf_DRAGON),
                     rf_num("x", rf_pixel(rf_clamp((width - w) * .5f + dx, 0, width - w))),
                     rf_num("y", rf_pixel(rf_clamp(150 * s + dy, 0, height - h))),
                     rf_num("w", rf_pixel(w)), rf_num("h", rf_pixel(h)), rf_str("outline", polygon),
                     rf_str("clip", path), rf_str("belly", belly), rf_num("eyeX", rf_pixel(54 * s)),
                     rf_num("eyeY", rf_pixel(94 * s)), rf_num("eyeR", rf_pixel(s * 5 < 3 ? 3 : s * 5)));
}

// The fixture's alphabet is ASCII, middle dot and three smart quotes.
static int rf_glyph(const char **at) {
    const unsigned char *s = (const unsigned char *)*at;
    if (*s == 0xc2 && s[1] == 0xb7) {
        *at += 2;
        return 95;
    }
    if (*s == 0xe2 && s[1] == 0x80) {
        *at += 3;
        return s[2] == 0x99 ? 96 : s[2] == 0x9c ? 97 : 98;
    }
    ++*at;
    return *s >= 32 && *s < 127 ? *s - 32 : 0;
}
static int rf_ink(float x, float y, float w, float lx, float ly, float lz) {
    const float h = 416, r = h * .34f, b = h * .115f;
    float dx = x - w * .5f, dy = y - h * .47f, a = w * .43f;
    float e = dx * dx / (a * a) + dy * dy / (b * b), d2 = dx * dx + dy * dy;
    float ink = 0;
    if (e >= .66f && e <= 1 && (dy > 0 || d2 >= r * r)) {
        ink = .42f + .22f * (dy / rf_root(d2)) + .12f * (float)positive(e - .83f) * 4;
    } else if (d2 < r * r) {
        float z = rf_root(r * r - dx * dx - dy * dy) / r;
        float lit = dx / r * lx + dy / r * ly + z * lz;
        if (lit < 0) lit = 0;
        float t = 1 - z;
        ink = 1 - (.06f + .94f * lit) + t * t * t * .25f;
    }
    return rf_pixel(rf_clamp(ink, 0, 1) * 12);
}
[[maybe_unused]] static const Json *reflow_ascii(float elapsed, int measured, float width) {
    static const char *const ramp[] = {" ", ".", "·", ":", "-", "~", "=", "+", "*", "x", "#", "%", "@"};
    static char text[32][804], keys[32][24];
    static Json rows[32];
    static ObjectStorage root, objects[32];
    static float old_time, old_width;
    static int old_mode;
    if (old_time == elapsed && old_width == width && old_mode == measured) return &root.root;
    old_time = elapsed;
    old_width = width;
    old_mode = measured;
    float lx = (float)flow_cos(elapsed / 1400.f), ly = -.55f, lz = .7f;
    float norm = rf_root(lx * lx + ly * ly + lz * lz);
    float uniform = 0;
    int glyphs[13];
    for (int i = 0; i < 13; ++i) {
        const char *s = ramp[i];
        glyphs[i] = rf_glyph(&s);
        uniform += rf_Regular.advance[glyphs[i]] * 13.f / rf_Regular.upem;
    }
    uniform /= 13;
    for (int j = 0; j < 32; ++j) {
        int n = 0, previous = -1;
        float x = 0;
        for (int i = 0; x < width && i <= 400; ++i) {
            int k = rf_ink((measured ? x : i * uniform) + 2, j * 13 + 6.5f, width, lx / norm, ly / norm,
                           lz / norm);
            n = append_text(text[j], 804, n, ramp[k]);
            int g = glyphs[k], prev = previous < 0 ? 0 : rf_Regular.advance[previous];
            int pair = prev + rf_Regular.advance[g] + (previous < 0 ? 0 : rf_Regular.kern[previous][g]);
            float advance =
                measured ? (pair * 13.f / rf_Regular.upem - prev * 13.f / rf_Regular.upem) : uniform;
            x += advance < .5f ? .5f : advance;
            previous = g;
        }
        while (n && text[j][n - 1] == ' ')
            --n;
        text[j][n] = 0;
        rows[j] =
            *RF_FIELDS(objects[j], rf_str("id", rf_id(keys[j], "row-", j)), rf_str("text", text[j]));
    }
    return RF_FIELDS(root, rf_num("width", width), rf_num("height", 416), rf_array("rows", rows, 32));
}
#include "reflow-columns.h"
#include "reflow-cards.h"
#undef RF_FIELDS
#endif
