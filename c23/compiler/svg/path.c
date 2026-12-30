// svg-parse/src/path.rs
#include "svg.h"
#include <float.h>

#define SCALED_ARC_LIMIT 16777216.0

// Reads the next number into `v`, or leaves the command loop when there is none (`num!()`).
#define PATH_NUM(v)                                                                                          \
    {                                                                                                        \
        struct f32_option number_ = path_lexer_number(&lx);                                                  \
        if (!number_.some)                                                                                   \
            break;                                                                                           \
        v = number_.value;                                                                                   \
    }

static void path_lexer_skip_sep(struct path_lexer *self);
static float path_raise(float end, float q);
static double path_angle(double ux, double uy, double vx, double vy);
static void path_arc_eval(double t, double cx, double cy, double rx, double ry, double cosine, double sine,
                          double point[2], double slope[2]);

// path.rs:41-44
struct f64_option path_parse_f64_fast(struct slice text) {
    struct f64_size_pair_option scanned =
        num_scan_decimal((struct u8_list){(uint8_t *)text.at, text.length, 0});
    if (!scanned.some || scanned.value.second != text.length)
        return (struct f64_option){};
    return (struct f64_option){true, scanned.value.first};
}

// path.rs:48-55
bool seg_within(struct seg self, float range) {
    switch (self.kind) {
    case SEG_MOVE:
        return fabsf(self.move.x) <= range && fabsf(self.move.y) <= range;
    case SEG_LINE:
        return fabsf(self.line.x) <= range && fabsf(self.line.y) <= range;
    case SEG_CUBIC:
        return fabsf(self.cubic.x1) <= range && fabsf(self.cubic.y1) <= range && fabsf(self.cubic.x2) <= range
               && fabsf(self.cubic.y2) <= range && fabsf(self.cubic.x) <= range
               && fabsf(self.cubic.y) <= range;
    case SEG_CLOSE:
        break;
    }
    return true;
}

// path.rs:68-74
void path_lexer_skip(struct path_lexer *self) {
    while (self->i < self->s.count && is_ascii_space(self->s.at[self->i]))
        self->i++;
}

// path.rs:76-82
// In path data only a number or an arc flag can consume a following comma.
static void path_lexer_skip_sep(struct path_lexer *self) {
    path_lexer_skip(self);
    if (self->i < self->s.count && self->s.at[self->i] == ',') {
        self->i++;
        path_lexer_skip(self);
    }
}

// path.rs:83-89
struct f32_option path_lexer_number(struct path_lexer *self) {
    struct f64_size_pair_option scanned = num_scan_decimal(SUBLIST(self->s, self->i, self->s.count));
    if (!scanned.some)
        return (struct f32_option){};
    float v = (float)scanned.value.first;
    self->i += scanned.value.second;
    path_lexer_skip_sep(self);
    if (!isfinite(v))
        return (struct f32_option){};
    return (struct f32_option){true, v};
}

// path.rs:90-99
struct bool_option path_lexer_flag(struct path_lexer *self) {
    if (self->i >= self->s.count)
        return (struct bool_option){};
    uint8_t c = self->s.at[self->i];
    if (c != '0' && c != '1')
        return (struct bool_option){};
    self->i++;
    path_lexer_skip_sep(self);
    return (struct bool_option){true, c == '1'};
}

// path.rs:100-107
struct u8_option path_lexer_command(struct path_lexer *self) {
    if (self->i >= self->s.count)
        return (struct u8_option){};
    uint8_t c = self->s.at[self->i];
    if (!is_ascii_letter(c))
        return (struct u8_option){};
    self->i++;
    path_lexer_skip(self);
    return (struct u8_option){true, c};
}

// path.rs:133-136
// `d` with no error in it, or `None`: CSS's `path()` refuses the whole
// declaration where an SVG `path` renders up to the error.
struct path_option path_parse_d_whole(struct slice d) {
    struct path_size_list_bool_authored_command_list_tuple parsed = path_parse(d);
    if (parsed.third && parsed.first.value.count)
        return (struct path_option){true, parsed.first};
    return (struct path_option){};
}

