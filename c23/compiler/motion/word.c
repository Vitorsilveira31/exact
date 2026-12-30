// motion/src/word.rs
#include "motion.h"

static const struct slice EASING_KEYWORDS_1[] = {
    TEXT("linear"),      TEXT("ease"),       TEXT("ease-in"),  TEXT("ease-out"),
    TEXT("ease-in-out"), TEXT("step-start"), TEXT("step-end"),
};
const struct slice_list EASING_KEYWORDS = {(void *)EASING_KEYWORDS_1, 7, 0};

// word.rs:25-35
struct slice_list word_split_top_level(struct slice text, uint32_t sep) {
    // Parentheses are never separators. A space separates at any CSS whitespace.
    struct slice_list pieces = {};
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (c == '(')
            depth++;
        else if (c == ')')
            depth--;
        else if (depth == 0 && (c == sep || (sep == ' ' && is_ascii_space(c)))) {
            PUSH(&pieces, slice_range(text, start, at));
            start = i;
        }
    }
    PUSH(&pieces, slice_from(text, start));
    return pieces;
}

// word.rs:39-43
struct f64_option word_number(struct slice word) {
    double value;
    struct parse_float_error error = {};
    if (!num_is_css_number(word) || !num_parse_f64(word, &value, &error))
        return (struct f64_option){};
    return (struct f64_option){true, value};
}

// word.rs:46-49
struct slice_option word_strip_unit(struct slice word, struct slice unit) {
    if (word.length < unit.length)
        return (struct slice_option){};
    uint32_t at = word.length - unit.length;
    // A byte is a char boundary unless it is a UTF-8 continuation byte (10xxxxxx).
    bool boundary = at == 0 || at == word.length || ((unsigned char)word.at[at] & 0xC0) != 0x80;
    if (!boundary || !slice_equal_ignore_case(slice_from(word, at), unit))
        return (struct slice_option){};
    return (struct slice_option){true, slice_to(word, at)};
}

// word.rs:52-57
struct f64_option word_time(struct slice word) {
    struct slice_option ms = word_strip_unit(word, TEXT("ms"));
    if (ms.some) {
        struct f64_option milliseconds = word_number(ms.value);
        if (milliseconds.some)
            milliseconds.value *= 0.001;
        return milliseconds;
    }
    struct slice_option s = word_strip_unit(word, TEXT("s"));
    if (!s.some)
        return (struct f64_option){};
    return word_number(s.value);
}

// word.rs:62-69
bool word_time_like(struct slice word) {
    struct slice_option unit = word_strip_unit(word, TEXT("ms"));
    if (!unit.some)
        unit = word_strip_unit(word, TEXT("s"));
    struct slice rest = unit.some ? unit.value : (struct slice){};
    if (slice_starts(rest, TEXT("+")) || slice_starts(rest, TEXT("-")))
        rest = slice_from(rest, 1);
    if (slice_starts(rest, TEXT(".")))
        rest = slice_from(rest, 1);
    uint32_t first = slice_first(rest);
    return first != NONE && is_ascii_digit(first);
}

// word.rs:73-78
struct slice_option word_keyword(struct slice word, struct slice_list keywords) {
    EACH (keyword, keywords) {
        if (slice_equal_ignore_case(word, *keyword))
            return (struct slice_option){true, *keyword};
    }
    return (struct slice_option){};
}

// word.rs:94-100
struct slice_option word_easing_call(struct slice word) {
    struct slice name;
    if (!slice_split_once(word, TEXT("("), &name, NULL))
        return (struct slice_option){};
    EACH (function, EASING_FUNCTIONS) {
        if (slice_equal_ignore_case(name, function->first))
            return (struct slice_option){true, function->first};
    }
    return (struct slice_option){};
}

// word.rs:105-107
bool word_is_easing(struct slice word) {
    return word_keyword(word, EASING_KEYWORDS).some || word_easing_call(word).some;
}
