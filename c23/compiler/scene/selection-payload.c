// scene/src/selection_payload.rs
#include "scene.h"

// selection_payload.rs:12-19
struct range_mode_option range_mode_parse(struct slice word) {
    if (slice_is(word, "none"))
        return (struct range_mode_option){true, RANGE_MODE_NONE};
    if (slice_is(word, "forward"))
        return (struct range_mode_option){true, RANGE_MODE_FORWARD};
    if (slice_is(word, "backward"))
        return (struct range_mode_option){true, RANGE_MODE_BACKWARD};
    return (struct range_mode_option){};
}

// The next word of the header, or false when there is none.
static bool selection_word_next(struct slice_list words, uint32_t *at, struct slice *word) {
    if (*at >= words.count)
        return false;
    *word = words.at[(*at)++];
    return true;
}

// The next word of the header, read as a number.
static bool selection_word_number(struct slice_list words, uint32_t *at, double *out) {
    struct slice word;
    return selection_word_next(words, at, &word) && slice_f64(word, out);
}

// `text.split_at_checked(at)`: false past the end or inside a character.
static bool selection_boundary(struct slice text, size_t at) {
    if (at > text.length)
        return false;
    return at == text.length || ((uint8_t)text.at[at] & 0xC0) != 0x80;
}

// selection_payload.rs:36-106
struct selection_payload_plan_value_option selection_payload_plan_value_decode(
    struct slice raw, bool replacing, bool field, bool secure,
    struct plan_value (*fragment)(void *context, struct f64_x4), void *context) {
    // Only the header is delimited. Both strings can contain newlines.
    struct size_option held = {};
    struct slice_option replacement = {};
    struct slice body = raw;
    if (replacing) {
        struct slice size, text;
        if (!slice_split_once(raw, TEXT("\n"), &size, &text))
            return (struct selection_payload_plan_value_option){};
        struct slice digits;
        if (slice_strip_prefix(size, TEXT("="), &digits)) {
            if (!slice_size(digits, &held.value))
                return (struct selection_payload_plan_value_option){};
            held.some = true;
            body = text;
        } else {
            size_t split;
            if (!slice_size(size, &split) || !selection_boundary(text, split))
                return (struct selection_payload_plan_value_option){};
            replacement = (struct slice_option){true, {text.at, (uint32_t)split}};
            body = slice_from(text, (uint32_t)split);
        }
    }
    struct slice header, text;
    if (!slice_split_once(body, TEXT("\n"), &header, &text))
        return (struct selection_payload_plan_value_option){};
    struct slice_list words = slice_split_ascii_whitespace(header);
    uint32_t at = 0;
    struct slice word, direction;
    uint32_t start, end;
    if (!selection_word_next(words, &at, &word) || !slice_u32(word, &start))
        return (struct selection_payload_plan_value_option){};
    if (!selection_word_next(words, &at, &word) || !slice_u32(word, &end))
        return (struct selection_payload_plan_value_option){};
    if (!selection_word_next(words, &at, &direction) || !range_mode_parse(direction).some)
        return (struct selection_payload_plan_value_option){};
    if (!selection_word_next(words, &at, &word))
        return (struct selection_payload_plan_value_option){};
    bool measure = replacing && field && slice_is(word, "measure");
    bool change = !replacing && slice_is(word, "change");
    if (!measure && !change)
        return (struct selection_payload_plan_value_option){};
    struct slice_option name = {};
    if (at < words.count && slice_starts(words.at[at], TEXT("#"))) {
        name = (struct slice_option){true, slice_from(words.at[at], 1)};
        at++;
    }
    if (end < start)
        return (struct selection_payload_plan_value_option){};
    uint32_t length = end - start;
    if (secure && !replacing) {
        if (text.length)
            return (struct selection_payload_plan_value_option){};
    } else if (field) {
        // Walk the prefix and range once. A cut through a surrogate pair underflows.
        uint32_t consumed = 0;
        for (int part = 0; part < 2; part++) {
            uint32_t units = part == 0 ? start : length;
            while (units > 0) {
                if (consumed >= text.length)
                    return (struct selection_payload_plan_value_option){};
                uint32_t code = next_code_point(text, &consumed);
                uint32_t width = code >= 0x10000 ? 2 : 1;
                if (units < width)
                    return (struct selection_payload_plan_value_option){};
                units -= width;
            }
        }
        if (held.some) {
            if (consumed < held.value)
                return (struct selection_payload_plan_value_option){};
            size_t from = consumed - held.value;
            if (!selection_boundary(text, from))
                return (struct selection_payload_plan_value_option){};
            replacement = (struct slice_option){true, {text.at + from, (uint32_t)(consumed - from)}};
        }
    } else if (utf16_length(text) != length) {
        return (struct selection_payload_plan_value_option){};
    }
    struct plan_value_list fragments = {};
    for (uint32_t index = 0; at < words.count; index++) {
        struct slice x = words.at[at++];
        struct f64_x4 rect = {};
        if (!slice_f64(x, &rect.at[0]) || !selection_word_number(words, &at, &rect.at[1])
            || !selection_word_number(words, &at, &rect.at[2])
            || !selection_word_number(words, &at, &rect.at[3]))
            return (struct selection_payload_plan_value_option){};
        if (secure || replacing || index == 256)
            return (struct selection_payload_plan_value_option){};
        if (rect.at[2] < 0. || rect.at[3] <= 0.)
            return (struct selection_payload_plan_value_option){};
        for (int k = 0; k < 4; k++) {
            if (!isfinite(rect.at[k]))
                return (struct selection_payload_plan_value_option){};
        }
        if (!field && start != end)
            PUSH(&fragments, fragment(context, rect));
    }
    struct selection_payload_plan_value value = {
        .text = text,
        .replacement = replacement,
        .offsets = {.at = {start, end}},
        .direction = direction,
        .name = name,
        .fragments = fragments,
    };
    return (struct selection_payload_plan_value_option){true, value};
}