// path.rs:140-301
// The path, its commands' ends, whether every byte of `d` was read, and the commands made
// absolute.
struct path_size_list_bool_authored_command_list_tuple path_parse(struct slice d) {
    struct path_lexer lx = {{(uint8_t *)d.at, d.length, 0}, 0};
    path_lexer_skip(&lx);
    struct seg_list out = {};
    uint32_t last_whole = 0;
    float cx = 0, cy = 0;  // current point
    float sx = 0, sy = 0;  // subpath start
    uint8_t last_verb = 0; // the verb of the last control point, 0 for none (S and T)
    struct f32_f32_pair last_ctrl = {};
    bool open = false; // a subpath is started
    uint8_t cmd = 0;   // the previous command, 0 for none
    bool whole = false;
    struct size_list ends = {};
    struct authored_command_list commands = {};
    for (;;) {
        uint8_t c;
        struct u8_option command = path_lexer_command(&lx);
        if (command.some) {
            c = command.value;
        } else if (lx.i == lx.s.count) {
            whole = !slice_ends(slice_trim_end_of(d, TEXT(" \t\n\r\f")), TEXT(","));
            break;
        } else {
            // Remaining input must start an implicit repeat. A repeated move is a line.
            if (cmd == 0 || cmd == 'Z' || cmd == 'z')
                break;
            c = cmd == 'M' ? 'L' : cmd == 'm' ? 'l' : cmd;
        }
        if (!out.count && c != 'M' && c != 'm')
            break;
        bool rel = is_ascii_lower(c);
        float ox = rel ? cx : 0, oy = rel ? cy : 0;
        uint8_t upper = ascii_upper(c);
        if (upper != 'M' && upper != 'Z' && !open) {
            // Drawing after a close continues from the subpath's start.
            PUSH(&out, ((struct seg){SEG_MOVE, .move = {cx, cy}}));
            open = true;
        }
        float args[7] = {};
        uint8_t ctrl_verb = 0;
        struct f32_f32_pair ctrl = {};
        if (upper == 'M') {
            float x, y;
            PATH_NUM(x);
            x += ox;
            PATH_NUM(y);
            y += oy;
            args[0] = x;
            args[1] = y;
            PUSH(&out, ((struct seg){SEG_MOVE, .move = {x, y}}));
            cx = x;
            cy = y;
            sx = x;
            sy = y;
            open = true;
        } else if (upper == 'Z') {
            if (open)
                PUSH(&out, ((struct seg){SEG_CLOSE}));
            cx = sx;
            cy = sy;
            open = false;
        } else if (upper == 'L') {
            float x, y;
            PATH_NUM(x);
            x += ox;
            PATH_NUM(y);
            y += oy;
            args[0] = x;
            args[1] = y;
            PUSH(&out, ((struct seg){SEG_LINE, .line = {x, y}}));
            cx = x;
            cy = y;
        } else if (upper == 'H') {
            float x;
            PATH_NUM(x);
            x += ox;
            args[0] = x;
            PUSH(&out, ((struct seg){SEG_LINE, .line = {x, cy}}));
            cx = x;
        } else if (upper == 'V') {
            float y;
            PATH_NUM(y);
            y += oy;
            args[0] = y;
            PUSH(&out, ((struct seg){SEG_LINE, .line = {cx, y}}));
            cy = y;
        } else if (upper == 'C' || upper == 'S') {
            float x1, y1;
            if (upper == 'C') {
                PATH_NUM(x1);
                x1 += ox;
                PATH_NUM(y1);
                y1 += oy;
            } else if (last_verb == 'C') {
                x1 = path_reflect(cx, last_ctrl.first);
                y1 = path_reflect(cy, last_ctrl.second);
            } else {
                x1 = cx;
                y1 = cy;
            }
            float x2, y2, x, y;
            PATH_NUM(x2);
            x2 += ox;
            PATH_NUM(y2);
            y2 += oy;
            PATH_NUM(x);
            x += ox;
            PATH_NUM(y);
            y += oy;
            if (upper == 'C') {
                args[0] = x1;
                args[1] = y1;
                args[2] = x2;
                args[3] = y2;
                args[4] = x;
                args[5] = y;
            } else {
                args[0] = x2;
                args[1] = y2;
                args[2] = x;
                args[3] = y;
            }
            PUSH(&out, ((struct seg){SEG_CUBIC, .cubic = {x1, y1, x2, y2, x, y}}));
            ctrl_verb = 'C';
            ctrl = (struct f32_f32_pair){x2, y2};
            cx = x;
            cy = y;
        } else if (upper == 'Q' || upper == 'T') {
            float qx, qy;
            if (upper == 'Q') {
                PATH_NUM(qx);
                qx += ox;
                PATH_NUM(qy);
                qy += oy;
            } else if (last_verb == 'Q') {
                qx = path_reflect(cx, last_ctrl.first);
                qy = path_reflect(cy, last_ctrl.second);
            } else {
                qx = cx;
                qy = cy;
            }
            float x, y;
            PATH_NUM(x);
            x += ox;
            PATH_NUM(y);
            y += oy;
            if (upper == 'Q') {
                args[0] = qx;
                args[1] = qy;
                args[2] = x;
                args[3] = y;
            } else {
                args[0] = x;
                args[1] = y;
            }
            PUSH(&out, path_quad(cx, cy, qx, qy, x, y));
            ctrl_verb = 'Q';
            ctrl = (struct f32_f32_pair){qx, qy};
            cx = x;
            cy = y;
        } else if (upper == 'A') {
            float rx, ry, rot;
            PATH_NUM(rx);
            PATH_NUM(ry);
            PATH_NUM(rot);
            struct bool_option large = path_lexer_flag(&lx);
            if (!large.some)
                break;
            struct bool_option sweep = path_lexer_flag(&lx);
            if (!sweep.some)
                break;
            float x, y;
            PATH_NUM(x);
            x += ox;
            PATH_NUM(y);
            y += oy;
            args[0] = rx;
            args[1] = ry;
            args[2] = rot;
            args[3] = large.value ? 1.0f : 0.0f;
            args[4] = sweep.value ? 1.0f : 0.0f;
            args[5] = x;
            args[6] = y;
            path_arc(&out, (struct f32_f32_pair){cx, cy}, rx, ry, rot, large.value, sweep.value,
                     (struct f32_f32_pair){x, y});
            cx = x;
            cy = y;
        } else {
            break;
        }
        // A coordinate `f32` cannot hold is an error.
        if (!path_finite(SUBLIST(out, last_whole, out.count)))
            break;
        last_verb = ctrl_verb;
        last_ctrl = ctrl;
        cmd = c;
        last_whole = out.count;
        struct authored_command command_ = {.verb = upper};
        for (uint32_t k = 0; k < 7; k++)
            command_.args.at[k] = args[k];
        PUSH(&commands, command_);
        PUSH(&ends, last_whole);
    }
    // An error leaves nothing of its command.
    out.count = last_whole;
    return (struct path_size_list_bool_authored_command_list_tuple){(struct path){out}, ends, whole,
                                                                    commands};
}

