// apps/surface-meter/src/lib.rs
#ifndef COMPILER_SURFACE_METER_H
#define COMPILER_SURFACE_METER_H
#include <stdint.h>

struct surface_meter {
    float level, zoom;
};

struct surface_bar {
    float edges[4];
    uint8_t color[4];
};
static_assert(sizeof(struct surface_bar) == 20);

static inline struct surface_meter surface_meter_new(void) {
    return (struct surface_meter){.zoom = 1};
}

static inline void surface_meter_pinch(struct surface_meter *meter, float scale) {
    float zoom = meter->zoom * scale;
    meter->zoom = zoom < 1 ? 1 : zoom > 8 ? 8 : zoom;
}

static inline struct surface_bar surface_meter_bar(const struct surface_meter *meter) {
    return (struct surface_bar){{-1, -1, meter->level * meter->zoom * 2 - 1, 1}, {40, 180, 90, 255}};
}

static inline uint32_t meter_nearest_even(double x) {
    uint32_t whole = (uint32_t)x;
    double fraction = x - whole;
    return whole + (fraction > 0.5 || (fraction == 0.5 && (whole & 1)));
}

// Pinch updates name one decimal place. The initial record is {"zoom":1}.
static inline uint32_t surface_meter_record(const struct surface_meter *meter, char out[32]) {
    uint32_t tenth = meter_nearest_even((double)meter->zoom * 10);
    const char *prefix = "{\"zoom\":";
    uint32_t n = 0;
    while (prefix[n]) {
        out[n] = prefix[n];
        ++n;
    }
    out[n++] = '0' + tenth / 10;
    out[n++] = '.';
    out[n++] = '0' + tenth % 10;
    out[n++] = '}';
    out[n] = 0;
    return n;
}

static inline uint32_t surface_meter_description(const struct surface_meter *meter, char out[64]) {
    float percent = meter->level * 100;
    uint32_t n = 0;
    if (__builtin_signbit(percent) && !__builtin_isnan(percent)) {
        out[n++] = '-';
        percent = -percent;
    }
    if (!__builtin_isfinite(percent)) {
        const char *word = __builtin_isnan(percent) ? "NaN" : "inf";
        for (uint32_t i = 0; i < 3; ++i)
            out[n++] = word[i];
    } else {
        // Large finite floats are already integral. Keep their exact digits without libc.
        uint32_t shifts = 0;
        while (percent >= 0x1p31f) {
            percent *= 0.5f;
            ++shifts;
        }
        uint32_t value = meter_nearest_even(percent);
        uint8_t digits[40];
        uint32_t length = 0;
        do {
            digits[length++] = value % 10;
            value /= 10;
        } while (value);
        for (uint32_t i = 0; i < shifts; ++i) {
            uint32_t carry = 0;
            for (uint32_t j = 0; j < length; ++j) {
                uint32_t digit = 2 * digits[j] + carry;
                digits[j] = digit % 10;
                carry = digit / 10;
            }
            if (carry)
                digits[length++] = carry;
        }
        while (length)
            out[n++] = '0' + digits[--length];
    }
    const char *suffix = " percent";
    while (*suffix)
        out[n++] = *suffix++;
    out[n] = 0;
    return n;
}
#endif
