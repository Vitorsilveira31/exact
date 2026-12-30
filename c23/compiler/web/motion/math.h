#ifndef WEB_MOTION_MATH_H
#define WEB_MOTION_MATH_H
#include "../reader/math.h"
#include <stdint.h>
#include "../../../engine/real.h"

#define isinf __builtin_isinf
#define sqrt __builtin_sqrt
#define copysign __builtin_copysign
#define trunc __builtin_trunc
#define roundf(value) ((float)round(value))
#define truncf __builtin_truncf
#define fmax __builtin_fmax
#define fmin __builtin_fmin
#define M_PI 0x1.921fb54442d18p1
#define M_PI_2 0x1.921fb54442d18p0
#define M_PI_4 0x1.921fb54442d18p-1

static inline double round(double value) {
    double integral = trunc(value);
    return fabs(value - integral) >= 0.5 ? integral + copysign(1, value) : integral;
}

static inline double fmod(double value, double step) {
    if (!isfinite(value) || step == 0 || isnan(step))
        return NAN;
    double rest = fabs(value), unit = fabs(step);
    if (rest < unit)
        return value;
    double scale = unit;
    while (scale <= rest * 0.5 && isfinite(scale * 2))
        scale *= 2;
    while (scale >= unit) {
        if (rest >= scale)
            rest -= scale;
        scale *= 0.5;
    }
    return copysign(rest, value);
}

static inline double nextafter(double x, double y) {
    if (isnan(x) || isnan(y))
        return NAN;
    if (x == y)
        return y;
    if (!x)
        return copysign(0x1p-1074, y);
    union { double f; uint64_t bits; } n = {.f = x};
    n.bits += (x < y) == (x > 0) ? 1 : -1;
    return n.f;
}

static inline double tan(double angle) {
    return real_sin(angle) / real_cos(angle);
}

static inline double acos(double x) {
    return real_atan2(sqrt((1 - x) * (1 + x)), x);
}
#endif
