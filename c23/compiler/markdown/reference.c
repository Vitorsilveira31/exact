// markdown/src/reference.rs
#include "markdown.h"

enum : size_t { MAX_LEN = 10 };

// The value of a digit of `radix` (`char::to_digit`): false for any other byte.
static bool reference_digit(uint8_t byte, uint32_t radix, uint32_t *value) {
    uint32_t digit;
    if (byte >= '0' && byte <= '9')
        digit = byte - '0';
    else if ((byte | 0x20) >= 'a' && (byte | 0x20) <= 'f')
        digit = (byte | 0x20) - 'a' + 10;
    else
        return false;
    if (digit >= radix)
        return false;
    *value = digit;
    return true;
}

// The character of the name `name` in REFERENCE_NAMES, each name followed by its one character.
static bool reference_char_of_name(struct slice name, uint32_t *character) {
    struct slice_list entries = slice_split(REFERENCE_NAMES, TEXT(" "));
    EACH (entry, entries) {
        if (!slice_starts(*entry, name) || entry->length == name.length)
            continue;
        struct slice rest = slice_from(*entry, name.length);
        uint32_t at = 0;
        uint32_t code = next_code_point(rest, &at);
        if (at == rest.length) {
            *character = code;
            return true;
        }
    }
    return false;
}

// reference.rs:17-45
struct scalar_size_pair_option reference(struct slice text) {
    if (text.length == 0 || text.at[0] != '&')
        return (struct scalar_size_pair_option){};
    text = slice_from(text, 1);
    size_t end = 0;
    while (end < MAX_LEN - 1 && end < text.length && text.at[end] != ';')
        end++;
    if (end == MAX_LEN - 1 || end == text.length)
        return (struct scalar_size_pair_option){};
    struct slice name = slice_to(text, end);
    uint32_t c = 0;
    if (slice_starts(name, TEXT("#"))) {
        struct slice number = slice_from(name, 1);
        bool hex = slice_starts(number, TEXT("x")) || slice_starts(number, TEXT("X"));
        struct slice digits = hex ? slice_from(number, 1) : number;
        uint32_t radix = hex ? 16 : 10;
        size_t max = hex ? 6 : 7;
        if (digits.length == 0 || digits.length > max)
            return (struct scalar_size_pair_option){};
        uint32_t code = 0;
        for (uint32_t i = 0; i < digits.length; i++) {
            uint32_t digit;
            if (!reference_digit((uint8_t)digits.at[i], radix, &digit))
                return (struct scalar_size_pair_option){};
            code = code * radix + digit;
        }
        // A code point that is not a character, or NUL, reads as the replacement character.
        bool character = code != 0 && code <= 0x10FFFF && (code < 0xD800 || code > 0xDFFF);
        c = character ? code : 0xFFFD;
    } else if (!reference_char_of_name(name, &c)) {
        return (struct scalar_size_pair_option){};
    }
    return (struct scalar_size_pair_option){true, {c, end + 2}};
}

// reference.rs:48-67
struct slice reference_decode(struct slice target, bool escapes) {
    bool marked = false;
    for (uint32_t i = 0; i < target.length && !marked; i++)
        marked = target.at[i] == '&' || (escapes && target.at[i] == '\\');
    if (!marked)
        return target;
    struct builder decoded = {};
    struct slice rest = target;
    while (rest.length > 0) {
        uint32_t len = 0;
        uint32_t c = next_code_point(rest, &len);
        if (c == '&') {
            struct scalar_size_pair_option read = reference(rest);
            if (read.some) {
                c = read.value.first;
                len = read.value.second;
            }
        } else if (escapes && c == '\\' && rest.length > 1 && is_ascii_punctuation((uint8_t)rest.at[1])) {
            c = (uint8_t)rest.at[1];
            len = 2;
        }
        put_code_point(&decoded, c);
        rest = slice_from(rest, len);
    }
    return built(&decoded);
}
