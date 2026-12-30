// kernel/schema/src/rotation.rs
#include "schema.h"

static struct f32_x3_f32_pair_option rotation_pair(float x, float y, float z, float angle) {
    return (struct f32_x3_f32_pair_option){true, {{{x, y, z}}, angle}};
}

// rotation.rs:5-18
struct f32_option rotation_angle(struct slice word) {
    static const struct slice UNITS[] = {TEXT("deg"), TEXT("grad"), TEXT("rad"), TEXT("turn")};
    // 180 / PI in single precision, as Rust computes it.
    static const float PER_DEGREE[] = {1.0f, 0.9f, 180.0f / 3.14159265f, 360.0f};
    struct slice lower = slice_ascii_lower(word);
    struct slice number = lower;
    float per_degree = 1.0f;
    for (uint32_t i = 0; i < 4; i++) {
        struct slice rest;
        if (slice_strip_suffix(lower, UNITS[i], &rest)) {
            number = rest;
            per_degree = PER_DEGREE[i];
            break;
        }
    }
    struct f32_option n = num_css_f32(number);
    if (!n.some)
        return (struct f32_option){};
    float degrees = n.value * per_degree;
    if (!isfinite(degrees))
        return (struct f32_option){};
    return (struct f32_option){true, degrees};
}

// A pair for `axis` (x, y or z) and the angle word; `None` when the axis is another word.
static struct f32_x3_f32_pair_option rotation_axis(struct slice axis, struct slice angle_word) {
    struct slice lower = slice_ascii_lower(axis);
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (slice_is(lower, "x"))
        x = 1.0f;
    else if (slice_is(lower, "y"))
        y = 1.0f;
    else if (slice_is(lower, "z"))
        z = 1.0f;
    else
        return (struct f32_x3_f32_pair_option){};
    struct f32_option angle = rotation_angle(angle_word);
    if (!angle.some)
        return (struct f32_x3_f32_pair_option){};
    return rotation_pair(x, y, z, angle.value);
}

// rotation.rs:21-50
struct f32_x3_f32_pair_option rotation_parse(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    if (words.count == 1) {
        if (slice_equal_ignore_case(words.at[0], TEXT("none")))
            return rotation_pair(0.0f, 0.0f, 1.0f, 0.0f);
        struct f32_option angle = rotation_angle(words.at[0]);
        if (!angle.some)
            return (struct f32_x3_f32_pair_option){};
        return rotation_pair(0.0f, 0.0f, 1.0f, angle.value);
    }
    if (words.count == 2) {
        // Each alternative of the or-pattern is tried in turn while its guard holds.
        if (rotation_angle(words.at[1]).some && words.at[0].length == 1)
            return rotation_axis(words.at[0], words.at[1]);
        if (rotation_angle(words.at[0]).some && words.at[1].length == 1)
            return rotation_axis(words.at[1], words.at[0]);
        return (struct f32_x3_f32_pair_option){};
    }
    if (words.count == 4) {
        // Four bare numbers use the existing axis-first order.
        struct slice first = words.at[0], second = words.at[1], third = words.at[2], last = words.at[3];
        struct slice axis[3], angle_word;
        if (num_is_css_number(first)) {
            axis[0] = first;
            axis[1] = second;
            axis[2] = third;
            angle_word = last;
        } else {
            axis[0] = second;
            axis[1] = third;
            axis[2] = last;
            angle_word = first;
        }
        struct f32_option x = num_css_f32(axis[0]);
        struct f32_option y = num_css_f32(axis[1]);
        struct f32_option z = num_css_f32(axis[2]);
        if (!x.some || !y.some || !z.some)
            return (struct f32_x3_f32_pair_option){};
        struct f32_option angle = rotation_angle(angle_word);
        if (!angle.some || (x.value == 0.0f && y.value == 0.0f && z.value == 0.0f))
            return (struct f32_x3_f32_pair_option){};
        return rotation_pair(x.value, y.value, z.value, angle.value);
    }
    return (struct f32_x3_f32_pair_option){};
}
