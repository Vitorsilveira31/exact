// Wasm's min and max propagate a NaN. C returns the numeric argument.
double fmax(double a, double b) {
    if (__builtin_isnan(a))
        return b;
    if (__builtin_isnan(b))
        return a;
    return a > b || (a == b && __builtin_signbit(b)) ? a : b;
}

double fmin(double a, double b) {
    if (__builtin_isnan(a))
        return b;
    if (__builtin_isnan(b))
        return a;
    return a < b || (a == b && __builtin_signbit(a)) ? a : b;
}
