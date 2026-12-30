// color/src/mix.rs
#include "color.h"

// Rust's `consts::PI`, which `to_radians` and `to_degrees` multiply by.
#define MIX_PI 3.14159265358979323846

// Rust does not fuse a multiply with an add; C may, unless told not to.
#if defined(__clang__)
#pragma clang fp contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#define HALF_TURN_ROUNDING 1e-6
const struct interpolation INTERPOLATION_OKLAB = {.space = MIX_SPACE_OKLAB, .hue = HUE_METHOD_SHORTER};

static bool mix_space_is_polar(enum mix_space self);
static size_t mix_space_hue_index(enum mix_space self);
static struct f64_f64_f64_f64_tuple mix_rgb_extrema_hue(struct f64_x3 arg0);
static struct f64_x3_f64_pair mix_rgb_to_hsl_with_chroma(struct f64_x3 rgb);
static struct f64_x3_f64_pair mix_rgb_to_hwb_with_chroma(struct f64_x3 rgb);
static struct f64_x3 map_x3(struct f64_x3 v, double (*f)(double));
static struct f64_x3 x3_of_triple(struct f64_f64_f64_triple t);
static double a98_encode(double c);
static double prophoto_encode(double c);
static struct f64_x3 linear_srgb_of(enum space space, struct f64_x3 c);
static struct f64_x3 endpoint_srgb(const struct wide *w);

// mix.rs:55-84
struct interpolation_size_pair_option interpolation_parse(struct slice_list words) {
    if (!words.count || !slice_equal_ignore_case(words.at[0], TEXT("in")))
        return (struct interpolation_size_pair_option){};
    if (words.count < 2)
        return (struct interpolation_size_pair_option){};
    struct mix_space_option space = mix_space_from_name(words.at[1]);
    if (!space.some)
        return (struct interpolation_size_pair_option){};
    bool polar = mix_space_is_polar(space.value);
    enum hue_method hue = HUE_METHOD_SHORTER;
    size_t taken = 2;
    if (words.count >= 4 && polar && slice_equal_ignore_case(words.at[3], TEXT("hue"))) {
        struct slice method = words.at[2];
        if (slice_equal_ignore_case(method, TEXT("shorter")))
            hue = HUE_METHOD_SHORTER;
        else if (slice_equal_ignore_case(method, TEXT("longer")))
            hue = HUE_METHOD_LONGER;
        else if (slice_equal_ignore_case(method, TEXT("increasing")))
            hue = HUE_METHOD_INCREASING;
        else if (slice_equal_ignore_case(method, TEXT("decreasing")))
            hue = HUE_METHOD_DECREASING;
        else
            return (struct interpolation_size_pair_option){};
        taken = 4;
    }
    return (struct interpolation_size_pair_option){true, {{space.value, hue}, taken}};
}

// mix.rs:120-139
struct mix_space_option mix_space_from_name(struct slice name) {
    struct slice key = slice_ascii_lower(name);
    if (slice_is(key, "srgb"))
        return (struct mix_space_option){true, MIX_SPACE_SRGB};
    if (slice_is(key, "srgb-linear"))
        return (struct mix_space_option){true, MIX_SPACE_SRGB_LINEAR};
    if (slice_is(key, "display-p3"))
        return (struct mix_space_option){true, MIX_SPACE_DISPLAY_P3};
    if (slice_is(key, "display-p3-linear"))
        return (struct mix_space_option){true, MIX_SPACE_DISPLAY_P3_LINEAR};
    if (slice_is(key, "a98-rgb"))
        return (struct mix_space_option){true, MIX_SPACE_A98_RGB};
    if (slice_is(key, "prophoto-rgb"))
        return (struct mix_space_option){true, MIX_SPACE_PROPHOTO_RGB};
    if (slice_is(key, "rec2020"))
        return (struct mix_space_option){true, MIX_SPACE_REC2020};
    if (slice_is(key, "lab"))
        return (struct mix_space_option){true, MIX_SPACE_LAB};
    if (slice_is(key, "oklab"))
        return (struct mix_space_option){true, MIX_SPACE_OKLAB};
    if (slice_in(key, "xyz", "xyz-d65"))
        return (struct mix_space_option){true, MIX_SPACE_XYZ_D65};
    if (slice_is(key, "xyz-d50"))
        return (struct mix_space_option){true, MIX_SPACE_XYZ_D50};
    if (slice_is(key, "hsl"))
        return (struct mix_space_option){true, MIX_SPACE_HSL};
    if (slice_is(key, "hwb"))
        return (struct mix_space_option){true, MIX_SPACE_HWB};
    if (slice_is(key, "lch"))
        return (struct mix_space_option){true, MIX_SPACE_LCH};
    if (slice_is(key, "oklch"))
        return (struct mix_space_option){true, MIX_SPACE_OKLCH};
    return (struct mix_space_option){};
}

