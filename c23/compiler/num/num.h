// Number text as std reads and writes it, without std's tables.
#ifndef COMPILER_NUM_H
#define COMPILER_NUM_H
#include "../base/common.h"

enum float_error_kind : uint8_t {
    FLOAT_ERROR_KIND_EMPTY,
    FLOAT_ERROR_KIND_INVALID,
};

// Why text is not a float: std's `core::num::ParseFloatError`, with the same `Display` and
// `Debug` text.
struct parse_float_error {
    enum float_error_kind kind;
};

// An IEEE 754 binary format, as the one code path both widths share.
struct format {
    // Explicit mantissa bits.
    uint32_t p;
    // Exponent of the last mantissa bit of the smallest subnormal.
    int32_t min_e2;
    // Exponent of the last mantissa bit of the largest finite value.
    int32_t max_e2;
    // Below `10^(min_k)` a value rounds to zero; at `10^(max_k)` and above it is infinite
    // (`k` is the decimal exponent past the first significant digit).
    int64_t min_k;
    int64_t max_k;
    uint64_t sign;
    uint64_t inf;
    uint64_t nan;
    // the exact fast path: a mantissa and a power of ten both exactly representable make one
    // correctly rounded operation.
    uint64_t fast_mantissa;
    int64_t fast_exp;
};

enum big_storage_kind : uint8_t {
    BIG_STORAGE_INLINE,
    BIG_STORAGE_HEAP,
};
struct big_storage {
    enum big_storage_kind kind;
    union {
        struct {
            struct u32_x40 limbs;
            size_t len;
        } inline_;
        struct u32_list heap;
    };
};

// A natural number, little-endian in base 2^32, with no high zero limbs (zero is one zero limb).
struct big {
    struct big_storage value;
};

enum tie : uint8_t {
    TIE_UP,
    TIE_EVEN,
};

// An `f64` as `{}` writes it: `format!("{}", Shortest(v)) == format!("{v}")`. Width, fill and
// sign flags are not read.
struct shortest {
    double value;
};

// An `f32` as `{}` writes it.
struct shortest32 {
    float value;
};

// An `f64` as `{:.N}` writes it, `N` the second field: the exact value rounded half to even at
// `N` places.
struct fixed {
    double value;
    size_t places;
};

enum text_layout : uint8_t {
    // `ddd.ddd`, shortest.
    TEXT_LAYOUT_DECIMAL,
    // `ddd.ddd` with at least one fraction digit.
    TEXT_LAYOUT_POINT,
    // `d.ddde±x`, shortest.
    TEXT_LAYOUT_EXPONENTIAL,
};

// A finite nonzero value as core's `integer_decode` gives it: `mant × 2^exp`.
struct decoded {
    uint64_t mant;
    int32_t exp;
    bool subnormal;
};

struct decoded_option {
    bool some;
    struct decoded value;
};

struct decoded_option_option {
    bool some;
    struct decoded_option value;
};

#include "support.h"

// ---- num/src/date.rs ---------------------------------------------------------------------------

// English month names shared by Contract date functions.
extern const struct slice_list MONTHS;
// English weekday names shared by Contract date functions.
extern const struct slice_list WEEKDAYS;
// Proleptic Gregorian civil date, from days since 1970-01-01 (Hinnant).
struct i64_u32_u32_triple date_civil(int64_t days);
// ---- num/src/js.rs -----------------------------------------------------------------------------

// `push_js` into a new string.
struct slice js(double n);
// `n` as JavaScript's `String(n)` prints it, appended to `out`.
void js_push_js(double n, struct builder *out);
// ECMA-262's layout of `digits × 10^(exponent − len + 1)`.
void js_layout(struct slice digits, int32_t exponent, struct builder *out);
// ---- num/src/lib.rs ----------------------------------------------------------------------------

