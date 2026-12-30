// contract/lower/src/font_axes.rs
#include "lower.h"

// The big-endian u16 at `at`, when the bytes hold it.
static bool axes_u16_at(struct u8_list bytes, size_t at, uint16_t *out) {
    if (at > bytes.count || bytes.count - at < 2)
        return false;
    *out = (uint16_t)((bytes.at[at] << 8) | bytes.at[at + 1]);
    return true;
}

// The big-endian u32 at `at`, when the bytes hold it.
static bool axes_u32_at(struct u8_list bytes, size_t at, uint32_t *out) {
    if (at > bytes.count || bytes.count - at < 4)
        return false;
    *out = ((uint32_t)bytes.at[at] << 24) | ((uint32_t)bytes.at[at + 1] << 16)
           | ((uint32_t)bytes.at[at + 2] << 8) | bytes.at[at + 3];
    return true;
}

// 16.16 fixed point, as a signed number.
static bool axes_fixed_at(struct u8_list bytes, size_t at, float *out) {
    uint32_t raw = 0;
    if (!axes_u32_at(bytes, at, &raw))
        return false;
    *out = (float)(int32_t)raw / 65536.0f;
    return true;
}

// The table `fvar` of the sfnt's table directory, the first one whose range the file holds.
static bool axes_fvar(struct u8_list bytes, struct u8_list *out) {
    uint16_t tables = 0;
    if (!axes_u16_at(bytes, 4, &tables))
        return false;
    for (uint32_t i = 0; i < tables; i++) {
        size_t record = 12 + (size_t)i * 16;
        if (record > bytes.count || bytes.count - record < 4
            || !slice_is((struct slice){(const char *)bytes.at + record, 4}, "fvar"))
            continue;
        uint32_t offset = 0, length = 0;
        if (!axes_u32_at(bytes, record + 8, &offset) || !axes_u32_at(bytes, record + 12, &length))
            continue;
        if ((uint64_t)offset + length > bytes.count)
            continue;
        *out = SUBLIST(bytes, offset, offset + length);
        return true;
    }
    return false;
}

// font_axes.rs:18-66
struct axes font_axes_read(struct u8_list bytes) {
    struct axes axes = {};
    struct u8_list fvar = {};
    if (!axes_fvar(bytes, &fvar))
        return axes;
    uint16_t first = 0, count = 0, size = 0;
    if (!axes_u16_at(fvar, 4, &first) || !axes_u16_at(fvar, 8, &count) || !axes_u16_at(fvar, 10, &size))
        return axes;
    for (uint32_t i = 0; i < count; i++) {
        size_t at = first + (size_t)i * size;
        float min = 0, max = 0;
        if (at > fvar.count || fvar.count - at < 4 || !axes_fixed_at(fvar, at + 4, &min)
            || !axes_fixed_at(fvar, at + 12, &max))
            break;
        struct slice tag = {(const char *)fvar.at + at, 4};
        if (!(isfinite(min) && isfinite(max) && min <= max))
            continue;
        if (slice_is(tag, "wght"))
            axes.wght = (struct f32_x2_option){true, {{min, max}}};
        else if (slice_is(tag, "wdth"))
            axes.wdth = (struct f32_x2_option){true, {{min, max}}};
    }
    return axes;
}
