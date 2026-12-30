// color/src/lib.rs
#include "color.h"

static const struct f64_x3_x3 XYZ_TO_SRGB = {{
    {{3.2409699419045226, -1.537383177570094, -0.4986107602930034}},
    {{-0.9692436362808796, 1.8759675015077202, 0.04155505740717559}},
    {{0.05563007969699366, -0.20397695888897652, 1.0569715142428786}},
}};
static const struct f64_x3_x3 D50_TO_D65 = {{
    {{0.955473421488075, -0.02309845494876471, 0.06325924320057072}},
    {{-0.0283697093338637, 1.0099953980813041, 0.021041441191917323}},
    {{0.012314014864481998, -0.020507649298898964, 1.330365926242124}},
}};
static const struct f64_x3_x3 D65_TO_D50 = {{
    {{1.0479297925449969, 0.022946870601609652, -0.05019226628920524}},
    {{0.02962780877005599, 0.9904344267538799, -0.017073799063418826}},
    {{-0.009243040646204504, 0.015055191490298152, 0.7518742814281371}},
}};

static struct rgba8 color_encode8(struct f64_x3 linear, double a);
static double color_rec2020_to_linear(double c);
static struct f64_x3 color_lab_to_xyz_d50(double l, double a, double b);
static struct f64_x3 color_oklab_to_linear(double l, double a, double b);
static struct f64_x3_x3 color_matmul(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b);
static struct f64_x3_x3 color_inv3(const struct f64_x3_x3 *m);
static struct f64_x3 color_map(struct f64_x3 v, double (*f)(double));
static struct f64_x3 color_mul_with(struct f64_x3_x3 (*matrix)(void), struct f64_x3 v);
static double color_radians(double degrees);
static double color_a98_to_linear(double c);
static double color_prophoto_to_linear(double c);
static double color_pq_signal(double e);
static double color_hlg_signal(double e);
static double color_pq_encode(double l);
static double color_hlg_encode(double l);
static double color_lab_f(double v);
static struct f64_x3_x3 color_srgb_to_xyz(void);
static struct f64_x3_x3 color_xyz_to_p3(void);
static struct f64_x3_x3 color_xyz_to_a98(void);
static struct f64_x3_x3 color_xyz_d50_to_prophoto(void);
static struct f64_x3_x3 color_xyz_to_rec2020(void);
static struct f64_x3_x3 color_p3_to_srgb(void);
static struct f64_x3_x3 color_a98_to_srgb(void);
static struct f64_x3_x3 color_xyz_d50_to_srgb(void);
static struct f64_x3_x3 color_prophoto_to_srgb(void);
static struct f64_x3_x3 color_rec2020_to_srgb(void);
static struct f64_x3_x3 color_srgb_to_p3(void);
static struct f64_x3_x3 color_srgb_to_a98(void);
static struct f64_x3_x3 color_srgb_to_xyz_d50(void);
static struct f64_x3_x3 color_srgb_to_prophoto(void);
static struct f64_x3_x3 color_srgb_to_rec2020(void);

