#ifndef EXACT_SURFACE_GAME_JSON_H
#define EXACT_SURFACE_GAME_JSON_H
#include "game-input.h"
#include <stddef.h>

struct game_json {
    char *bytes;
    size_t length, capacity;
};

static inline void game_json_byte(struct game_json *out, char value) {
    if (out->length < out->capacity)
        out->bytes[out->length] = value;
    if (out->length < SIZE_MAX)
        ++out->length;
}

static inline void game_json_literal(struct game_json *out, const char *value) {
    while (*value)
        game_json_byte(out, *value++);
}

static inline void game_json_number(struct game_json *out, uint64_t value) {
    char digits[20];
    unsigned n = 0;
    do {
        digits[n++] = '0' + value % 10;
        value /= 10;
    } while (value);
    while (n)
        game_json_byte(out, digits[--n]);
}

static inline void game_json_quoted(struct game_json *out, struct game_text text) {
    const char *hex = "0123456789abcdef";
    game_json_byte(out, '"');
    for (uint32_t i = 0; i < text.length; ++i) {
        uint8_t c = (uint8_t)text.at[i];
        switch (c) {
        case '"':
        case '\\':
            game_json_byte(out, '\\');
            game_json_byte(out, c);
            break;
        case '\n':
            game_json_literal(out, "\\n");
            break;
        case '\r':
            game_json_literal(out, "\\r");
            break;
        case '\t':
            game_json_literal(out, "\\t");
            break;
        default:
            if (c < 0x20) {
                game_json_literal(out, "\\u00");
                game_json_byte(out, hex[c >> 4]);
                game_json_byte(out, hex[c & 15]);
            } else {
                game_json_byte(out, text.at[i]);
            }
        }
    }
    game_json_byte(out, '"');
}

static inline size_t game_json_finish(struct game_json *out) {
    if (out->capacity)
        out->bytes[out->length < out->capacity ? out->length : 0] = 0;
    return out->length;
}
#endif