// mix.rs:141-146
static bool mix_space_is_polar(enum mix_space self) {
    return self == MIX_SPACE_HSL || self == MIX_SPACE_HWB || self == MIX_SPACE_LCH || self == MIX_SPACE_OKLCH;
}

// mix.rs:149-167
enum space mix_space_own(enum mix_space self) {
    switch (self) {
    case MIX_SPACE_SRGB:
        return SPACE_SRGB;
    case MIX_SPACE_SRGB_LINEAR:
        return SPACE_SRGB_LINEAR;
    case MIX_SPACE_DISPLAY_P3:
        return SPACE_DISPLAY_P3;
    case MIX_SPACE_DISPLAY_P3_LINEAR:
        return SPACE_DISPLAY_P3_LINEAR;
    case MIX_SPACE_A98_RGB:
        return SPACE_A98_RGB;
    case MIX_SPACE_PROPHOTO_RGB:
        return SPACE_PROPHOTO_RGB;
    case MIX_SPACE_REC2020:
        return SPACE_REC2020;
    case MIX_SPACE_LAB:
        return SPACE_LAB;
    case MIX_SPACE_OKLAB:
        return SPACE_OKLAB;
    case MIX_SPACE_XYZ_D50:
        return SPACE_XYZ_D50;
    case MIX_SPACE_XYZ_D65:
        return SPACE_XYZ_D65;
    case MIX_SPACE_LCH:
        return SPACE_LCH;
    case MIX_SPACE_OKLCH:
        return SPACE_OKLCH;
    case MIX_SPACE_HSL:
        return SPACE_HSL;
    case MIX_SPACE_HWB:
        return SPACE_HWB;
    }
    UNREACHABLE("every mix space has its own space");
}

// mix.rs:169-174
static size_t mix_space_hue_index(enum mix_space self) {
    return self == MIX_SPACE_HSL || self == MIX_SPACE_HWB ? 0 : 2;
}

// mix.rs:177-205
struct f64_x3 mix_space_from_linear_srgb(enum mix_space self, struct f64_x3 v) {
    switch (self) {
    case MIX_SPACE_SRGB:
        return map_x3(v, color_linear_to_srgb);
    case MIX_SPACE_SRGB_LINEAR:
        return v;
    case MIX_SPACE_DISPLAY_P3:
        return map_x3(color_mul_srgb_to_p3(v), color_linear_to_srgb);
    case MIX_SPACE_DISPLAY_P3_LINEAR:
        return color_mul_srgb_to_p3(v);
    case MIX_SPACE_A98_RGB:
        return map_x3(color_mul_srgb_to_a98(v), a98_encode);
    case MIX_SPACE_PROPHOTO_RGB:
        return map_x3(color_mul_srgb_to_prophoto(v), prophoto_encode);
    case MIX_SPACE_REC2020:
        return map_x3(color_mul_srgb_to_rec2020(v), color_linear_to_rec2020);
    case MIX_SPACE_XYZ_D65:
        return color_to_xyz65_from_srgb(v);
    case MIX_SPACE_XYZ_D50:
        return color_mul_srgb_to_xyz_d50(v);
    case MIX_SPACE_LAB:
        return color_xyz_d50_to_lab(color_mul_srgb_to_xyz_d50(v));
    case MIX_SPACE_LCH:
        return mix_polar(color_xyz_d50_to_lab(color_mul_srgb_to_xyz_d50(v)));
    case MIX_SPACE_OKLAB:
        return color_linear_to_oklab(v);
    case MIX_SPACE_OKLCH:
        return mix_polar(color_linear_to_oklab(v));
    case MIX_SPACE_HSL:
        return mix_rgb_to_hsl_with_chroma(map_x3(v, color_linear_to_srgb)).first;
    case MIX_SPACE_HWB:
        return mix_rgb_to_hwb_with_chroma(map_x3(v, color_linear_to_srgb)).first;
    }
    UNREACHABLE("every mix space converts from linear sRGB");
}