// path.rs:305-307
// `p` reflected in `c`. In `f64`: twice `c` can be past `f32` where the point is not.
float path_reflect(float c, float p) {
    return (float)(2.0 * (double)c - (double)p);
}

// The `raise` closure of `path_quad`, in `f64`.
static float path_raise(float end, float q) {
    return (float)((double)end + 2.0 / 3.0 * ((double)q - (double)end));
}

// path.rs:312-323
// A quadratic as the cubic that draws it. In `f64`: each control point lies between two of the
// quadratic's points, whose difference can be past `f32`.
struct seg path_quad(float x0, float y0, float qx, float qy, float x, float y) {
    return (struct seg){SEG_CUBIC, .cubic = {path_raise(x0, qx), path_raise(y0, qy), path_raise(x, qx),
                                             path_raise(y, qy), x, y}};
}

// The `angle` closure of `path_arc`: the signed angle from `u` to `v`, in `f64`.
static double path_angle(double ux, double uy, double vx, double vy) {
    double dot = ux * vx + uy * vy;
    double len = sqrt(ux * ux + uy * uy) * sqrt(vx * vx + vy * vy);
    double ratio = dot / len;
    if (ratio < -1.0)
        ratio = -1.0;
    if (ratio > 1.0)
        ratio = 1.0;
    double a = acos(ratio);
    return ux * vy - uy * vx < 0.0 ? -a : a;
}

// The `eval` closure of `path_arc`: the point and the derivative of the ellipse at `t`, in `f64`.
static void path_arc_eval(double t, double cx, double cy, double rx, double ry, double cosine, double sine,
                          double point[2], double slope[2]) {
    double s = sin(t), c = cos(t);
    point[0] = cx + rx * c * cosine - ry * s * sine;
    point[1] = cy + rx * c * sine + ry * s * cosine;
    slope[0] = -rx * s * cosine - ry * c * sine;
    slope[1] = -rx * s * sine + ry * c * cosine;
}

