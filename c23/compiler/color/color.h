// CSS colour values (LLP 1100 D1, D2): CSS Color 4 and CSS Color HDR's forms, their arithmetic
// and serialisation. Legacy forms parse to `Rgba8`; the rest keep their space (`Wide`). No ICC
// conversion.
#ifndef COMPILER_COLOR_H
#define COMPILER_COLOR_H
#include "../num/num.h"

// Powers of percentages, angles and lengths (CSS Values 4 §10.9). Intermediate units cancel even
// across parentheses, as in `(2px * 3px) / 1px`.
struct calc_kind {
    struct offset_x3 value;
};

enum hue_kind : uint8_t {
    HUE_OWN,
};
// How a `Formula`'s hue follows the dial, in degrees.
struct hue {
    enum hue_kind kind;
    union {
        // The dial's value plus this.
        double own;
    };
};

// An `oklch()` colour whose hue, and perhaps chroma, follow a dial.
struct formula {
    // The lightness, 0–1.
    double l;
    // The alpha, 0–1.
    double a;
    // The chroma where the lobe is 0. Neither it nor `c0 + c1` is negative.
    double c0;
    // What the lobe adds to the chroma at its peak. A chroma that does not follow the dial
    // has 0 here, a `peak` of 0 and an `n` of 1.
    double c1;
    // The dial's value at the lobe's peak, in degrees.
    double peak;
    // The lobe's power, 1–8.
    uint8_t n;
    // The hue.
    struct hue hue;
};

// A legacy colour: sRGB channels 0–255 and alpha 0–1, non-premultiplied.
struct rgba8 {
    // Red.
    uint8_t r;
    // Green.
    uint8_t g;
    // Blue.
    uint8_t b;
    // Alpha, 0–1.
    double a;
};

enum legacy_arg_kind : uint8_t {
    LEGACY_ARG_NONE,
    LEGACY_ARG_NUM,
    LEGACY_ARG_PCT,
    LEGACY_ARG_ANGLE,
};
// A component; an angle is in degrees. Only a hue takes an angle (Chrome drops `rgb(90deg 0 0)`).
struct legacy_arg {
    enum legacy_arg_kind kind;
    union {
        double num;
        double pct;
        double angle;
    };
};

enum legacy_space : uint8_t {
    LEGACY_SPACE_SRGB,
    LEGACY_SPACE_HSL,
    LEGACY_SPACE_HWB,
};

// A space a modern colour names (CSS Color 4 §8–§10; CSS Color HDR).
enum space : uint8_t {
    SPACE_SRGB,
    SPACE_SRGB_LINEAR,
    SPACE_DISPLAY_P3,
    SPACE_DISPLAY_P3_LINEAR,
    SPACE_A98_RGB,
    SPACE_PROPHOTO_RGB,
    SPACE_REC2020,
    SPACE_XYZ_D50,
    SPACE_XYZ_D65,
    SPACE_LAB,
    SPACE_LCH,
    SPACE_OKLAB,
    SPACE_OKLCH,
    SPACE_REC2100_PQ,
    SPACE_REC2100_HLG,
    SPACE_REC2100_LINEAR,
    // An `hsl()` colour as written: hue in degrees, saturation and lightness in percent.
    // `Parsed::Legacy` holds one, or a `Parsed::Wide` from `parse_canvas_derived` with a
    // missing component.
    SPACE_HSL,
    // An `hwb()` colour as written: hue in degrees, whiteness and blackness in percent,
    // unclamped above. Held where an `hsl()` colour is.
    SPACE_HWB,
};

// A modern colour in its own space.
struct wide {
    // The space.
    enum space space;
    // The components in the space's units, after CSS's clamps.
    struct f64_x3 c;
    // Alpha, 0–1.
    double alpha;
    // The components, then the alpha, written `none` (CSS Color 4 §4.4): each is 0 in `c` or
    // `alpha`, as a missing component acts everywhere but in an interpolation, which takes
    // the other colour's (§12.4).
    struct bool_x4 missing;
};