// mix.rs:208-233
struct f64_x3 mix_space_to_linear_srgb(enum mix_space self, struct f64_x3 c) {
    switch (self) {
    case MIX_SPACE_SRGB:
        return map_x3(c, color_srgb_to_linear);
    case MIX_SPACE_SRGB_LINEAR:
        return c;
    case MIX_SPACE_DISPLAY_P3:
        return linear_srgb_of(SPACE_DISPLAY_P3, c);
    case MIX_SPACE_DISPLAY_P3_LINEAR:
        return linear_srgb_of(SPACE_DISPLAY_P3_LINEAR, c);
    case MIX_SPACE_A98_RGB:
        return linear_srgb_of(SPACE_A98_RGB, c);
    case MIX_SPACE_PROPHOTO_RGB:
        return linear_srgb_of(SPACE_PROPHOTO_RGB, c);
    case MIX_SPACE_REC2020:
        return linear_srgb_of(SPACE_REC2020, c);
    case MIX_SPACE_XYZ_D65:
        return linear_srgb_of(SPACE_XYZ_D65, c);
    case MIX_SPACE_XYZ_D50:
        return linear_srgb_of(SPACE_XYZ_D50, c);
    case MIX_SPACE_LAB:
        return linear_srgb_of(SPACE_LAB, c);
    case MIX_SPACE_LCH:
        return linear_srgb_of(SPACE_LCH, c);
    case MIX_SPACE_OKLAB:
        return linear_srgb_of(SPACE_OKLAB, c);
    case MIX_SPACE_OKLCH:
        return linear_srgb_of(SPACE_OKLCH, c);
    case MIX_SPACE_HSL:
        return map_x3(x3_of_triple(legacy_hsl(c.at[0], c.at[1] / 100.0, c.at[2] / 100.0)),
                      color_srgb_to_linear);
    case MIX_SPACE_HWB:
        return map_x3(x3_of_triple(legacy_hwb(c.at[0], c.at[1] / 100.0, c.at[2] / 100.0)),
                      color_srgb_to_linear);
    }
    UNREACHABLE("every mix space converts to linear sRGB");
}

// mix.rs:237-240
struct f64_x3 mix_polar(struct f64_x3 arg0) {
    double l = arg0.at[0], a = arg0.at[1], b = arg0.at[2];
    double h = color_wrap(atan2(b, a) * (180.0 / MIX_PI), 360.0);
    return (struct f64_x3){{l, sqrt(a * a + b * b), h}};
}

// mix.rs:243-257
static struct f64_f64_f64_f64_tuple mix_rgb_extrema_hue(struct f64_x3 arg0) {
    double r = arg0.at[0], g = arg0.at[1], b = arg0.at[2];
    double max = fmax(fmax(r, g), b);
    double min = fmin(fmin(r, g), b);
    double d = max - min;
    double h = 0.0;
    if (d == 0.0) {
        h = 0.0;
    } else if (max == r) {
        h = 60.0 * color_wrap((g - b) / d, 6.0);
    } else if (max == g) {
        h = 60.0 * ((b - r) / d + 2.0);
    } else {
        h = 60.0 * ((r - g) / d + 4.0);
    }
    return (struct f64_f64_f64_f64_tuple){min, max, d, h};
}

// mix.rs:259-277
static struct f64_x3_f64_pair mix_rgb_to_hsl_with_chroma(struct f64_x3 rgb) {
    struct f64_f64_f64_f64_tuple e = mix_rgb_extrema_hue(rgb);
    double min = e.first, max = e.second, d = e.third, h = e.fourth;
    double l = (max + min) * 0.5;
    // Zero at black and white, and where rounding cannot tell them apart.
    double span = 1.0 - fabs(2.0 * l - 1.0);
    double s = d == 0.0 || span == 0.0 ? 0.0 : d / span;
    // A lightness outside 0 to 1 gives a negative saturation: the opposite
    // hue with a positive one is the same colour (CSS Color 4 §7.2).
    struct f64_x3 out = {{h, s * 100.0, l * 100.0}};
    if (s < 0.0)
        out = (struct f64_x3){{color_wrap(h + 180.0, 360.0), -s * 100.0, l * 100.0}};
    return (struct f64_x3_f64_pair){out, d};
}

// mix.rs:279-282
static struct f64_x3_f64_pair mix_rgb_to_hwb_with_chroma(struct f64_x3 rgb) {
    struct f64_f64_f64_f64_tuple e = mix_rgb_extrema_hue(rgb);
    struct f64_x3 out = {{e.fourth, e.first * 100.0, (1.0 - e.second) * 100.0}};
    return (struct f64_x3_f64_pair){out, e.third};
}