// `s` as an `f64`: exactly `s.parse::<f64>()`.
bool num_parse_f64(struct slice s, double *out, struct parse_float_error *error);
// Read a signed decimal prefix and its byte count. A trailing point is valid. An incomplete
// exponent stays in the input for the caller to interpret.
struct f64_size_pair_option num_scan_decimal(struct u8_list s);
// `s` as an `f32`: exactly `s.parse::<f32>()`.
bool num_parse_f32(struct slice s, float *out, struct parse_float_error *error);
// The nearest signed hundredth of a percentage point that round-trips to the stored percent.
struct i32_option num_roundtrip_basis_points(float percent);
// Whether `word` is in CSS's number syntax, `[+-]?(\d+|\d*\.\d+)(e[+-]?\d+)?`, with `e` in either
// case.
bool num_is_css_number(struct slice word);
// Parse a finite CSS number directly at the precision of a native style row.
struct f32_option num_css_f32(struct slice word);
// Parse a finite CSS number before units or property-specific range checks.
struct f64_option num_css_f64(struct slice word);
// A positive CSS percentage as a ratio (LLP 1121 D6).
struct f64_option num_css_percent(struct slice s);
extern const struct format F64;
extern const struct format F32;
bool num_parse(struct u8_list s, const struct format *f, uint64_t *out, struct parse_float_error *error);
// `digits [. digits] [(e|E) [+|-] digits]`, at least one mantissa digit and nothing after: the
// integer digits, the fraction digits and the exponent, which saturates as std's does (it stops
// growing at 0x10000).
struct u8_list_u8_list_i64_triple_option num_decimal(struct u8_list s);
// `inf`, `infinity` or `nan`, in any case.
struct u64_option num_special(struct u8_list s, const struct format *f);
// The correctly rounded bits of `int.frac × 10^exp`, unsigned.
uint64_t num_value(struct u8_list int_, struct u8_list frac, int64_t exp, const struct format *f);
uint64_t num_fast(uint64_t d, int64_t e10, const struct format *f);
// `d × 10^e10` for `|e10| <= 27`, exactly: `10^e10 = 5^e10 × 2^e10`, and `5^27` fits a `u64`. A
// product `d × 5^e10` is an exact `u128`; a quotient `d / 5^-e10`, taken with the dividend at the
// top of a `u128`, keeps at least 65 bits and folds its remainder into the last bit, a sticky bit
// that breaks exact ties the way the dropped digits would. One `as` conversion (correctly
// rounded) makes the float; scaling by a power of two is exact, because every result here is a
// normal float of either width.
uint64_t num_medium(uint64_t d, int64_t e10, const struct format *f);
// `num × 10^e10` (plus a nonzero tail when `truncated`), rounded half to even into the format:
// `num / den` as an integer quotient of `p + 1` bits and its remainder, found by long division.
uint64_t num_exact(struct big num, int64_t e10, bool truncated, const struct format *f);
struct big big_from_u64(uint64_t n);
struct u32_list big_as_slice(const struct big *self);
struct u32_list *big_as_mut_slice(struct big *self);
size_t big_len(const struct big *self);
uint32_t big_low_limb(const struct big *self);
void big_push(struct big *self, uint32_t limb);
void big_truncate(struct big *self, size_t new_len);
void big_copy_from(struct big *self, const struct big *other);
// Dragon's upper boundary is the mantissa plus one or two lower gaps.
void big_set_sum(struct big *self, const struct big *a, const struct big *b, bool double_b);
void big_add_u32(struct big *self, uint32_t addend);
void big_shr(struct big *self, uint32_t n);
// Decimal digits, most significant first.
struct slice big_to_decimal(const struct big *self);
void big_mul_add(struct big *self, uint32_t m, uint32_t a);
void big_mul_pow10(struct big *self, uint32_t e);
uint32_t big_bits(const struct big *self);
void big_shl(struct big *self, uint32_t n);
void big_trim(struct big *self);
int big_cmp(const struct big *self, const struct big *other);
// Compare `2 * self` against `other` without cloning or mutating `self`.
int big_cmp_twice(const struct big *self, const struct big *other);
// `self -= other`, for `self >= other`.
void big_sub(struct big *self, const struct big *other);
// The quotient `self / den`, known to be below `2^(qbits + 1)`, leaving the remainder in `self`.
uint64_t big_div_rem(struct big *self, const struct big *den, uint32_t qbits, struct big *d);
// ---- num/src/piece.rs --------------------------------------------------------------------------

