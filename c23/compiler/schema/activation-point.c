// kernel/schema/src/activation_point.rs
#include "schema.h"

static struct f32_f32_pair_schema_activation_point_axis_option_pair_option activation_point_share(
    float share, struct schema_activation_point_axis_option axis) {
    return (struct f32_f32_pair_schema_activation_point_axis_option_pair_option){true, {{share, 0.0f}, axis}};
}

static struct schema_activation_point_axis_option activation_point_axis(
    enum schema_activation_point_axis axis) {
    return (struct schema_activation_point_axis_option){true, axis};
}

static bool activation_point_keyword(struct slice word) {
    for (uint32_t i = 0; i < word.length; i++)
        if (!is_ascii_letter((uint8_t)word.at[i]))
            return false;
    return true;
}

// activation_point.rs:14-29
struct f32_f32_pair_schema_activation_point_axis_option_pair_option activation_point_place(
    struct slice word) {
    word = slice_ascii_lower(word);
    if (slice_is(word, "left"))
        return activation_point_share(0.0f, activation_point_axis(SCHEMA_ACTIVATION_POINT_AXIS_ACROSS));
    if (slice_is(word, "right"))
        return activation_point_share(1.0f, activation_point_axis(SCHEMA_ACTIVATION_POINT_AXIS_ACROSS));
    if (slice_is(word, "top"))
        return activation_point_share(0.0f, activation_point_axis(SCHEMA_ACTIVATION_POINT_AXIS_DOWN));
    if (slice_is(word, "bottom"))
        return activation_point_share(1.0f, activation_point_axis(SCHEMA_ACTIVATION_POINT_AXIS_DOWN));
    if (slice_is(word, "center"))
        return activation_point_share(0.5f, (struct schema_activation_point_axis_option){});
    if (slice_is(word, "0"))
        return activation_point_share(0.0f, (struct schema_activation_point_axis_option){});

    struct slice number = {};
    if (slice_strip_suffix(word, TEXT("%"), &number)) {
        struct f32_option share = num_css_f32(number);
        if (!share.some)
            return (struct f32_f32_pair_schema_activation_point_axis_option_pair_option){};
        return activation_point_share(share.value / 100.0f, (struct schema_activation_point_axis_option){});
    }
    if (!slice_strip_suffix(word, TEXT("px"), &number))
        return (struct f32_f32_pair_schema_activation_point_axis_option_pair_option){};
    struct f32_option offset = num_css_f32(number);
    if (!offset.some)
        return (struct f32_f32_pair_schema_activation_point_axis_option_pair_option){};
    return (struct f32_f32_pair_schema_activation_point_axis_option_pair_option){
        true, {{0.0f, offset.value}, (struct schema_activation_point_axis_option){}}};
}

// activation_point.rs:33-47
struct f32_f32_pair_x2_option activation_point_parse(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    if (!words.count || words.count > 2)
        return (struct f32_f32_pair_x2_option){};
    struct slice first = words.at[0];
    struct slice second = words.count == 2 ? words.at[1] : TEXT("center");

    struct f32_f32_pair_schema_activation_point_axis_option_pair_option first_place =
        activation_point_place(first);
    if (!first_place.some)
        return (struct f32_f32_pair_x2_option){};
    struct f32_f32_pair_schema_activation_point_axis_option_pair_option second_place =
        activation_point_place(second);
    if (!second_place.some)
        return (struct f32_f32_pair_x2_option){};

    struct f32_f32_pair a = first_place.value.first, b = second_place.value.first;
    struct schema_activation_point_axis_option a_axis = first_place.value.second;
    struct schema_activation_point_axis_option b_axis = second_place.value.second;
    bool a_across = a_axis.some && a_axis.value == SCHEMA_ACTIVATION_POINT_AXIS_ACROSS;
    bool a_down = a_axis.some && a_axis.value == SCHEMA_ACTIVATION_POINT_AXIS_DOWN;
    bool b_across = b_axis.some && b_axis.value == SCHEMA_ACTIVATION_POINT_AXIS_ACROSS;
    bool b_down = b_axis.some && b_axis.value == SCHEMA_ACTIVATION_POINT_AXIS_DOWN;
    if (!a_down && !b_across)
        return (struct f32_f32_pair_x2_option){true, {.at = {a, b}}};
    bool crossed = !a_across && !b_down;
    if (crossed && activation_point_keyword(first) && activation_point_keyword(second))
        return (struct f32_f32_pair_x2_option){true, {.at = {b, a}}};
    return (struct f32_f32_pair_x2_option){};
}