// mix.rs:302-312
struct mix_kind_x3 mix_kinds(enum space space) {
    switch (space) {
    case SPACE_LAB:
    case SPACE_OKLAB:
        return (struct mix_kind_x3){{MIX_KIND_LIGHTNESS, MIX_KIND_OPPOSITE_A, MIX_KIND_OPPOSITE_B}};
    case SPACE_LCH:
    case SPACE_OKLCH:
        return (struct mix_kind_x3){{MIX_KIND_LIGHTNESS, MIX_KIND_COLORFULNESS, MIX_KIND_HUE}};
    case SPACE_HSL:
        return (struct mix_kind_x3){{MIX_KIND_HUE, MIX_KIND_COLORFULNESS, MIX_KIND_LIGHTNESS}};
    case SPACE_HWB:
        return (struct mix_kind_x3){{MIX_KIND_HUE, MIX_KIND_WHITENESS, MIX_KIND_BLACKNESS}};
    // The RGB spaces, and XYZ, whose x, y and z are reds, greens and blues.
    default:
        return (struct mix_kind_x3){{MIX_KIND_RED, MIX_KIND_GREEN, MIX_KIND_BLUE}};
    }
}

// mix.rs:342-406
struct mix_end mix_endpoint(const struct wide *w, enum mix_space space) {
    bool written = mix_space_own(space) == w->space;
    struct f64_x3 c = w->c;
    bool has_srgb_chroma = false;
    double srgb_chroma = 0.0;
    if (!written) {
        if ((w->space == SPACE_OKLAB && space == MIX_SPACE_OKLCH)
            || (w->space == SPACE_LAB && space == MIX_SPACE_LCH)) {
            c = mix_polar(w->c);
        } else if ((w->space == SPACE_OKLCH && space == MIX_SPACE_OKLAB)
                   || (w->space == SPACE_LCH && space == MIX_SPACE_LAB)) {
            double h = w->c.at[2] * (MIX_PI / 180.0);
            c = (struct f64_x3){{w->c.at[0], w->c.at[1] * cos(h), w->c.at[1] * sin(h)}};
        } else if (space == MIX_SPACE_SRGB) {
            c = endpoint_srgb(w);
        } else if (space == MIX_SPACE_HSL || space == MIX_SPACE_HWB) {
            struct f64_x3_f64_pair converted = space == MIX_SPACE_HSL
                                                   ? mix_rgb_to_hsl_with_chroma(endpoint_srgb(w))
                                                   : mix_rgb_to_hwb_with_chroma(endpoint_srgb(w));
            c = converted.first;
            srgb_chroma = converted.second;
            has_srgb_chroma = true;
        } else {
            c = mix_space_from_linear_srgb(space, wide_linear_srgb(w));
        }
    }
    struct bool_x4 missing = {};
    missing.at[3] = w->missing.at[3];
    if (written) {
        for (size_t i = 0; i < 3; i++)
            missing.at[i] = w->missing.at[i];
    } else if (w->missing.at[0] || w->missing.at[1] || w->missing.at[2]) {
        struct mix_kind_x3 from = mix_kinds(w->space);
        struct mix_kind_x3 to = mix_kinds(mix_space_own(space));
        for (size_t k = 0; k < 3; k++) {
            missing.at[k] = false;
            for (size_t i = 0; i < 3; i++)
                if (w->missing.at[i] && from.at[i] == to.at[k])
                    missing.at[k] = true;
        }
    }
    // A written hue acts as normal even on a gray (§4.4.1); only the hue a
    // conversion gives an achromatic colour is powerless, so missing.
    if (mix_space_is_polar(space) && !written) {
        double chroma = has_srgb_chroma ? srgb_chroma : c.at[1];
        if (fabs(chroma) < 1e-6)
            missing.at[mix_space_hue_index(space)] = true;
    }
    return (struct mix_end){c, w->alpha, missing, written};
}

// mix.rs:416-430
double mix_hue_arc(double h1, double h2, enum hue_method method, bool written) {
    double d = h2 - h1;
    if (!written && fabs(fabs(d) - 180.0) < HALF_TURN_ROUNDING)
        d = copysign(180.0, d);
    switch (method) {
    case HUE_METHOD_SHORTER:
        if (d > 180.0)
            return h2 - 360.0;
        if (d < -180.0)
            return h2 + 360.0;
        break;
    case HUE_METHOD_LONGER:
        if (d > 0.0 && d < 180.0)
            return h2 - 360.0;
        if (d > -180.0 && d <= 0.0)
            return h2 + 360.0;
        break;
    case HUE_METHOD_INCREASING:
        if (d < 0.0)
            return h2 + 360.0;
        break;
    case HUE_METHOD_DECREASING:
        if (d > 0.0)
            return h2 - 360.0;
        break;
    }
    return h2;
}

