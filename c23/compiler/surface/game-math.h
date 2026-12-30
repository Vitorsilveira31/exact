#ifndef COMPILER_SURFACE_GAME_MATH_H
#define COMPILER_SURFACE_GAME_MATH_H

float game_sin(float x);
float game_cos(float x);
void game_sin_cos(float angle, float *s, float *c);
float game_sqrt(float x);
float game_atan2(float y, float x);
float game_round(float x);
// Logarithmic depth interpolation. Requires finite ratio >= 2 and 0 <= t <= 1.
float game_pow_ratio(float ratio, float t);

#endif