// lib.rs:523-571
struct f64_x3 wide_linear_srgb(const struct wide *self) {
    struct f64_x3 v = self->c;
    switch (self->space) {
    case SPACE_SRGB:
        return color_map(v, color_srgb_to_linear);
    case SPACE_SRGB_LINEAR:
        return v;
    case SPACE_DISPLAY_P3:
        return color_mul_with(color_p3_to_srgb, color_map(v, color_srgb_to_linear));
    case SPACE_DISPLAY_P3_LINEAR:
        return color_mul_with(color_p3_to_srgb, v);
    case SPACE_A98_RGB:
        return color_mul_with(color_a98_to_srgb, color_map(v, color_a98_to_linear));
    case SPACE_PROPHOTO_RGB:
        return color_mul_with(color_prophoto_to_srgb, color_map(v, color_prophoto_to_linear));
    case SPACE_REC2020:
        return color_mul_with(color_rec2020_to_srgb, color_map(v, color_rec2020_to_linear));
    case SPACE_XYZ_D50:
        return color_mul_with(color_xyz_d50_to_srgb, v);
    case SPACE_XYZ_D65:
        return color_mul(&XYZ_TO_SRGB, v);
    case SPACE_LAB:
        return color_mul_with(color_xyz_d50_to_srgb, color_lab_to_xyz_d50(v.at[0], v.at[1], v.at[2]));
    case SPACE_LCH: {
        double h = color_radians(v.at[2]);
        return color_mul_with(color_xyz_d50_to_srgb,
                              color_lab_to_xyz_d50(v.at[0], v.at[1] * cos(h), v.at[1] * sin(h)));
    }
    case SPACE_OKLAB:
        return color_oklab_to_linear(v.at[0], v.at[1], v.at[2]);
    case SPACE_HSL:
        return mix_space_to_linear_srgb(MIX_SPACE_HSL, v);
    case SPACE_HWB:
        return mix_space_to_linear_srgb(MIX_SPACE_HWB, v);
    case SPACE_OKLCH: {
        double h = color_radians(v.at[2]);
        return color_oklab_to_linear(v.at[0], v.at[1] * cos(h), v.at[1] * sin(h));
    }
    case SPACE_REC2100_PQ:
        return color_mul_with(color_rec2020_to_srgb, color_map(v, color_pq_signal));
    case SPACE_REC2100_HLG:
        return color_mul_with(color_rec2020_to_srgb, color_map(v, color_hlg_signal));
    case SPACE_REC2100_LINEAR:
        return color_mul_with(color_rec2020_to_srgb, v);
    }
    UNREACHABLE("every space is matched");
}

// lib.rs:581-583
struct rgba8 wide_srgb8(const struct wide *self) {
    return color_encode8(wide_linear_srgb(self), color_quantized(self->alpha));
}

// lib.rs:592-599
double color_wrap(double v, double by) {
    double r = fmod(v, by);
    if (r < 0.0)
        return r + by;
    return r;
}

// lib.rs:601-603
double color_quantized(double alpha) {
    return round(alpha * 255.0) / 255.0;
}

// lib.rs:607-615
uint8_t color_encode8_channel(double c) {
    size_t lo = 0;
    for (size_t stride = 128; stride > 0; stride /= 2)
        if (c >= SRGB8_ENCODE_STEPS.at[lo + stride - 1])
            lo += stride;
    return (uint8_t)lo;
}

// lib.rs:618-625
// Linear components, sRGB-encoded and clipped to 8 bits.
static struct rgba8 color_encode8(struct f64_x3 linear, double a) {
    return (struct rgba8){
        .r = color_encode8_channel(linear.at[0]),
        .g = color_encode8_channel(linear.at[1]),
        .b = color_encode8_channel(linear.at[2]),
        .a = a,
    };
}

// lib.rs:709-715
struct f64_x3 color_mul(const struct f64_x3_x3 *m, struct f64_x3 v) {
    return (struct f64_x3){{
        m->at[0].at[0] * v.at[0] + m->at[0].at[1] * v.at[1] + m->at[0].at[2] * v.at[2],
        m->at[1].at[0] * v.at[0] + m->at[1].at[1] * v.at[1] + m->at[1].at[2] * v.at[2],
        m->at[2].at[0] * v.at[0] + m->at[2].at[1] * v.at[1] + m->at[2].at[2] * v.at[2],
    }};
}

// lib.rs:718-726
double color_srgb_to_linear(double c) {
    double a = fabs(c);
    double v = a <= 0.04045 ? a / 12.92 : pow((a + 0.055) / 1.055, 2.4);
    return copysign(v, c);
}

// lib.rs:729-737
double color_linear_to_srgb(double c) {
    double a = fabs(c);
    double v = a <= 0.0031308 ? 12.92 * a : 1.055 * pow(a, 1.0 / 2.4) - 0.055;
    return copysign(v, c);
}