// mix.rs:435-438
struct f64_x3_f64_pair mix(const struct wide *a, const struct wide *b, double t, struct interpolation how) {
    struct wide w = mix_interpolate(a, b, t, how);
    return (struct f64_x3_f64_pair){mix_space_to_linear_srgb(how.space, w.c), w.alpha};
}

// mix.rs:442-498
struct wide mix_interpolate(const struct wide *a, const struct wide *b, double t, struct interpolation how) {
    enum mix_space space = how.space;
    struct mix_end ea = mix_endpoint(a, space), eb = mix_endpoint(b, space);
    for (size_t i = 0; i < 4; i++) {
        double *va = i < 3 ? &ea.c.at[i] : &ea.alpha;
        double *vb = i < 3 ? &eb.c.at[i] : &eb.alpha;
        if (ea.missing.at[i] && !eb.missing.at[i]) {
            *va = *vb;
        } else if (!ea.missing.at[i] && eb.missing.at[i]) {
            *vb = *va;
        } else if (ea.missing.at[i] && eb.missing.at[i]) {
            // Missing from both, it stays missing, which is 0, whatever a
            // conversion made of it.
            *va = 0.0;
            *vb = 0.0;
        }
    }
    struct bool_x4 missing = {};
    for (size_t i = 0; i < 4; i++)
        missing.at[i] = ea.missing.at[i] && eb.missing.at[i];
    bool polar = mix_space_is_polar(space);
    size_t hi = mix_space_hue_index(space);
    if (polar && !missing.at[hi])
        eb.c.at[hi] = mix_hue_arc(ea.c.at[hi], eb.c.at[hi], how.hue, ea.written && eb.written);
    // A missing alpha premultiplies nothing (§12.3).
    struct f64_x3 c = {};
    double alpha = 0.0;
    if (missing.at[3] || (ea.alpha == 1.0 && eb.alpha == 1.0)) {
        for (size_t i = 0; i < 3; i++)
            c.at[i] = ea.c.at[i] + (eb.c.at[i] - ea.c.at[i]) * t;
        if (polar)
            c.at[hi] = color_wrap(c.at[hi], 360.0);
        alpha = ea.alpha;
    } else {
        alpha = ea.alpha + (eb.alpha - ea.alpha) * t;
        for (size_t i = 0; i < 3; i++) {
            if (polar && i == hi) {
                c.at[i] = color_wrap(ea.c.at[i] + (eb.c.at[i] - ea.c.at[i]) * t, 360.0);
            } else {
                double pa = ea.c.at[i] * ea.alpha;
                double pb = eb.c.at[i] * eb.alpha;
                double v = pa + (pb - pa) * t;
                c.at[i] = alpha > 0.0 ? v / alpha : v;
            }
        }
    }
    return (struct wide){mix_space_own(space), c, alpha, missing};
}

static struct f64_x3 map_x3(struct f64_x3 v, double (*f)(double)) {
    return (struct f64_x3){{f(v.at[0]), f(v.at[1]), f(v.at[2])}};
}

static struct f64_x3 x3_of_triple(struct f64_f64_f64_triple t) {
    return (struct f64_x3){{t.first, t.second, t.third}};
}

// The encodings of A98 RGB and ProPhoto RGB, extended to negatives: the sign is kept.
static double a98_encode(double c) {
    return copysign(pow(fabs(c), 256.0 / 563.0), c);
}

static double prophoto_encode(double c) {
    double a = fabs(c);
    return copysign(a < 1.0 / 512.0 ? a * 16.0 : pow(a, 1.0 / 1.8), c);
}

static struct f64_x3 linear_srgb_of(enum space space, struct f64_x3 c) {
    struct wide w = wide_new(space, c, 1.0);
    return wide_linear_srgb(&w);
}

// The end's components as sRGB, which a hue or a chroma is read from.
static struct f64_x3 endpoint_srgb(const struct wide *w) {
    switch (w->space) {
    case SPACE_SRGB:
        return w->c;
    case SPACE_HSL:
        return x3_of_triple(legacy_hsl(w->c.at[0], w->c.at[1] / 100.0, w->c.at[2] / 100.0));
    case SPACE_HWB:
        return x3_of_triple(legacy_hwb(w->c.at[0], w->c.at[1] / 100.0, w->c.at[2] / 100.0));
    default:
        return map_x3(wide_linear_srgb(w), color_linear_to_srgb);
    }
}
