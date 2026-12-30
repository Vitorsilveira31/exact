// Decimal text of binary64 numbers: the shortest form that reads back as the
// same number, forms with a fixed number of places, and correctly rounded
// reading. No table of powers is kept, since the Web build pays for each byte.
#ifndef ENGINE_NUMBER_H
#define ENGINE_NUMBER_H
#include "base.h"

static inline bool is_finite(double n) {
    return __builtin_isfinite(n);
}
static inline bool is_negative(double n) {
    return double_bits(n) >> 63;
}

// The significant digits of a positive finite number, which is
// 0.digits x 10^exponent. Of two equally near forms, `even` takes the one
// ending in an even digit and otherwise the larger one is taken.
uint64_t shortest_digits(double n, bool even, int *exponent);
uint64_t shortest_digits_single(float n, bool even, int *exponent);
// ECMA-262 Number::toString.
void put_number(struct builder *b, double n);
// The exact value rounded to `places` decimals. A tie goes to the even digit,
// or away from zero for `toFixed`.
enum halves : uint8_t { HALF_TO_EVEN, HALF_AWAY };
void put_fixed(struct builder *b, double n, uint32_t places, enum halves halves);

// Decimal text with an optional sign, point and exponent, or `inf`,
// `infinity` or `nan` in any case. The whole text has to match.
bool read_number(struct slice text, double *n);
bool read_single(struct slice text, float *n); // rounded once
// A decimal that text starts with, and how many bytes it takes. 0 if none.
uint32_t number_scan(struct slice text, double *n);
#endif