void size_push_to(size_t self, struct builder *out);
void u64_push_to(uint64_t self, struct builder *out);
void u32_push_to(uint32_t self, struct builder *out);
void offset_push_to(ptrdiff_t self, struct builder *out);
void i64_push_to(int64_t self, struct builder *out);
void shortest_push_to(struct shortest self, struct builder *out);
void piece_push_u64(struct builder *out, uint64_t v);
// ---- num/src/text.rs ---------------------------------------------------------------------------

void shortest_put(struct builder *b, struct shortest self);
static inline struct slice shortest_text(struct shortest self) {
    struct builder b = {};
    shortest_put(&b, self);
    return built(&b);
}
void shortest32_put(struct builder *b, struct shortest32 self);
static inline struct slice shortest32_text(struct shortest32 self) {
    struct builder b = {};
    shortest32_put(&b, self);
    return built(&b);
}
// The `{}` text into any writer: a `String` takes it without `core::fmt`'s machinery
// (`crate::Piece`).
void shortest_write(struct shortest self, struct builder *out);
void shortest32_write(struct shortest32 self, struct builder *out);
void fixed_put(struct builder *b, struct fixed self);
static inline struct slice fixed_text(struct fixed self) {
    struct builder b = {};
    fixed_put(&b, self);
    return built(&b);
}
// Writes NaN or an infinity whole and gives `None`; otherwise writes the sign (`-` for any
// negative, zero included, as core does) and gives the value, `Some(None)` for zero.
bool text_sign(uint64_t bits, const struct format *f, struct builder *out, struct decoded_option_option *result, struct slice *error);
struct decoded text_decode(uint64_t field, uint64_t frac, int32_t bias, const struct format *f);
// Shortest `(digits, exp)` for a positive finite nonzero `f64`, breaking exact halfway ties to
// the even shortest decimal (ECMA-262 Number::toString).
struct u64_i32_pair text_shortest_f64_even(uint64_t bits);
void text_write(uint64_t bits, const struct format *f, enum text_layout layout, struct builder *out);
// `v` in decimal, in the tail of `buf`.
struct slice text_ascii(uint64_t v, struct u8_x20 *buf);
void text_push_zeros(struct builder *out, size_t n);
void text_zeros(size_t n, struct builder *out);
void text_zero(size_t frac, struct builder *out);
// Core's `digits_to_dec_str` with no forced fraction digits: `0.digits × 10^exp`.
void text_decimal(struct slice digits, int32_t exp, struct builder *out);
// Core's `digits_to_exp_str`, lower case, no forced fraction digits.
void text_exponential(struct slice digits, int32_t exp, struct builder *out);
// Big-integer fallback for `round_half_even(mant × 2^exp × 10^frac)` in decimal, empty for zero.
struct slice text_rounded_big(const struct decoded *d, size_t frac);
// The shortest digits and `exp`, the value being `0.digits × 10^exp`.
struct u64_i32_pair text_shortest(const struct decoded *d, const struct format *f, enum tie tie);
// `value × 10^-places` without trailing zeros, and its `exp`.
struct u64_i32_pair text_trimmed(uint64_t value, int32_t places);
// Core's rounding interval: the value is `mant × 2^exp`, the midpoints to its neighbours `(mant -
// minus) × 2^exp` and `(mant + plus) × 2^exp`, and every normal power of two has the lower gap
// halved.
struct u64_u64_u64_i32_tuple text_interval(const struct decoded *d, const struct format *f);
// The fewest decimal places, 1 to 27, holding a decimal in the interval, and the digits Dragon
// keeps there. A non-integer's interval holds no integer, so Dragon's first stop is at one place
// or more; a decimal at `k` places is one at `k + 1` too, so a binary search finds the first.
struct u64_i32_pair_option text_places(const struct decoded *d, const struct format *f, enum tie tie);
// Dragon's stopping test at `k` decimal places, in `u128`: whether the truncation (`down`) or the
// decimal above it (`up`) lies in the interval, and which of them Dragon keeps. `None` while
// neither does.
struct u128_option text_stop(uint64_t mant, uint64_t minus, uint64_t plus, int32_t exp, bool inclusive, uint32_t k, enum tie tie);
#endif