enum color_parsed_kind : uint8_t {
    COLOR_PARSED_LEGACY,
    COLOR_PARSED_WIDE,
    COLOR_PARSED_CURRENT,
};
// What a colour string parsed to.
struct color_parsed {
    enum color_parsed_kind kind;
    union {
        // A legacy sRGB colour (hex, named, `rgb()`, `hsl()`, `hwb()`): its 8-bit value,
        // and the colour as written, which an interpolation reads (CSS Color 4 §12):
        // unrounded, in `hsl` or `hwb` for those functions, with its `none`s.
        struct {
            struct rgba8 srgb;
            struct wide wide;
        } legacy;
        // A modern colour in its own space.
        struct wide wide;
    };
};

// A `<color-interpolation-method>` space.
enum mix_space : uint8_t {
    MIX_SPACE_SRGB,
    MIX_SPACE_SRGB_LINEAR,
    MIX_SPACE_DISPLAY_P3,
    MIX_SPACE_DISPLAY_P3_LINEAR,
    MIX_SPACE_A98_RGB,
    MIX_SPACE_PROPHOTO_RGB,
    MIX_SPACE_REC2020,
    MIX_SPACE_LAB,
    MIX_SPACE_OKLAB,
    MIX_SPACE_XYZ_D50,
    MIX_SPACE_XYZ_D65,
    MIX_SPACE_HSL,
    MIX_SPACE_HWB,
    MIX_SPACE_LCH,
    MIX_SPACE_OKLCH,
};

// How a polar space's hue goes round (CSS Color 4 §12.4).
enum hue_method : uint8_t {
    HUE_METHOD_SHORTER,
    HUE_METHOD_LONGER,
    HUE_METHOD_INCREASING,
    HUE_METHOD_DECREASING,
};

// A `<color-interpolation-method>`: `in oklch longer hue`.
struct interpolation {
    // The space.
    enum mix_space space;
    // The hue method; polar spaces only.
    enum hue_method hue;
};

// The kinds of component CSS Color 4 §12.4 calls analogous, which a missing component keeps
// across a conversion. Whiteness and blackness are hwb's alone.
enum mix_kind : uint8_t {
    MIX_KIND_RED,
    MIX_KIND_GREEN,
    MIX_KIND_BLUE,
    MIX_KIND_LIGHTNESS,
    MIX_KIND_COLORFULNESS,
    MIX_KIND_HUE,
    MIX_KIND_OPPOSITE_A,
    MIX_KIND_OPPOSITE_B,
    MIX_KIND_WHITENESS,
    MIX_KIND_BLACKNESS,
};

// One colour of an interpolation, in the interpolation's space (CSS Color 4 §12.4).
struct mix_end {
    struct f64_x3 c;
    double alpha;
    // Missing components, then alpha: those written `none`, carried to the analogous
    // component when converted, and a converted colour's powerless hue (an achromatic
    // colour's).
    struct bool_x4 missing;
    // The components as written: §12 converts a colour only when it is not already in the
    // space.
    bool written;
};

struct formula_slice_pair {
    struct formula first;
    struct slice second;
};

struct formula_slice_pair_option {
    bool some;
    struct formula_slice_pair value;
};

struct rgba8_option {
    bool some;
    struct rgba8 value;
};

struct legacy_arg_option {
    bool some;
    struct legacy_arg value;
};

struct rgba8_f64_x3_bool_x4_legacy_space_tuple {
    struct rgba8 first;
    struct f64_x3 second;
    struct bool_x4 third;
    enum legacy_space fourth;
};

struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option {
    bool some;
    struct rgba8_f64_x3_bool_x4_legacy_space_tuple value;
};

struct mix_kind_x3 {
    enum mix_kind at[3];
};

struct f32_wide_pair_list {
    struct f32_wide_pair *at;
    uint32_t count, room;
};

struct f32_wide_pair {
    float first;
    struct wide second;
};

struct color_parsed_option {
    bool some;
    struct color_parsed value;
};

struct wide_option {
    bool some;
    struct wide value;
};

struct space_option {
    bool some;
    enum space value;
};

struct interpolation_size_pair {
    struct interpolation first;
    size_t second;
};

struct interpolation_size_pair_option {
    bool some;
    struct interpolation_size_pair value;
};

struct mix_space_option {
    bool some;
    enum mix_space value;
};

struct interpolation_option {
    bool some;
    struct interpolation value;
};

