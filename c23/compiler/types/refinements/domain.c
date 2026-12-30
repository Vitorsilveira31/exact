// contract/types/src/refinements/domain.rs
#include <float.h>
#include "../types.h"

#define MAX_EXACT_ADD 4503599627370496.0
#define MAX_EXACT_MUL 67108864.0

static bool domain_is_exact_int(double x, double limit);
static struct interval interval_finite_any(void);

// domain.rs:15-17
static bool domain_is_exact_int(double x, double limit) {
    return isfinite(x) && trunc(x) == x && fabs(x) <= limit;
}

// domain.rs:20-26
double domain_round_down(double x) {
    return isfinite(x) ? nextafter(x, -INFINITY) : x;
}

// domain.rs:29-35
double domain_round_up(double x) {
    return isfinite(x) ? nextafter(x, INFINITY) : x;
}

// The bit pattern of a double, so that -0 and 0 differ as they do in Rust.
static uint64_t domain_bits(double x) {
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

// domain.rs:50-54
bool interval_equal(struct interval self, struct interval other) {
    return domain_bits(self.lo) == domain_bits(other.lo) && domain_bits(self.hi) == domain_bits(other.hi)
           && self.not_nan == other.not_nan;
}

// domain.rs:60-66
struct interval interval_top(void) {
    return (struct interval){.lo = -INFINITY, .hi = INFINITY, .not_nan = false};
}

// domain.rs:68-74
static struct interval interval_finite_any(void) {
    return (struct interval){.lo = -DBL_MAX, .hi = DBL_MAX, .not_nan = true};
}

// domain.rs:76-86
struct interval interval_point(double x) {
    if (isnan(x))
        return interval_top();
    return (struct interval){.lo = x, .hi = x, .not_nan = true};
}

// domain.rs:88-98
struct interval interval_from_range(double lo, double hi) {
    if (isnan(lo) || isnan(hi) || lo > hi)
        return interval_top();
    return (struct interval){.lo = lo, .hi = hi, .not_nan = true};
}

// domain.rs:100-102
bool interval_is_finite(struct interval self) {
    return self.not_nan && isfinite(self.lo) && isfinite(self.hi);
}

// domain.rs:104-113
struct interval interval_join(struct interval self, struct interval other) {
    if (!self.not_nan || !other.not_nan)
        return interval_top();
    return (struct interval){.lo = fmin(self.lo, other.lo), .hi = fmax(self.hi, other.hi), .not_nan = true};
}

// domain.rs:115-124
struct interval interval_neg(struct interval self) {
    if (!self.not_nan)
        return interval_top();
    return (struct interval){.lo = -self.hi, .hi = -self.lo, .not_nan = true};
}

// domain.rs:126-155
struct interval interval_add(struct interval self, struct interval other) {
    if (!interval_is_finite(self) || !interval_is_finite(other))
        return interval_top();
    bool exact_lo =
        domain_is_exact_int(self.lo, MAX_EXACT_ADD) && domain_is_exact_int(other.lo, MAX_EXACT_ADD);
    bool exact_hi =
        domain_is_exact_int(self.hi, MAX_EXACT_ADD) && domain_is_exact_int(other.hi, MAX_EXACT_ADD);
    double lo = self.lo + other.lo;
    if (!exact_lo)
        lo = domain_round_down(lo);
    double hi = self.hi + other.hi;
    if (!exact_hi)
        hi = domain_round_up(hi);
    if (!isfinite(lo) || !isfinite(hi))
        return interval_top();
    return interval_from_range(lo, hi);
}

// domain.rs:157-159
struct interval interval_sub(struct interval self, struct interval other) {
    return interval_add(self, interval_neg(other));
}

// domain.rs:161-187
struct interval interval_mul(struct interval self, struct interval other) {
    if (!interval_is_finite(self) || !interval_is_finite(other))
        return interval_top();
    const double pairs[4][2] = {
        {self.lo, other.lo},
        {self.lo, other.hi},
        {self.hi, other.lo},
        {self.hi, other.hi},
    };
    double lo = INFINITY;
    double hi = -INFINITY;
    for (uint32_t i = 0; i < 4; i++) {
        double a = pairs[i][0], b = pairs[i][1];
        double p = a * b;
        if (!isfinite(p))
            return interval_top();
        bool exact = domain_is_exact_int(a, MAX_EXACT_MUL) && domain_is_exact_int(b, MAX_EXACT_MUL);
        lo = fmin(lo, exact ? p : domain_round_down(p));
        hi = fmax(hi, exact ? p : domain_round_up(p));
    }
    if (!isfinite(lo) || !isfinite(hi))
        return interval_top();
    return interval_from_range(lo, hi);
}

// domain.rs:189-214
struct interval interval_div(struct interval self, struct interval other) {
    if (!interval_is_finite(self) || !interval_is_finite(other) || (other.lo <= 0.0 && other.hi >= 0.0))
        return interval_top();
    const double pairs[4][2] = {
        {self.lo, other.lo},
        {self.lo, other.hi},
        {self.hi, other.lo},
        {self.hi, other.hi},
    };
    double lo = INFINITY;
    double hi = -INFINITY;
    for (uint32_t i = 0; i < 4; i++) {
        double q = pairs[i][0] / pairs[i][1];
        if (!isfinite(q))
            return interval_top();
        lo = fmin(lo, domain_round_down(q));
        hi = fmax(hi, domain_round_up(q));
    }
    if (!isfinite(lo) || !isfinite(hi))
        return interval_top();
    return interval_from_range(lo, hi);
}

// domain.rs:216-231
struct interval interval_rem(struct interval self, struct interval other) {
    if (!interval_is_finite(self) || !interval_is_finite(other) || (other.lo <= 0.0 && other.hi >= 0.0))
        return interval_top();
    double m = fmax(fabs(other.lo), fabs(other.hi));
    if (!isfinite(m))
        return interval_top();
    if (self.lo >= 0.0)
        return interval_from_range(0.0, fmin(self.hi, m));
    if (self.hi <= 0.0)
        return interval_from_range(fmax(self.lo, -m), 0.0);
    return interval_from_range(-m, m);
}

// domain.rs:234-243
struct interval interval_js_min(struct interval self, struct interval other) {
    if (!self.not_nan || !other.not_nan)
        return interval_top();
    return (struct interval){.lo = fmin(self.lo, other.lo), .hi = fmin(self.hi, other.hi), .not_nan = true};
}

// domain.rs:246-255
struct interval interval_js_max(struct interval self, struct interval other) {
    if (!self.not_nan || !other.not_nan)
        return interval_top();
    return (struct interval){.lo = fmax(self.lo, other.lo), .hi = fmax(self.hi, other.hi), .not_nan = true};
}

// domain.rs:258-273
struct interval interval_abs_of(struct interval self) {
    if (!self.not_nan)
        return interval_top();
    double lo = self.lo <= 0.0 && self.hi >= 0.0 ? 0.0 : fmin(fabs(self.lo), fabs(self.hi));
    double hi = fmax(fabs(self.lo), fabs(self.hi));
    return (struct interval){.lo = lo, .hi = hi, .not_nan = true};
}

// domain.rs:275-281
struct interval interval_floor(struct interval self) {
    if (!interval_is_finite(self))
        return interval_top();
    return interval_from_range(floor(self.lo), floor(self.hi));
}

// domain.rs:283-289
struct interval interval_ceil(struct interval self) {
    if (!interval_is_finite(self))
        return interval_top();
    return interval_from_range(ceil(self.lo), ceil(self.hi));
}

// domain.rs:291-300
struct interval interval_round(struct interval self) {
    if (!interval_is_finite(self))
        return interval_top();
    return interval_from_range(number_js_round(self.lo), number_js_round(self.hi));
}

// domain.rs:302-312
struct slice interval_describe(struct interval self) {
    if (!self.not_nan)
        return TEXT("possibly NaN or non-finite");
    if (!isfinite(self.lo) || !isfinite(self.hi))
        return format("unbounded [{}..{}]", self.lo, self.hi);
    if (self.lo == self.hi)
        return js(self.lo);
    return format("[{}..{}]", js(self.lo), js(self.hi));
}

// domain.rs:324-330
enum seq_fact seq_fact_join(enum seq_fact self, enum seq_fact other) {
    return self == other ? self : SEQ_FACT_UNKNOWN;
}

// domain.rs:340-345
struct var_fact var_fact_default(void) {
    return (struct var_fact){.num = interval_top(), .seq = SEQ_FACT_UNKNOWN};
}

// domain.rs:349-360
struct var_fact var_fact_from_kind(const struct refinement_kind *kind) {
    if (kind->kind == REFINEMENT_KIND_RANGE)
        return (struct var_fact){.num = interval_from_range(kind->range.min, kind->range.max),
                                 .seq = SEQ_FACT_UNKNOWN};
    return (struct var_fact){.num = interval_top(), .seq = SEQ_FACT_NON_EMPTY};
}

// domain.rs:362-370
struct var_fact var_fact_from_ty(const struct types_ty *ty) {
    if (ty->kind == TYPES_TY_NUMBER)
        return (struct var_fact){.num = interval_finite_any(), .seq = SEQ_FACT_UNKNOWN};
    return var_fact_default();
}

// domain.rs:372-377
struct var_fact var_fact_join(struct var_fact self, struct var_fact other) {
    return (struct var_fact){.num = interval_join(self.num, other.num),
                             .seq = seq_fact_join(self.seq, other.seq)};
}

// domain.rs:382-389
struct slice domain_describe_kind(const struct refinement_kind *kind) {
    if (kind->kind == REFINEMENT_KIND_RANGE)
        return format("{}..{}", js(kind->range.min), js(kind->range.max));
    return TEXT("!isEmpty");
}
