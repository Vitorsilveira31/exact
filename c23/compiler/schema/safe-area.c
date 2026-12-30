// kernel/schema/src/safe_area.rs
#include "schema.h"

static const enum generated_prop_id SCROLL_PROPERTIES_1[] = {
    GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT,
    GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT,
    GENERATED_PROP_ID_SCROLL_CONTENT_INSET,
    GENERATED_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS,
    GENERATED_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS,
};
const struct generated_prop_id_list SCROLL_PROPERTIES = {(void *)SCROLL_PROPERTIES_1, 5, 0};
static const enum generated_prop_id MARGIN_PROPERTIES_1[] = {
    GENERATED_PROP_ID_LAYOUT_MARGINS,
    GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS,
    GENERATED_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS,
    GENERATED_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA,
};
const struct generated_prop_id_list MARGIN_PROPERTIES = {(void *)MARGIN_PROPERTIES_1, 4, 0};

static bool prop_in(enum generated_prop_id prop, struct generated_prop_id_list list) {
    EACH (p, list)
        if (*p == prop)
            return true;
    return false;
}

// The policy whose name is `value`, numbered from one in the order of `names`.
static struct inset_value_option inset_policy(struct slice value, struct slice_list names) {
    for (uint32_t i = 0; i < names.count; i++)
        if (slice_equal(names.at[i], value))
            return (struct inset_value_option){true, {.kind = INSET_VALUE_POLICY, .policy = i + 1}};
    return (struct inset_value_option){};
}

// safe_area.rs:16-57
struct ignore_option ignore_parse(struct slice words) {
    uint8_t regions = 0, edges = 0;
    struct slice_list tokens = slice_split_ascii_whitespace(words);
    uint32_t next = 0;
    bool align_bottom = false;
    while (next < tokens.count) {
        struct slice word = tokens.at[next++];
        if (slice_is(word, "align")) {
            // `align` takes exactly the word `bottom` and nothing after it.
            if (next >= tokens.count || !slice_is(tokens.at[next], "bottom") || next + 1 < tokens.count)
                return (struct ignore_option){};
            align_bottom = true;
            break;
        }
        uint8_t *mask;
        uint8_t bit;
        if (slice_is(word, "container")) {
            mask = &regions;
            bit = 1;
        } else if (slice_is(word, "keyboard")) {
            mask = &regions;
            bit = 2;
        } else if (slice_is(word, "top")) {
            mask = &edges;
            bit = 1;
        } else if (slice_is(word, "right")) {
            mask = &edges;
            bit = 2;
        } else if (slice_is(word, "bottom")) {
            mask = &edges;
            bit = 4;
        } else if (slice_is(word, "left")) {
            mask = &edges;
            bit = 8;
        } else {
            return (struct ignore_option){};
        }
        if ((*mask & bit) != 0)
            return (struct ignore_option){};
        *mask |= bit;
    }
    if (regions == 0 && edges == 0)
        return (struct ignore_option){};
    if (edges == 0)
        edges = 15;
    if (align_bottom && edges != 4)
        return (struct ignore_option){};
    struct ignore policy = {
        .container = regions == 2 ? 0 : edges,
        .keyboard = regions != 1 && (edges & 4) != 0,
        .align_bottom = align_bottom,
    };
    return (struct ignore_option){true, policy};
}

// safe_area.rs:60-64
uint16_t ignore_bits(struct ignore self) {
    return (uint16_t)self.container | ((uint16_t)self.keyboard << 4) | ((uint16_t)self.align_bottom << 5);
}

// safe_area.rs:68-81
struct ignore_option ignore_from_plan(struct slice value) {
    if (slice_is(value, "auto"))
        return (struct ignore_option){true, {}};
    if (slice_is(value, "none"))
        return (struct ignore_option){true, {.container = 15}};
    struct ignore_option policy = ignore_parse(value);
    if (!policy.some)
        return (struct ignore_option){};
    bool keyboard_word = false;
    struct slice_list words = slice_split_ascii_whitespace(value);
    EACH (word, words)
        if (slice_is(*word, "keyboard"))
            keyboard_word = true;
    policy.value.keyboard = policy.value.keyboard && keyboard_word;
    return policy;
}

// safe_area.rs:100-115
struct safe_area_policy_option safe_area_policy_from_plan(struct slice value, float auto_) {
    struct slice declaration, waiver;
    if (slice_split_once(value, TEXT(" / "), &declaration, &waiver)) {
        struct slice target, edges;
        if (!slice_split_once(declaration, TEXT(" "), &target, &edges))
            return (struct safe_area_policy_option){};
        struct ignore_option waive = ignore_from_plan(waiver);
        if (!waive.some)
            return (struct safe_area_policy_option){};
        struct i16_x4_option values = safe_area_additional(edges);
        if (!values.some)
            return (struct safe_area_policy_option){};
        if (slice_is(target, "additional"))
            return (struct safe_area_policy_option){
                true, {.kind = SAFE_AREA_POLICY_ADDITIONAL, .additional = {waive.value, values.value}}};
        if (slice_is(target, "controller"))
            return (struct safe_area_policy_option){
                true, {.kind = SAFE_AREA_POLICY_CONTROLLER, .controller = {waive.value, values.value}}};
        return (struct safe_area_policy_option){};
    }
    struct slice lengths;
    if (slice_strip_prefix(value, TEXT("padding "), &lengths)) {
        struct u16_x4_option pad = safe_area_padding(lengths, auto_);
        if (!pad.some)
            return (struct safe_area_policy_option){};
        return (struct safe_area_policy_option){true,
                                                {.kind = SAFE_AREA_POLICY_PADDING, .padding = pad.value}};
    }
    struct ignore_option waive = ignore_from_plan(value);
    if (!waive.some)
        return (struct safe_area_policy_option){};
    return (struct safe_area_policy_option){true, {.kind = SAFE_AREA_POLICY_IGNORE, .ignore = waive.value}};
}