struct interpolation_f32_wide_pair_list_pair {
    struct interpolation first;
    struct f32_wide_pair_list second;
};

struct interpolation_f32_wide_pair_list_pair_option {
    bool some;
    struct interpolation_f32_wide_pair_list_pair value;
};

struct formula_option {
    bool some;
    struct formula value;
};

struct mix_space_slice_x3_pair {
    enum mix_space first;
    struct slice_x3 second;
};

struct mix_space_slice_x3_pair_option {
    bool some;
    struct mix_space_slice_x3_pair value;
};

#include "support.h"

// ---- color/src/calc.rs -------------------------------------------------------------------------

// How deep functions and parentheses nest, as in the kernel's lengths.
enum : uint32_t { COLOR_CALC_MAX_DEPTH = 32 };
// ---- color/src/derived.rs ----------------------------------------------------------------------

// How deep colours nest.
enum : uint32_t { DERIVED_MAX_DEPTH = 32 };
// ---- color/src/dial.rs -------------------------------------------------------------------------

// The colour where the dial is `v`.
struct wide formula_at(const struct formula *self, double v);
// The canonical CSS text, which `Formula::parse` reads back to the same bits: the dial `hue` is
// written `var(--exact-dial-hue)`.
struct slice formula_css(const struct formula *self, struct slice dial);
// The formula and the dial's name in a text `Formula::css` wrote of a formula within its fields'
// bounds; no other text is read.
struct formula_slice_pair_option formula_parse(struct slice text);
bool formula_bounded(const struct formula *self);
// Whether a side of `text` follows a dial.
bool dial_follows(struct slice text);
// `text`, a colour or a `light-dark()` pair, with each side that is a formula replaced by its
// colour where the dial has the value `at` gives. None when no side follows a dial.
struct slice_option dial_resolved(struct slice text, struct f64_option (*at)(void *context, struct slice), void *context);
// `resolved` with what `side` gives for each formula, whose dial it is told. A colour that is no
// pair, and the light one of a pair, is side 0.
struct slice_option dial_replaced(struct slice text, struct slice_option (*side)(void *context, size_t, struct formula, struct slice), void *context);
bool dial_is_name(struct slice dial);
bool dial_eat(struct slice *rest, struct slice token);
struct f64_option dial_number(struct slice *rest);
struct slice_option dial(struct slice *rest);
// `oklch(L C H[ / A])` and the name of the dial its hue reads.
struct formula_slice_pair_option color_dial_oklch(struct slice *rest);
// ---- color/src/legacy.rs -----------------------------------------------------------------------

struct u8_list_option legacy_ascii_key(struct slice text, struct u8_list *buffer);
// A colour written without a function.
struct rgba8_option legacy_simple(struct slice s);
extern const struct u8_list HEX;
struct rgba8_option legacy_hex_color(struct slice hex);
extern const struct f64_list POW10;
// With at most 15 digits both operands of the division are exact in binary64.
struct f64_option legacy_css_number(struct slice word);
// Split off an angle unit and return the numeric token and its scale in degrees.
struct slice_f64_pair_option legacy_angle_unit(struct slice t);
struct legacy_arg_option legacy_component(struct slice t);
// CSS's white space: a space, a tab or a newline, of which `\r` and `\f` are two (CSS Syntax 3
// §3.3, §4.2), not every Unicode space.
extern const struct scalar_list SPACE;
bool legacy_is_css_space(uint8_t b);
struct slice legacy_trim(struct slice s);
struct slice legacy_trim_start(struct slice s);
// The words of `s` between CSS's white space.
struct slice_list legacy_words(struct slice s);
// `a, b, c[, d]` or `a b c [/ d]`.
struct slice_x3_slice_option_pair_option legacy_args(struct slice body);
struct f64_bool_pair_option legacy_alpha_arg(struct slice_option t);
struct f64_option legacy_alpha_value(struct slice_option t);
uint8_t legacy_channel(double v);
struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option legacy_function_key(struct u8_list name, struct slice body, bool computed);
double legacy_degrees(double h);
struct f64_f64_f64_triple legacy_hsl(double h, double s, double l);
struct f64_f64_f64_triple legacy_hwb(double h, double w, double b);
// ---- color/src/lib.rs --------------------------------------------------------------------------