// lib.rs:740-750
// BT.2020's inverse OETF (CSS Color 4 sample code).
static double color_rec2020_to_linear(double c) {
    const double ALPHA = 1.09929682680944;
    const double BETA = 0.018053968510807;
    double a = fabs(c);
    double v = a < BETA * 4.5 ? a / 4.5 : pow((a + ALPHA - 1.0) / ALPHA, 1.0 / 0.45);
    return copysign(v, c);
}

// lib.rs:753-762
double color_pq_nits(double e) {
    const double m1 = 2610.0 / 16384.0;
    const double m2 = 2523.0 / 4096.0 * 128.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = 2413.0 / 4096.0 * 32.0;
    const double c3 = 2392.0 / 4096.0 * 32.0;
    double p = pow(fmax(e, 0.0), 1.0 / m2);
    return 10000.0 * pow(fmax(p - c1, 0.0) / (c2 - c3 * p), 1.0 / m1);
}

// lib.rs:767-794
struct f64_x3_option color_rec2100_from_linear_srgb(enum space space, struct f64_x3 v) {
    struct f64_x3_x3 m = color_srgb_to_rec2020();
    struct f64_x3 linear = color_mul(&m, v);
    switch (space) {
    case SPACE_REC2100_LINEAR:
        return (struct f64_x3_option){true, linear};
    case SPACE_REC2100_PQ:
        return (struct f64_x3_option){true, color_map(linear, color_pq_encode)};
    case SPACE_REC2100_HLG:
        return (struct f64_x3_option){true, color_map(linear, color_hlg_encode)};
    default:
        return (struct f64_x3_option){};
    }
}

// lib.rs:797-804
double color_hlg_linear(double e) {
    const double a = 0.17883277;
    const double b = 0.28466892;
    const double c = 0.55991073;
    if (e <= 0.5)
        return e * e / 3.0;
    return (exp((e - c) / a) + b) / 12.0;
}

// lib.rs:806-808
double color_cube(double v) {
    return v * v * v;
}

// lib.rs:810-828
static struct f64_x3 color_lab_to_xyz_d50(double l, double a, double b) {
    const double K = 24389.0 / 27.0;
    const double E = 216.0 / 24389.0;
    double f1 = (l + 16.0) / 116.0;
    double f0 = a / 500.0 + f1;
    double f2 = f1 - b / 200.0;
    double x = color_cube(f0) > E ? color_cube(f0) : (116.0 * f0 - 16.0) / K;
    double y = l > K * E ? color_cube(f1) : l / K;
    double z = color_cube(f2) > E ? color_cube(f2) : (116.0 * f2 - 16.0) / K;
    return (struct f64_x3){{x * 0.3457 / 0.3585, y, z * (1.0 - 0.3457 - 0.3585) / 0.3585}};
}

// lib.rs:830-839
static struct f64_x3 color_oklab_to_linear(double l, double a, double b) {
    double l_ = color_cube(l + 0.3963377774 * a + 0.2158037573 * b);
    double m_ = color_cube(l - 0.1055613458 * a - 0.0638541728 * b);
    double s_ = color_cube(l - 0.0894841775 * a - 1.2914855480 * b);
    return (struct f64_x3){{
        4.0767416621 * l_ - 3.3077115913 * m_ + 0.2309699292 * s_,
        -1.2684380046 * l_ + 2.6097574011 * m_ - 0.3413193965 * s_,
        -0.0041960863 * l_ - 0.7034186147 * m_ + 1.7076147010 * s_,
    }};
}

// lib.rs:859-871
static struct f64_x3_x3 color_matmul(const struct f64_x3_x3 *a, const struct f64_x3_x3 *b) {
    struct f64_x3_x3 out = {};
    for (uint32_t r = 0; r < 3; r++)
        for (uint32_t c = 0; c < 3; c++)
            out.at[r].at[c] = a->at[r].at[0] * b->at[0].at[c] + a->at[r].at[1] * b->at[1].at[c]
                              + a->at[r].at[2] * b->at[2].at[c];
    return out;
}

// lib.rs:873-873
static struct f64_x3_x3 color_srgb_to_xyz(void) {
    return color_inv3(&XYZ_TO_SRGB);
}