// safe_area.rs:119-125
struct i16_x4_option safe_area_additional(struct slice value) {
    struct f32_x4_option lengths = safe_area_lengths(value, false, (struct f32_option){});
    if (!lengths.some)
        return (struct i16_x4_option){};
    struct i16_x4 edges = {};
    for (uint32_t i = 0; i < 4; i++) {
        float n = lengths.value.at[i];
        float units = n * 64.0f + copysignf(1.0f, n) * 0.5f;
        // Truncation to i32 then the i16 range check: these bounds admit exactly the values that pass it.
        if (!(units > -32769.0f && units < 32768.0f))
            return (struct i16_x4_option){};
        edges.at[i] = (int16_t)units;
    }
    return (struct i16_x4_option){true, edges};
}

// safe_area.rs:129-138
struct u16_x4_option safe_area_padding(struct slice value, float auto_) {
    struct f32_x4_option lengths = safe_area_lengths(value, false, (struct f32_option){true, auto_});
    if (!lengths.some)
        return (struct u16_x4_option){};
    struct u16_x4 edges = {};
    for (uint32_t i = 0; i < 4; i++) {
        float n = lengths.value.at[i];
        if (n < 0.0f)
            return (struct u16_x4_option){};
        float units = n * 64.0f + 0.5f;
        if (!(units < 65536.0f))
            return (struct u16_x4_option){};
        edges.at[i] = (uint16_t)units;
    }
    return (struct u16_x4_option){true, edges};
}

// safe_area.rs:169-201
struct inset_value_option safe_area_inset_value(enum generated_prop_id prop, struct slice value) {
    value = slice_trim(value);
    if (slice_is(value, "unset")
        && (prop_in(prop, SCROLL_PROPERTIES) || prop_in(prop, MARGIN_PROPERTIES)
            || prop == GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS))
        return (struct inset_value_option){true, {.kind = INSET_VALUE_UNSET}};
    switch (prop) {
    case GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT:
        return inset_policy(value, LIST_OF(struct slice_list, TEXT("automatic"), TEXT("scrollable-axes"),
                                           TEXT("always"), TEXT("never")));
    case GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT:
        return inset_policy(value, LIST_OF(struct slice_list, TEXT("auto"), TEXT("none")));
    case GENERATED_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA:
    case GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS:
        return inset_policy(value, LIST_OF(struct slice_list, TEXT("true"), TEXT("false")));
    case GENERATED_PROP_ID_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS:
    case GENERATED_PROP_ID_SCROLL_CONTENT_INSET:
    case GENERATED_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS:
    case GENERATED_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS: {
        bool points =
            prop == GENERATED_PROP_ID_LAYOUT_MARGINS || prop == GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS;
        struct f32_x4_option edges = safe_area_lengths(value, points, (struct f32_option){});
        if (!edges.some)
            return (struct inset_value_option){};
        return (struct inset_value_option){true, {.kind = INSET_VALUE_EDGES, .edges = edges.value}};
    }
    default:
        return (struct inset_value_option){};
    }
}

// safe_area.rs:203-231
struct f32_x4_option safe_area_lengths(struct slice value, bool points, struct f32_option auto_) {
    struct f32_x4 edges = {};
    uint32_t count = 0;
    struct slice_list tokens = slice_split_ascii_whitespace(value);
    EACH (token, tokens) {
        float length;
        if (slice_is(*token, "auto")) {
            if (!auto_.some)
                return (struct f32_x4_option){};
            length = auto_.value;
        } else {
            struct slice number = *token;
            struct slice rest;
            if (slice_strip_suffix(*token, TEXT("px"), &rest))
                number = rest;
            if (!slice_f32(number, &length))
                return (struct f32_x4_option){};
            if (!points && length != 0.0f && slice_equal(number, *token))
                return (struct f32_x4_option){};
        }
        if (!isfinite(length))
            return (struct f32_x4_option){};
        if (count >= 4)
            return (struct f32_x4_option){};
        edges.at[count++] = length;
    }
    float t = edges.at[0], r = edges.at[1], b = edges.at[2], l = edges.at[3];
    switch (count) {
    case 1:
        return (struct f32_x4_option){true, {{t, t, t, t}}};
    case 2:
        return (struct f32_x4_option){true, {{t, r, t, r}}};
    case 3:
        return (struct f32_x4_option){true, {{t, r, b, r}}};
    case 4:
        return (struct f32_x4_option){true, {{t, r, b, l}}};
    default:
        return (struct f32_x4_option){};
    }
}