// `color()`'s identifier, or the function's name.
struct slice space_name(enum space self);
bool space_is_function(enum space self);
// A Rec. 2100 space, where values above SDR white are meaningful.
bool space_is_hdr(enum space self);
// Percentages' reference ranges (CSS Color 4 §8–§10).
struct f64_x3 space_percent(enum space self);
// Parse a CSS colour, or `None` when it is not one.
struct color_parsed_option color_parse(struct slice input);
// A colour written as its bytes (hex, named, `transparent`).
struct color_parsed color_from_bytes(struct rgba8 c);
struct wide color_bytes(struct rgba8 c);
// The CSS rule a colour function `parse` refuses breaks, for a diagnostic: named only when
// mending that rule alone makes it a colour, so `None` when it reads or has another fault.
struct slice_option color_refusal(struct slice input);
struct wide_option color_wide_space(enum space space, struct slice body, struct legacy_arg_option (*polar_hue)(struct slice));
// A colour with every component given.
struct wide wide_new(enum space space, struct f64_x3 c, double alpha);
// CSS's serialisation: `oklch(0.7 0.1 200 / 0.5)`, a missing component as `none`.
struct slice wide_css(const struct wide *self);
// `css`, each number written by `number`.
struct slice wide_css_with(const struct wide *self, void (*number)(void *context, double, struct builder *), void *context);
// Extended linear sRGB, unclipped; HDR reference white (203 cd/m²) is 1.
struct f64_x3 wide_linear_srgb(const struct wide *self);
// 8-bit sRGB, clipped.
struct rgba8 wide_srgb8(const struct wide *self);
// `v` brought into `0..by`, as `f64::rem_euclid`, which `core` lacks.
double color_wrap(double v, double by);
double color_quantized(double alpha);
// Bit-exact 8-bit sRGB encoding via monotone IEEE 754 transition thresholds.
uint8_t color_encode8_channel(double c);
extern const struct f64_x3_x3 P3_TO_XYZ;
extern const struct f64_x3_x3 A98_TO_XYZ;
extern const struct f64_x3_x3 PROPHOTO_TO_XYZ_D50;
extern const struct f64_x3_x3 REC2020_TO_XYZ;
struct f64_x3 color_mul(const struct f64_x3_x3 *m, struct f64_x3 v);
// sRGB's transfer, extended to negatives.
double color_srgb_to_linear(double c);
// sRGB's inverse transfer, extended to negatives and above 1.
double color_linear_to_srgb(double c);
// BT.2100 PQ: a signal to cd/m².
double color_pq_nits(double e);
// Extended linear sRGB in a Rec. 2100 space's components, the inverse of `Wide::linear_srgb`
// there (HDR reference white, 203 cd/m², is 1); `None` for another space.
struct f64_x3_option color_rec2100_from_linear_srgb(enum space space, struct f64_x3 v);
// BT.2100 HLG's inverse OETF: a signal to scene-linear light, 0–1.
double color_hlg_linear(double e);
double color_cube(double v);
struct f64_x3 color_to_xyz65_from_srgb(struct f64_x3 v);
struct f64_x3 color_mul_srgb_to_p3(struct f64_x3 v);
struct f64_x3 color_mul_srgb_to_a98(struct f64_x3 v);
struct f64_x3 color_mul_srgb_to_prophoto(struct f64_x3 v);
struct f64_x3 color_mul_srgb_to_rec2020(struct f64_x3 v);
struct f64_x3 color_mul_srgb_to_xyz_d50(struct f64_x3 v);
// BT.2020's OETF (CSS Color 4 sample code).
double color_linear_to_rec2020(double c);
struct f64_x3 color_xyz_d50_to_lab(struct f64_x3 xyz);
// Extended linear sRGB as Oklab `[L, a, b]`, unclipped.
struct f64_x3 color_linear_to_oklab(struct f64_x3 arg0);
// Standard spaces the platforms ship but CSS doesn't predefine (LLP 1100 D1): the dashed name,
// Apple's `CGColorSpace` name, the component count.
extern const struct slice_slice_size_triple_list COLOR_PROFILES;
// `color(--name c… [/ alpha])`: the name, one to four components, alpha. The function's name is
// case-insensitive and a dashed ident is not, as in CSS: an app's `--Brand` keeps its case. A
// standard space (`PROFILES`) is matched in any case and named in lowercase.
struct slice_f64_list_f64_triple_option color_parse_profiled(struct slice input);
extern const double HLG_WHITE;
// ---- color/src/mix.rs --------------------------------------------------------------------------

