// The freestanding reader uses only math operations that lower to Wasm instructions.
#ifndef COMPILER_WEB_READER_MATH_H
#define COMPILER_WEB_READER_MATH_H

#define isfinite __builtin_isfinite
#define fabs __builtin_fabs
#define floor __builtin_floor
#define ceil __builtin_ceil
#define isnan __builtin_isnan
#define signbit __builtin_signbit
#define fabsf __builtin_fabsf
#endif
