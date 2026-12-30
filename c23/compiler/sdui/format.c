// sdui/wire/src/format.rs (LLP 1210.000 D3.2)
#include "../base/flags.h"
#if EXACT_SDUI
#include "cells.h"

double sdui_canonical(double v) {
    if (v == 0)
        return 0;
    return isnan(v) ? bits_double(UINT64_C(0x7ff8000000000000)) : v;
}

bool sdui_canonical_eq(double a, double b) {
    return a == b || (isnan(a) && isnan(b));
}

// Up to 31 digits and ten separators fit with the sign, unit and fraction.
typedef unsigned __int128 magnitude;
static char *write_whole(char *out, magnitude whole, bool grouped) {
    char digits[41];
    size_t n = 0;
    do {
        if (grouped && n % 4 == 3)
            digits[n++] = ',';
        if (whole <= UINT64_MAX) {
            uint64_t small = (uint64_t)whole;
            digits[n++] = (char)('0' + small % 10);
            whole = small / 10;
        } else {
            digits[n++] = (char)('0' + whole % 10);
            whole /= 10;
        }
    } while (whole);
    while (n)
        *out++ = digits[--n];
    return out;
}

struct slice sdui_format_buffer(double v, uint8_t fmt, char buf[64]) {
    if (!isfinite(v) || fmt > SDUI_COMPACT)
        return TEXT("—");
    bool usd = fmt == SDUI_USD || fmt == SDUI_USD_WHOLE;
    unsigned decimals = 0;
    char suffix = 0;
    switch (fmt) {
    case SDUI_PLAIN:
        decimals = fabs(v) < 1e15 && fabs(v - trunc(v)) < 1e-12 ? 0 : 2;
        break;
    case SDUI_FIXED0:
    case SDUI_FIXED1:
    case SDUI_FIXED2:
        decimals = fmt - SDUI_FIXED0;
        break;
    case SDUI_USD:
        decimals = 2;
        break;
    case SDUI_PERCENT0:
    case SDUI_PERCENT1:
    case SDUI_PERCENT2:
        v *= 100;
        if (!isfinite(v))
            return TEXT("—%");
        decimals = fmt - SDUI_PERCENT0;
        suffix = '%';
        break;
    case SDUI_COMPACT:
        if (fabs(v) >= 1e9) {
            suffix = 'B';
            v /= 1e9;
        } else if (fabs(v) >= 1e6) {
            suffix = 'M';
            v /= 1e6;
        } else if (fabs(v) >= 1e3) {
            suffix = 'K';
            v /= 1e3;
        }
        decimals = suffix != 0;
        break;
    }
    unsigned scale = decimals == 2 ? 100 : decimals == 1 ? 10 : 1;
    double rounded = floor(fabs(v) * scale + 0.5 + 1e-12);
    magnitude whole;
    unsigned frac;
    if (rounded < 0x1p64) {
        uint64_t n = (uint64_t)rounded;
        whole = n / scale;
        frac = n % scale;
    } else {
        magnitude n = (magnitude)(rounded >= 1e30 ? 1e30 : rounded);
        whole = n / scale;
        frac = n % scale;
    }
    char *out = buf;
    if (v < 0 && rounded != 0)
        *out++ = '-';
    if (usd)
        *out++ = '$';
    out = write_whole(out, whole, usd);
    if (decimals && (fmt != SDUI_PLAIN || frac)) {
        *out++ = '.';
        if (decimals == 2)
            *out++ = (char)('0' + frac / 10);
        if (fmt != SDUI_PLAIN || frac % 10)
            *out++ = (char)('0' + frac % 10);
    }
    if (suffix)
        *out++ = suffix;
    return (struct slice){buf, (uint32_t)(out - buf)};
}

struct slice sdui_format_number(double v, uint8_t fmt) {
    char buf[64];
    return slice_copy(sdui_format_buffer(v, fmt, buf));
}
#endif