// path.rs:327-431
// An elliptical arc as cubics (SVG 2 Implementation Notes §B.2.4–B.2.5).
void path_arc(struct seg_list *out, struct f32_f32_pair arg1, float rx, float ry, float rotation, bool large,
              bool sweep, struct f32_f32_pair arg7) {
    float x1 = arg1.first, y1 = arg1.second;
    float x2 = arg7.first, y2 = arg7.second;
    if (x1 == x2 && y1 == y2)
        return;
    double radius_x = fabs((double)rx), radius_y = fabs((double)ry);
    if (radius_x == 0.0 || radius_y == 0.0) {
        PUSH(out, ((struct seg){SEG_LINE, .line = {x2, y2}}));
        return;
    }
    double sine = rotation, cosine = 1.0;
    if (rotation != 0.0) {
        double radians = (double)rotation * (M_PI / 180.0);
        sine = sin(radians);
        cosine = cos(radians);
    }
    double x1d = x1, y1d = y1, x2d = x2, y2d = y2;
    double dx = (x1d - x2d) / 2.0;
    double dy = (y1d - y2d) / 2.0;
    double x1p = cosine * dx + sine * dy;
    double y1p = -sine * dx + cosine * dy;
    double lambda = (x1p * x1p) / (radius_x * radius_x) + (y1p * y1p) / (radius_y * radius_y);
    bool far = false;
    if (lambda > 1.0) {
        double s = sqrt(lambda);
        radius_x *= s;
        radius_y *= s;
        double from_origin = fmax(fmax(fmax(fabs(x1d), fabs(y1d)), fabs(x2d)), fabs(y2d));
        far = fmax(radius_x, radius_y) > hypot(dx, dy) + from_origin + SCALED_ARC_LIMIT;
    }
    double num = radius_x * radius_x * radius_y * radius_y - radius_x * radius_x * y1p * y1p
                 - radius_y * radius_y * x1p * x1p;
    num = fmax(num, 0.0);
    double den = radius_x * radius_x * y1p * y1p + radius_y * radius_y * x1p * x1p;
    double coef = den == 0.0 ? 0.0 : sqrt(num / den);
    if (large == sweep)
        coef = -coef;
    double cxp = coef * radius_x * y1p / radius_y;
    double cyp = -coef * radius_y * x1p / radius_x;
    double cx = cosine * cxp - sine * cyp + (x1d + x2d) / 2.0;
    double cy = sine * cxp + cosine * cyp + (y1d + y2d) / 2.0;
    double ux = (x1p - cxp) / radius_x;
    double uy = (y1p - cyp) / radius_y;
    double vx = (-x1p - cxp) / radius_x;
    double vy = (-y1p - cyp) / radius_y;
    double theta1 = path_angle(1.0, 0.0, ux, uy);
    double delta = fmod(path_angle(ux, uy, vx, vy), 2.0 * M_PI);
    if (!sweep && delta > 0.0)
        delta -= 2.0 * M_PI;
    else if (sweep && delta < 0.0)
        delta += 2.0 * M_PI;
    size_t pieces = (size_t)fmax(ceil(fabs(delta) / M_PI_2), 1.0);
    double step = delta / (double)pieces;
    double k = 4.0 / 3.0 * tan(step / 4.0);
    uint32_t first = out->count;
    double t = theta1;
    double p0[2], d0[2], p3[2], d3[2];
    path_arc_eval(t, cx, cy, radius_x, radius_y, cosine, sine, p0, d0);
    for (size_t i = 0; i < pieces; i++) {
        double t2 = t + step;
        path_arc_eval(t2, cx, cy, radius_x, radius_y, cosine, sine, p3, d3);
        double end_x = i + 1 == pieces ? x2d : p3[0];
        double end_y = i + 1 == pieces ? y2d : p3[1];
        PUSH(out, ((struct seg){SEG_CUBIC, .cubic = {(float)(p0[0] + k * d0[0]), (float)(p0[1] + k * d0[1]),
                                                     (float)(p3[0] - k * d3[0]), (float)(p3[1] - k * d3[1]),
                                                     (float)end_x, (float)end_y}}));
        p0[0] = p3[0];
        p0[1] = p3[1];
        d0[0] = d3[0];
        d0[1] = d3[1];
        t = t2;
    }
    float limit = (float)SCALED_ARC_LIMIT;
    if (far) {
        bool inside = true;
        for (uint32_t i = first; i < out->count && inside; i++)
            inside = seg_within(out->at[i], limit);
        if (!inside) {
            out->count = first;
            PUSH(out, ((struct seg){SEG_LINE, .line = {x2, y2}}));
        }
    }
}

// path.rs:452-454
bool path_finite(struct seg_list segments) {
    for (uint32_t i = 0; i < segments.count; i++)
        if (!seg_within(segments.at[i], FLT_MAX))
            return false;
    return true;
}
