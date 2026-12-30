// Elementary functions whose results have the same bits on every platform.
// The platform's `sqrt`, `floor`, `ceil`, `trunc`, `round` and `fmod` are exact
// and need no counterpart here.
#ifndef ENGINE_REAL_H
#define ENGINE_REAL_H

double real_sin(double x);
double real_cos(double x);
double real_exp(double x);
double real_expm1(double x);
double real_log(double x);
double real_pow(double x, double y);
double real_cbrt(double x);
double real_atan2(double y, double x);
double real_hypot(double x, double y);
#endif
