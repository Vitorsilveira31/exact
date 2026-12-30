// Copies, equality and order of the types of color.h.
#include "color.h"

struct calc_kind calc_kind_clone(struct calc_kind x) {
    return x;
}
bool calc_kind_equal(struct calc_kind a, struct calc_kind b) {
    return offset_x3_equal(&a.value, &b.value);
}
int calc_kind_compare(struct calc_kind a, struct calc_kind b) {
    return offset_x3_compare(&a.value, &b.value);
}
struct hue hue_clone(struct hue x) {
    return x;
}
bool hue_equal(struct hue a, struct hue b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case HUE_OWN:
        return a.own == b.own;
    default:
        return true;
    }
}
int hue_compare(struct hue a, struct hue b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case HUE_OWN: {
        return (a.own > b.own) - (a.own < b.own);
    }
    default:
        return 0;
    }
}
struct formula formula_clone(const struct formula *x) {
    return *x;
}
bool formula_equal(const struct formula *a, const struct formula *b) {
    return a->l == b->l && a->a == b->a && a->c0 == b->c0 && a->c1 == b->c1 && a->peak == b->peak && a->n == b->n && hue_equal(a->hue, b->hue);
}
int formula_compare(const struct formula *a, const struct formula *b) {
    int order = (a->l > b->l) - (a->l < b->l);
    if (!order) order = (a->a > b->a) - (a->a < b->a);
    if (!order) order = (a->c0 > b->c0) - (a->c0 < b->c0);
    if (!order) order = (a->c1 > b->c1) - (a->c1 < b->c1);
    if (!order) order = (a->peak > b->peak) - (a->peak < b->peak);
    if (!order) order = (a->n > b->n) - (a->n < b->n);
    return order ? order : hue_compare(a->hue, b->hue);
}
struct rgba8 rgba8_clone(struct rgba8 x) {
    return x;
}
bool rgba8_equal(struct rgba8 a, struct rgba8 b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
int rgba8_compare(struct rgba8 a, struct rgba8 b) {
    int order = (a.r > b.r) - (a.r < b.r);
    if (!order) order = (a.g > b.g) - (a.g < b.g);
    if (!order) order = (a.b > b.b) - (a.b < b.b);
    return order ? order : (a.a > b.a) - (a.a < b.a);
}
struct legacy_arg legacy_arg_clone(struct legacy_arg x) {
    return x;
}
bool legacy_arg_equal(struct legacy_arg a, struct legacy_arg b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LEGACY_ARG_NUM:
        return a.num == b.num;
    case LEGACY_ARG_PCT:
        return a.pct == b.pct;
    case LEGACY_ARG_ANGLE:
        return a.angle == b.angle;
    default:
        return true;
    }
}
int legacy_arg_compare(struct legacy_arg a, struct legacy_arg b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LEGACY_ARG_NUM: {
        return (a.num > b.num) - (a.num < b.num);
    }
    case LEGACY_ARG_PCT: {
        return (a.pct > b.pct) - (a.pct < b.pct);
    }
    case LEGACY_ARG_ANGLE: {
        return (a.angle > b.angle) - (a.angle < b.angle);
    }
    default:
        return 0;
    }
}
struct wide wide_clone(const struct wide *x) {
    return *x;
}
bool wide_equal(const struct wide *a, const struct wide *b) {
    return a->space == b->space && f64_x3_equal(&a->c, &b->c) && a->alpha == b->alpha && bool_x4_equal(&a->missing, &b->missing);
}
int wide_compare(const struct wide *a, const struct wide *b) {
    int order = (a->space > b->space) - (a->space < b->space);
    if (!order) order = f64_x3_compare(&a->c, &b->c);
    if (!order) order = (a->alpha > b->alpha) - (a->alpha < b->alpha);
    return order ? order : bool_x4_compare(&a->missing, &b->missing);
}
struct color_parsed color_parsed_clone(const struct color_parsed *x) {
    return *x;
}
bool color_parsed_equal(const struct color_parsed *a, const struct color_parsed *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case COLOR_PARSED_LEGACY:
        return rgba8_equal(a->legacy.srgb, b->legacy.srgb) && wide_equal(&a->legacy.wide, &b->legacy.wide);
    case COLOR_PARSED_WIDE:
        return wide_equal(&a->wide, &b->wide);
    default:
        return true;
    }
}
int color_parsed_compare(const struct color_parsed *a, const struct color_parsed *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case COLOR_PARSED_LEGACY: {
        int order = rgba8_compare(a->legacy.srgb, b->legacy.srgb);
        return order ? order : wide_compare(&a->legacy.wide, &b->legacy.wide);
    }
    case COLOR_PARSED_WIDE: {
        return wide_compare(&a->wide, &b->wide);
    }
    default:
        return 0;
    }
}
struct interpolation interpolation_clone(struct interpolation x) {
    return x;
}
bool interpolation_equal(struct interpolation a, struct interpolation b) {
    return a.space == b.space && a.hue == b.hue;
}
int interpolation_compare(struct interpolation a, struct interpolation b) {
    int order = (a.space > b.space) - (a.space < b.space);
    return order ? order : (a.hue > b.hue) - (a.hue < b.hue);
}
struct mix_end mix_end_clone(const struct mix_end *x) {
    return *x;
}
bool mix_end_equal(const struct mix_end *a, const struct mix_end *b) {
    return f64_x3_equal(&a->c, &b->c) && a->alpha == b->alpha && bool_x4_equal(&a->missing, &b->missing) && a->written == b->written;
}
int mix_end_compare(const struct mix_end *a, const struct mix_end *b) {
    int order = f64_x3_compare(&a->c, &b->c);
    if (!order) order = (a->alpha > b->alpha) - (a->alpha < b->alpha);
    if (!order) order = bool_x4_compare(&a->missing, &b->missing);
    return order ? order : (a->written > b->written) - (a->written < b->written);
}
struct formula_slice_pair formula_slice_pair_clone(const struct formula_slice_pair *x) {
    return *x;
}
bool formula_slice_pair_equal(const struct formula_slice_pair *a, const struct formula_slice_pair *b) {
    return formula_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int formula_slice_pair_compare(const struct formula_slice_pair *a, const struct formula_slice_pair *b) {
    int order = formula_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct formula_slice_pair_option formula_slice_pair_option_clone(struct formula_slice_pair_option x) {
    return x;
}
bool formula_slice_pair_option_equal(struct formula_slice_pair_option a, struct formula_slice_pair_option b) {
    return a.some == b.some && (!a.some || formula_slice_pair_equal(&a.value, &b.value));
}
int formula_slice_pair_option_compare(struct formula_slice_pair_option a, struct formula_slice_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return formula_slice_pair_compare(&a.value, &b.value);
}
struct rgba8_option rgba8_option_clone(struct rgba8_option x) {
    return x;
}
bool rgba8_option_equal(struct rgba8_option a, struct rgba8_option b) {
    return a.some == b.some && (!a.some || rgba8_equal(a.value, b.value));
}
int rgba8_option_compare(struct rgba8_option a, struct rgba8_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rgba8_compare(a.value, b.value);
}
struct legacy_arg_option legacy_arg_option_clone(struct legacy_arg_option x) {
    return x;
}
bool legacy_arg_option_equal(struct legacy_arg_option a, struct legacy_arg_option b) {
    return a.some == b.some && (!a.some || legacy_arg_equal(a.value, b.value));
}
int legacy_arg_option_compare(struct legacy_arg_option a, struct legacy_arg_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return legacy_arg_compare(a.value, b.value);
}
struct rgba8_f64_x3_bool_x4_legacy_space_tuple rgba8_f64_x3_bool_x4_legacy_space_tuple_clone(const struct rgba8_f64_x3_bool_x4_legacy_space_tuple *x) {
    return *x;
}
bool rgba8_f64_x3_bool_x4_legacy_space_tuple_equal(const struct rgba8_f64_x3_bool_x4_legacy_space_tuple *a, const struct rgba8_f64_x3_bool_x4_legacy_space_tuple *b) {
    return rgba8_equal(a->first, b->first) && f64_x3_equal(&a->second, &b->second) && bool_x4_equal(&a->third, &b->third) && a->fourth == b->fourth;
}
int rgba8_f64_x3_bool_x4_legacy_space_tuple_compare(const struct rgba8_f64_x3_bool_x4_legacy_space_tuple *a, const struct rgba8_f64_x3_bool_x4_legacy_space_tuple *b) {
    int order = rgba8_compare(a->first, b->first);
    if (!order) order = f64_x3_compare(&a->second, &b->second);
    if (!order) order = bool_x4_compare(&a->third, &b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option rgba8_f64_x3_bool_x4_legacy_space_tuple_option_clone(struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option x) {
    return x;
}
bool rgba8_f64_x3_bool_x4_legacy_space_tuple_option_equal(struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option a, struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option b) {
    return a.some == b.some && (!a.some || rgba8_f64_x3_bool_x4_legacy_space_tuple_equal(&a.value, &b.value));
}
int rgba8_f64_x3_bool_x4_legacy_space_tuple_option_compare(struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option a, struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return rgba8_f64_x3_bool_x4_legacy_space_tuple_compare(&a.value, &b.value);
}
struct mix_kind_x3 mix_kind_x3_clone(const struct mix_kind_x3 *x) {
    return *x;
}
bool mix_kind_x3_equal(const struct mix_kind_x3 *a, const struct mix_kind_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int mix_kind_x3_compare(const struct mix_kind_x3 *a, const struct mix_kind_x3 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct f32_wide_pair_list f32_wide_pair_list_clone(struct f32_wide_pair_list x) {
    struct f32_wide_pair_list copy = COPY(x);
    return copy;
}
bool f32_wide_pair_list_equal(struct f32_wide_pair_list a, struct f32_wide_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(f32_wide_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int f32_wide_pair_list_compare(struct f32_wide_pair_list a, struct f32_wide_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = f32_wide_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct f32_wide_pair f32_wide_pair_clone(const struct f32_wide_pair *x) {
    return *x;
}
bool f32_wide_pair_equal(const struct f32_wide_pair *a, const struct f32_wide_pair *b) {
    return a->first == b->first && wide_equal(&a->second, &b->second);
}
int f32_wide_pair_compare(const struct f32_wide_pair *a, const struct f32_wide_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : wide_compare(&a->second, &b->second);
}
struct color_parsed_option color_parsed_option_clone(struct color_parsed_option x) {
    return x;
}
bool color_parsed_option_equal(struct color_parsed_option a, struct color_parsed_option b) {
    return a.some == b.some && (!a.some || color_parsed_equal(&a.value, &b.value));
}
int color_parsed_option_compare(struct color_parsed_option a, struct color_parsed_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return color_parsed_compare(&a.value, &b.value);
}
struct wide_option wide_option_clone(struct wide_option x) {
    return x;
}
bool wide_option_equal(struct wide_option a, struct wide_option b) {
    return a.some == b.some && (!a.some || wide_equal(&a.value, &b.value));
}
int wide_option_compare(struct wide_option a, struct wide_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wide_compare(&a.value, &b.value);
}
struct space_option space_option_clone(struct space_option x) {
    return x;
}
bool space_option_equal(struct space_option a, struct space_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int space_option_compare(struct space_option a, struct space_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct interpolation_size_pair interpolation_size_pair_clone(struct interpolation_size_pair x) {
    return x;
}
bool interpolation_size_pair_equal(struct interpolation_size_pair a, struct interpolation_size_pair b) {
    return interpolation_equal(a.first, b.first) && a.second == b.second;
}
int interpolation_size_pair_compare(struct interpolation_size_pair a, struct interpolation_size_pair b) {
    int order = interpolation_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct interpolation_size_pair_option interpolation_size_pair_option_clone(struct interpolation_size_pair_option x) {
    return x;
}
bool interpolation_size_pair_option_equal(struct interpolation_size_pair_option a, struct interpolation_size_pair_option b) {
    return a.some == b.some && (!a.some || interpolation_size_pair_equal(a.value, b.value));
}
int interpolation_size_pair_option_compare(struct interpolation_size_pair_option a, struct interpolation_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return interpolation_size_pair_compare(a.value, b.value);
}
struct mix_space_option mix_space_option_clone(struct mix_space_option x) {
    return x;
}
bool mix_space_option_equal(struct mix_space_option a, struct mix_space_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int mix_space_option_compare(struct mix_space_option a, struct mix_space_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct interpolation_option interpolation_option_clone(struct interpolation_option x) {
    return x;
}
bool interpolation_option_equal(struct interpolation_option a, struct interpolation_option b) {
    return a.some == b.some && (!a.some || interpolation_equal(a.value, b.value));
}
int interpolation_option_compare(struct interpolation_option a, struct interpolation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return interpolation_compare(a.value, b.value);
}
struct interpolation_f32_wide_pair_list_pair interpolation_f32_wide_pair_list_pair_clone(const struct interpolation_f32_wide_pair_list_pair *x) {
    struct interpolation_f32_wide_pair_list_pair copy = *x;
    copy.second = f32_wide_pair_list_clone(copy.second);
    return copy;
}
bool interpolation_f32_wide_pair_list_pair_equal(const struct interpolation_f32_wide_pair_list_pair *a, const struct interpolation_f32_wide_pair_list_pair *b) {
    return interpolation_equal(a->first, b->first) && f32_wide_pair_list_equal(a->second, b->second);
}
int interpolation_f32_wide_pair_list_pair_compare(const struct interpolation_f32_wide_pair_list_pair *a, const struct interpolation_f32_wide_pair_list_pair *b) {
    int order = interpolation_compare(a->first, b->first);
    return order ? order : f32_wide_pair_list_compare(a->second, b->second);
}
struct interpolation_f32_wide_pair_list_pair_option interpolation_f32_wide_pair_list_pair_option_clone(struct interpolation_f32_wide_pair_list_pair_option x) {
    struct interpolation_f32_wide_pair_list_pair_option copy = x;
    if (copy.some) copy.value = interpolation_f32_wide_pair_list_pair_clone(&copy.value);
    return copy;
}
bool interpolation_f32_wide_pair_list_pair_option_equal(struct interpolation_f32_wide_pair_list_pair_option a, struct interpolation_f32_wide_pair_list_pair_option b) {
    return a.some == b.some && (!a.some || interpolation_f32_wide_pair_list_pair_equal(&a.value, &b.value));
}
int interpolation_f32_wide_pair_list_pair_option_compare(struct interpolation_f32_wide_pair_list_pair_option a, struct interpolation_f32_wide_pair_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return interpolation_f32_wide_pair_list_pair_compare(&a.value, &b.value);
}
struct formula_option formula_option_clone(struct formula_option x) {
    return x;
}
bool formula_option_equal(struct formula_option a, struct formula_option b) {
    return a.some == b.some && (!a.some || formula_equal(&a.value, &b.value));
}
int formula_option_compare(struct formula_option a, struct formula_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return formula_compare(&a.value, &b.value);
}
struct mix_space_slice_x3_pair mix_space_slice_x3_pair_clone(const struct mix_space_slice_x3_pair *x) {
    return *x;
}
bool mix_space_slice_x3_pair_equal(const struct mix_space_slice_x3_pair *a, const struct mix_space_slice_x3_pair *b) {
    return a->first == b->first && slice_x3_equal(&a->second, &b->second);
}
int mix_space_slice_x3_pair_compare(const struct mix_space_slice_x3_pair *a, const struct mix_space_slice_x3_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_x3_compare(&a->second, &b->second);
}
struct mix_space_slice_x3_pair_option mix_space_slice_x3_pair_option_clone(struct mix_space_slice_x3_pair_option x) {
    return x;
}
bool mix_space_slice_x3_pair_option_equal(struct mix_space_slice_x3_pair_option a, struct mix_space_slice_x3_pair_option b) {
    return a.some == b.some && (!a.some || mix_space_slice_x3_pair_equal(&a.value, &b.value));
}
int mix_space_slice_x3_pair_option_compare(struct mix_space_slice_x3_pair_option a, struct mix_space_slice_x3_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mix_space_slice_x3_pair_compare(&a.value, &b.value);
}