// lib.rs:874-874
static struct f64_x3_x3 color_xyz_to_p3(void) {
    return color_inv3(&P3_TO_XYZ);
}

// lib.rs:875-875
static struct f64_x3_x3 color_xyz_to_a98(void) {
    return color_inv3(&A98_TO_XYZ);
}

// lib.rs:876-876
static struct f64_x3_x3 color_xyz_d50_to_prophoto(void) {
    return color_inv3(&PROPHOTO_TO_XYZ_D50);
}

// lib.rs:877-877
static struct f64_x3_x3 color_xyz_to_rec2020(void) {
    return color_inv3(&REC2020_TO_XYZ);
}

// lib.rs:879-879
static struct f64_x3_x3 color_p3_to_srgb(void) {
    return color_matmul(&XYZ_TO_SRGB, &P3_TO_XYZ);
}

// lib.rs:880-880
static struct f64_x3_x3 color_a98_to_srgb(void) {
    return color_matmul(&XYZ_TO_SRGB, &A98_TO_XYZ);
}

// lib.rs:881-881
static struct f64_x3_x3 color_xyz_d50_to_srgb(void) {
    return color_matmul(&XYZ_TO_SRGB, &D50_TO_D65);
}

// lib.rs:882-882
static struct f64_x3_x3 color_prophoto_to_srgb(void) {
    struct f64_x3_x3 xyz_d50_to_srgb = color_xyz_d50_to_srgb();
    return color_matmul(&xyz_d50_to_srgb, &PROPHOTO_TO_XYZ_D50);
}

// lib.rs:883-883
static struct f64_x3_x3 color_rec2020_to_srgb(void) {
    return color_matmul(&XYZ_TO_SRGB, &REC2020_TO_XYZ);
}

// lib.rs:885-885
static struct f64_x3_x3 color_srgb_to_p3(void) {
    struct f64_x3_x3 xyz_to_p3 = color_xyz_to_p3();
    struct f64_x3_x3 srgb_to_xyz = color_srgb_to_xyz();
    return color_matmul(&xyz_to_p3, &srgb_to_xyz);
}

// lib.rs:886-886
static struct f64_x3_x3 color_srgb_to_a98(void) {
    struct f64_x3_x3 xyz_to_a98 = color_xyz_to_a98();
    struct f64_x3_x3 srgb_to_xyz = color_srgb_to_xyz();
    return color_matmul(&xyz_to_a98, &srgb_to_xyz);
}

// lib.rs:887-887
static struct f64_x3_x3 color_srgb_to_xyz_d50(void) {
    struct f64_x3_x3 srgb_to_xyz = color_srgb_to_xyz();
    return color_matmul(&D65_TO_D50, &srgb_to_xyz);
}

// lib.rs:888-888
static struct f64_x3_x3 color_srgb_to_prophoto(void) {
    struct f64_x3_x3 xyz_d50_to_prophoto = color_xyz_d50_to_prophoto();
    struct f64_x3_x3 srgb_to_xyz_d50 = color_srgb_to_xyz_d50();
    return color_matmul(&xyz_d50_to_prophoto, &srgb_to_xyz_d50);
}

// lib.rs:889-889
static struct f64_x3_x3 color_srgb_to_rec2020(void) {
    struct f64_x3_x3 xyz_to_rec2020 = color_xyz_to_rec2020();
    struct f64_x3_x3 srgb_to_xyz = color_srgb_to_xyz();
    return color_matmul(&xyz_to_rec2020, &srgb_to_xyz);
}

// lib.rs:891-893
struct f64_x3 color_to_xyz65_from_srgb(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_xyz, v);
}

// lib.rs:895-897
struct f64_x3 color_mul_srgb_to_p3(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_p3, v);
}

// lib.rs:899-901
struct f64_x3 color_mul_srgb_to_a98(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_a98, v);
}

// lib.rs:903-905
struct f64_x3 color_mul_srgb_to_prophoto(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_prophoto, v);
}