// CSS's default for non-legacy colours.
extern const struct interpolation INTERPOLATION_OKLAB;
// `in <space> [<method> hue]` at the start of `words`, and the words it took.
struct interpolation_size_pair_option interpolation_parse(struct slice_list words);
struct mix_space_option mix_space_from_name(struct slice name);
// The colour space whose components are this space's.
enum space mix_space_own(enum mix_space self);
// Extended linear sRGB to this space's components.
struct f64_x3 mix_space_from_linear_srgb(enum mix_space self, struct f64_x3 v);
// This space's components to extended linear sRGB.
struct f64_x3 mix_space_to_linear_srgb(enum mix_space self, struct f64_x3 c);
// a/b to chroma/hue (degrees).
struct f64_x3 mix_polar(struct f64_x3 arg0);
// A colour space's components, by kind.
struct mix_kind_x3 mix_kinds(enum space space);
struct mix_end mix_endpoint(const struct wide *w, enum mix_space space);
// `h2` moved by whole turns so that interpolating from `h1` goes round as `method` says (CSS
// Color 4 §12.4). `written` says both hues are as written; otherwise a difference within rounding
// of ±180° is taken as exactly that, which `shorter` and `longer` leave as it is, so a
// conversion's last bit does not pick the arc.
double mix_hue_arc(double h1, double h2, enum hue_method method, bool written);
// The colour `t` of the way from `a` to `b`, premultiplied, as extended linear sRGB and alpha. A
// component missing from one colour takes the other's; missing from both, it stays 0 (CSS Color 4
// §12.4).
struct f64_x3_f64_pair mix(const struct wide *a, const struct wide *b, double t, struct interpolation how);
// `mix`, in the interpolation's space. What is missing from both colours is missing from the
// result.
struct wide mix_interpolate(const struct wide *a, const struct wide *b, double t, struct interpolation how);
// ---- color/src/named.rs ------------------------------------------------------------------------

// Sorted by name for a binary search.
extern const struct slice_u8_x3_pair_list NAMED_NAMED;
// The colour a CSS colour keyword names.
struct u8_x3_option named(struct slice text);
// ---- color/src/ramp.rs -------------------------------------------------------------------------

// `0xRRGGBBAA`.
uint32_t rgba8_packed(struct rgba8 self);
// `c`, extended linear sRGB with alpha `a`, encoded and clipped to `0xRRGGBBAA`.
uint32_t ramp_packed(struct f64_x3 c, double a);
// The stops of one appearance mixed in `how`, sampled at positions 0–1. `map` takes each position
// with its extended linear sRGB and alpha.
struct f32_u32_pair_list ramp_sampled_f32_u32_pair(struct f32_wide_pair_list stops, struct interpolation how, struct f32_u32_pair (*map)(void *context, float, struct f64_x3, double), void *context);
// Stops for an interpolator that mixes unpremultiplied colour (Core Graphics, Core Animation,
// tiny-skia), made to look as CSS's premultiplied mix does: a transparent stop takes each
// neighbour's hue on that side, so `transparent → white` never passes through grey; a stretch
// between two different partial alphas is sampled in premultiplied space.
struct f32_u32_pair_list ramp_premultiplied(struct f32_u32_pair_list stops);
// The ramp that a host paints for the stops of one appearance: at most `most` binary32 positions,
// each with its `0xRRGGBBAA`. None where the stops need more.
struct u32_x2_list_option ramp_baked(struct f32_wide_pair_list stops, struct interpolation how, size_t most);
// `ramp` in at most `most` entries, with the end colours and both sides of each stop kept.
// Samples between coincident stops have no width on the painted line.
struct u32_x2_list_option ramp_thinned(struct f32_u32_pair_list ramp, struct f32_list stops, size_t most);
// ---- color/src/srgb_lut.rs ---------------------------------------------------------------------

extern const struct f64_list SRGB8_ENCODE_STEPS;
#endif
