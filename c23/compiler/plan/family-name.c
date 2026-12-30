// plan/src/family_name.rs
#include "plan.h"

static const char *const FAMILY_NAME_WIDE[] = {"inherit", "initial",      "unset",
                                               "revert",  "revert-layer", "default"};
static const char *const FAMILY_NAME_GENERIC[] = {"serif",     "sans-serif", "cursive", "fantasy",
                                                  "monospace", "system-ui",  "math"};

static bool family_name_is_space(uint32_t c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

// `start` of the Rust: an ASCII letter, `_`, or a non-ASCII character.
static bool family_name_is_start(uint32_t c) {
    return is_ascii_letter(c) || c == '_' || c >= 0x80;
}

static bool family_name_starts(struct slice text) {
    uint32_t offset = 0;
    return text.length && family_name_is_start(next_code_point(text, &offset));
}

// A `\` that starts an escape: any backslash not followed by a line break.
static bool family_name_escape(struct slice rest) {
    if (!rest.length || rest.at[0] != '\\')
        return false;
    return rest.length < 2 || !(rest.at[1] == '\n' || rest.at[1] == '\r' || rest.at[1] == '\f');
}

static struct slice family_name_skip_space(struct slice text) {
    uint32_t i = 0;
    while (i < text.length && family_name_is_space((unsigned char)text.at[i]))
        i++;
    return slice_from(text, i);
}

static bool family_name_is_one_of(struct slice ident, const char *const *words, size_t count) {
    for (size_t i = 0; i < count; i++)
        if (slice_is_ignore_case(ident, words[i]))
            return true;
    return false;
}

// family_name.rs:11-86
bool family_name_is_css_family_name(struct slice member) {
    struct slice_list idents = {};
    struct slice rest = slice_trim_of(member, TEXT(" \t\n\r\f"));
    while (rest.length) {
        uint32_t offset = 0;
        uint32_t first = next_code_point(rest, &offset);
        struct slice second = slice_from(rest, offset);
        bool begins;
        if (first == '-')
            begins = (second.length && second.at[0] == '-') || family_name_starts(second)
                     || family_name_escape(second);
        else
            begins = family_name_is_start(first) || family_name_escape(rest);
        if (!begins)
            return false;
        uint32_t i = 0;
        while (i < rest.length) {
            struct slice tail = slice_from(rest, i);
            if (family_name_escape(tail)) {
                // `\` then up to six hex digits and one white space, or else any one other character.
                uint32_t hex = 0;
                while (hex < 6 && 1 + hex < tail.length && is_ascii_hex((unsigned char)tail.at[1 + hex]))
                    hex++;
                if (hex == 0) {
                    uint32_t after = 1;
                    if (tail.length > 1)
                        next_code_point(tail, &after);
                    i += after;
                } else {
                    bool space =
                        1 + hex < tail.length && family_name_is_space((unsigned char)tail.at[1 + hex]);
                    i += 1 + hex + space;
                }
                continue;
            }
            uint32_t at = 0;
            uint32_t c = next_code_point(tail, &at);
            if (family_name_is_start(c) || is_ascii_digit(c) || c == '-')
                i += at;
            else if (family_name_is_space(c))
                break;
            else
                return false;
        }
        PUSH(&idents, slice_range(rest, 0, i));
        rest = family_name_skip_space(slice_from(rest, i));
    }
    if (!idents.count)
        return false;
    if (idents.count == 1)
        return !family_name_is_one_of(idents.at[0], FAMILY_NAME_WIDE,
                                      sizeof FAMILY_NAME_WIDE / sizeof FAMILY_NAME_WIDE[0]);
    return !family_name_is_one_of(idents.at[0], FAMILY_NAME_GENERIC,
                                  sizeof FAMILY_NAME_GENERIC / sizeof FAMILY_NAME_GENERIC[0]);
}