// lib.rs:907-909
struct f64_x3 color_mul_srgb_to_rec2020(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_rec2020, v);
}

// lib.rs:911-913
struct f64_x3 color_mul_srgb_to_xyz_d50(struct f64_x3 v) {
    return color_mul_with(color_srgb_to_xyz_d50, v);
}

// lib.rs:916-926
// BT.2020's OETF (CSS Color 4 sample code).
double color_linear_to_rec2020(double c) {
    const double ALPHA = 1.09929682680944;
    const double BETA = 0.018053968510807;
    double a = fabs(c);
    double v = a < BETA ? 4.5 * a : ALPHA * pow(a, 0.45) - (ALPHA - 1.0);
    return copysign(v, c);
}

// lib.rs:928-945
struct f64_x3 color_xyz_d50_to_lab(struct f64_x3 xyz) {
    const struct f64_x3 white = {{0.3457 / 0.3585, 1.0, (1.0 - 0.3457 - 0.3585) / 0.3585}};
    double fx = color_lab_f(xyz.at[0] / white.at[0]);
    double fy = color_lab_f(xyz.at[1] / white.at[1]);
    double fz = color_lab_f(xyz.at[2] / white.at[2]);
    return (struct f64_x3){{116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)}};
}

// lib.rs:948-957
// Extended linear sRGB as Oklab `[L, a, b]`, unclipped.
struct f64_x3 color_linear_to_oklab(struct f64_x3 arg0) {
    double r = arg0.at[0];
    double g = arg0.at[1];
    double b = arg0.at[2];
    double l = cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    double m = cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    double s = cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return (struct f64_x3){{
        0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
        1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
        0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s,
    }};
}

