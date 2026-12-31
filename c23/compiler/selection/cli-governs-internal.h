// Shared helpers of the governs port.
#ifndef EXACT_SELECTION_CLI_GOVERNS_INTERNAL_H
#define EXACT_SELECTION_CLI_GOVERNS_INTERNAL_H
#include "cli-governs.h"

static inline bool governs_ascii_whitespace(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r';
}

static inline struct slice governs_trim_ascii_start(struct slice text) {
    uint32_t at = 0;
    while (at < text.length && governs_ascii_whitespace((unsigned char)text.at[at]))
        at++;
    return slice_from(text, at);
}

static inline struct slice governs_trim_ascii_end(struct slice text) {
    while (text.length && governs_ascii_whitespace((unsigned char)text.at[text.length - 1]))
        text.length--;
    return text;
}

static inline struct slice governs_trim_ascii(struct slice text) {
    return governs_trim_ascii_end(governs_trim_ascii_start(text));
}

// The toml crate's error `message()`: the text after the quoted context.
static inline struct slice governs_toml_message(struct slice error) {
    struct slice text = error;
    if (text.length && text.at[text.length - 1] == '\n')
        text.length--;
    uint32_t at = slice_rfind(text, TEXT("\n"));
    return at == NONE ? text : slice_from(text, at + 1);
}

static inline bool governs_json_integer(const struct json *value, int64_t *out) {
    if (!value)
        return false;
    if (value->kind == JSON_SIGNED) {
        *out = value->negative;
        return true;
    }
    if (value->kind == JSON_UNSIGNED && value->whole <= (uint64_t)INT64_MAX) {
        *out = (int64_t)value->whole;
        return true;
    }
    return false;
}
#endif
