// kernel/style/src/svg/transform.rs
#include "../style.h"

const struct transform_origin TRANSFORM_ORIGIN_SVG = {.x = {.kind = DIMENSION_POINTS, .points = 0.0f},
                                                      .y = {.kind = DIMENSION_POINTS, .points = 0.0f}};

// The axis a keyword of `transform-origin` sets: `left` and `right` horizontal, `top` and `bottom` vertical.
enum origin_axis {
    ORIGIN_NONE,
    ORIGIN_HORIZONTAL,
    ORIGIN_VERTICAL,
};

static struct dimension origin_percent(float percent) {
    return (struct dimension){.kind = DIMENSION_PERCENT, .percent = percent};
}

// transform.rs:51-66: one word of a position, with the axis of a keyword.
static bool origin_word(struct slice word, struct dimension *value, enum origin_axis *axis) {
    *axis = ORIGIN_NONE;
    if (slice_equal_ignore_case(word, TEXT("left"))) {
        *value = origin_percent(0.0f);
        *axis = ORIGIN_HORIZONTAL;
    } else if (slice_equal_ignore_case(word, TEXT("right"))) {
        *value = origin_percent(100.0f);
        *axis = ORIGIN_HORIZONTAL;
    } else if (slice_equal_ignore_case(word, TEXT("top"))) {
        *value = origin_percent(0.0f);
        *axis = ORIGIN_VERTICAL;
    } else if (slice_equal_ignore_case(word, TEXT("bottom"))) {
        *value = origin_percent(100.0f);
        *axis = ORIGIN_VERTICAL;
    } else if (slice_equal_ignore_case(word, TEXT("center"))) {
        *value = origin_percent(50.0f);
    } else {
        struct length_length_option length = length_length_parse(word);
        if (!length.some)
            return false;
        *value = length_length_dimension(length.value);
    }
    return true;
}

// transform.rs:23-28
struct transform_origin transform_origin_default(void) {
    return (struct transform_origin){.x = origin_percent(50.0f), .y = origin_percent(50.0f)};
}

// transform.rs:41-103
struct transform_origin_option transform_origin_parse(struct slice css) {
    struct slice_list words = slice_split_whitespace(css);
    if (words.count == 0 || words.count > 3)
        return (struct transform_origin_option){};
    if (words.count == 1) {
        struct dimension value = {};
        enum origin_axis axis = ORIGIN_NONE;
        if (!origin_word(words.at[0], &value, &axis))
            return (struct transform_origin_option){};
        struct dimension centre = origin_percent(50.0f);
        if (axis == ORIGIN_VERTICAL)
            return (struct transform_origin_option){true, {.x = centre, .y = value}};
        return (struct transform_origin_option){true, {.x = value, .y = centre}};
    }
    if (words.count == 3) {
        // Exact draws no depth, so the third length is a zero.
        struct length_length_option depth = length_length_parse(words.at[2]);
        if (!depth.some)
            return (struct transform_origin_option){};
        struct dimension zero = length_length_dimension(depth.value);
        if (zero.kind != DIMENSION_POINTS || zero.points != 0.0f)
            return (struct transform_origin_option){};
    }
    struct slice a = words.at[0], b = words.at[1];
    struct dimension va = {}, vb = {};
    enum origin_axis aa = ORIGIN_NONE, ab = ORIGIN_NONE;
    if (!origin_word(a, &va, &aa) || !origin_word(b, &vb, &ab))
        return (struct transform_origin_option){};
    // Keywords may come in either order; a length is always x then y (CSS Transforms 1 §6: `10px left` is no
    // origin).
    bool lengths = (aa == ORIGIN_NONE && !slice_equal_ignore_case(a, TEXT("center")))
                   || (ab == ORIGIN_NONE && !slice_equal_ignore_case(b, TEXT("center")));
    if (lengths && (aa == ORIGIN_VERTICAL || ab == ORIGIN_HORIZONTAL))
        return (struct transform_origin_option){};
    if (aa == ORIGIN_VERTICAL || ab == ORIGIN_HORIZONTAL) {
        // `top left`: swapped keywords.
        if (aa == ORIGIN_HORIZONTAL || ab == ORIGIN_VERTICAL)
            return (struct transform_origin_option){};
        return (struct transform_origin_option){true, {.x = vb, .y = va}};
    }
    return (struct transform_origin_option){true, {.x = va, .y = vb}};
}

// transform.rs:139-141
bool transform_origin_centred(const struct transform_origin *self) {
    struct transform_origin centre = transform_origin_default();
    return transform_origin_equal(self, &centre);
}