// lib.rs:959-981
static struct f64_x3_x3 color_inv3(const struct f64_x3_x3 *m) {
    double a = m->at[0].at[0], b = m->at[0].at[1], c = m->at[0].at[2];
    double d = m->at[1].at[0], e = m->at[1].at[1], f = m->at[1].at[2];
    double g = m->at[2].at[0], h = m->at[2].at[1], i = m->at[2].at[2];
    double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    return (struct f64_x3_x3){{
        {{(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det}},
        {{(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det}},
        {{(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det}},
    }};
}

// lib.rs:1008-1049
struct slice_f64_list_f64_triple_option color_parse_profiled(struct slice input) {
    struct slice s = legacy_trim(input);
    if (s.length < 6 || !slice_equal_ignore_case(slice_to(s, 6), TEXT("color(")))
        return (struct slice_f64_list_f64_triple_option){};
    struct slice body;
    if (!slice_strip_suffix(slice_from(s, 6), TEXT(")"), &body))
        return (struct slice_f64_list_f64_triple_option){};
    body = legacy_trim_start(body);
    if (!slice_starts(body, TEXT("--")) || slice_contains(body, TEXT(",")))
        return (struct slice_f64_list_f64_triple_option){};
    uint32_t end = 0;
    while (end < body.length && !legacy_is_css_space(body.at[end]))
        end++;
    if (end == body.length)
        return (struct slice_f64_list_f64_triple_option){};
    struct slice raw_name = slice_to(body, end);
    struct slice rest = slice_from(body, end);
    struct slice main_text = rest;
    struct slice_option alpha_text = {};
    struct slice before, after;
    if (slice_split_once(rest, TEXT("/"), &before, &after)) {
        main_text = before;
        alpha_text = (struct slice_option){true, legacy_trim(after)};
    }
    if (alpha_text.some && alpha_text.value.length == 0)
        return (struct slice_f64_list_f64_triple_option){};
    double vals[4] = {};
    uint32_t len = 0;
    struct slice_list words = legacy_words(main_text);
    EACH (t, words) {
        if (len == 4)
            return (struct slice_f64_list_f64_triple_option){};
        struct legacy_arg_option arg = legacy_component(*t);
        if (!arg.some)
            return (struct slice_f64_list_f64_triple_option){};
        switch (arg.value.kind) {
        case LEGACY_ARG_NONE:
            vals[len] = 0.0;
            break;
        case LEGACY_ARG_NUM:
            vals[len] = arg.value.num;
            break;
        case LEGACY_ARG_PCT:
            vals[len] = arg.value.pct / 100.0;
            break;
        case LEGACY_ARG_ANGLE:
            return (struct slice_f64_list_f64_triple_option){};
        }
        len++;
    }
    if (len == 0)
        return (struct slice_f64_list_f64_triple_option){};
    struct f64_option alpha = legacy_alpha_value(alpha_text);
    if (!alpha.some)
        return (struct slice_f64_list_f64_triple_option){};
    struct slice name = raw_name;
    EACH (p, COLOR_PROFILES) {
        if (slice_equal_ignore_case(p->first, raw_name)) {
            name = p->first;
            break;
        }
    }
    struct f64_list components = {};
    for (uint32_t i = 0; i < len; i++)
        PUSH(&components, vals[i]);
    return (struct slice_f64_list_f64_triple_option){true, {name, components, alpha.value}};
}

// lib.rs:1051-1051
const double HLG_WHITE = 0x1.0f525863c9c32p-2;

// The helpers below are the closures and the constant matrices of the Rust, which C cannot write as
// closures or as initialised constants: `inv3` and `matmul` of the Rust const items run here, on
// each use, with the same operations in the same order.

// `v` with each component replaced by `f` of it.
static struct f64_x3 color_map(struct f64_x3 v, double (*f)(double)) {
    for (uint32_t i = 0; i < 3; i++)
        v.at[i] = f(v.at[i]);
    return v;
}

// `matrix() * v`.
static struct f64_x3 color_mul_with(struct f64_x3_x3 (*matrix)(void), struct f64_x3 v) {
    struct f64_x3_x3 m = matrix();
    return color_mul(&m, v);
}

// `f64::to_radians`.
static double color_radians(double degrees) {
    return degrees * (M_PI / 180.0);
}

// The A98 RGB transfer, extended to negatives.
static double color_a98_to_linear(double c) {
    return copysign(pow(fabs(c), 563.0 / 256.0), c);
}

// The ProPhoto RGB transfer, extended to negatives.
static double color_prophoto_to_linear(double c) {
    double a = fabs(c);
    return copysign(a <= 16.0 / 512.0 ? a / 16.0 : pow(a, 1.8), c);
}

// A Rec. 2100 PQ signal's linear light, in the units of `Wide::linear_srgb`.
static double color_pq_signal(double e) {
    return color_pq_nits(e) / 203.0;
}

// A Rec. 2100 HLG signal's linear light, in the units of `Wide::linear_srgb`.
static double color_hlg_signal(double e) {
    return copysign(color_hlg_linear(fabs(e)) / HLG_WHITE, e);
}

// The PQ signal of linear light `l`, as `rec2100_from_linear_srgb` gives it.
static double color_pq_encode(double l) {
    const double m1 = 2610.0 / 16384.0;
    const double m2 = 2523.0 / 4096.0 * 128.0;
    const double c1 = 3424.0 / 4096.0;
    const double c2 = 2413.0 / 4096.0 * 32.0;
    const double c3 = 2392.0 / 4096.0 * 32.0;
    double y = pow(fmax(l * 203.0 / 10000.0, 0.0), m1);
    return pow((c1 + c2 * y) / (1.0 + c3 * y), m2);
}

// The HLG signal of linear light `l`, signed as the decode is.
static double color_hlg_encode(double l) {
    const double a = 0.17883277;
    const double b = 0.28466892;
    const double c = 0.55991073;
    double scene = fabs(l * HLG_WHITE);
    double e = scene <= 1.0 / 12.0 ? sqrt(3.0 * scene) : a * log(12.0 * scene - b) + c;
    return copysign(e, l);
}

// The CIE Lab function of `v` for `xyz_d50_to_lab`.
static double color_lab_f(double v) {
    const double K = 24389.0 / 27.0;
    const double E = 216.0 / 24389.0;
    if (v > E)
        return cbrt(v);
    return (K * v + 16.0) / 116.0;
}
