#ifndef EXACT_WEB_GAME_MATH_H
#define EXACT_WEB_GAME_MATH_H
#ifndef NAN
#define NAN __builtin_nanf("")
#endif
#ifndef INFINITY
#define INFINITY __builtin_inff()
#endif
#include "../../../web/motion/math.h"
static inline float fmaxf(float a, float b) {
    if (isnan(a))
        return b;
    return isnan(b) ? a : __builtin_wasm_max_f32(a, b);
}
static inline float fminf(float a, float b) {
    if (isnan(a))
        return b;
    return isnan(b) ? a : __builtin_wasm_min_f32(a, b);
}
#define floorf __builtin_floorf
#define ceilf __builtin_ceilf
#define copysignf __builtin_copysignf
#define sqrtf __builtin_sqrtf
#define exp(x) real_exp(x)
#endif
