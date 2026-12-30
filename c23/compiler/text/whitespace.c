// text/engine/src/whitespace.rs
#include "text.h"

static bool whitespace_is_collapsible_ws(uint32_t ch);
static bool whitespace_needs_normal_collapse(struct slice text);

// whitespace.rs:279-281
static bool whitespace_is_collapsible_ws(uint32_t ch) {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}

// whitespace.rs:284-289
bool whitespace_is_bidi_control(uint32_t ch) {
    return (ch >= 0x202a && ch <= 0x202e) || (ch >= 0x2066 && ch <= 0x2069) || ch == 0x200e || ch == 0x200f
           || ch == 0x61c;
}

// whitespace.rs:291-307
static bool whitespace_needs_normal_collapse(struct slice text) {
    bool ascii = true;
    for (uint32_t i = 0; i < text.length && ascii; i++)
        ascii = (uint8_t)text.at[i] < 0x80;
    if (ascii) {
        if (text.length && (text.at[0] == ' ' || text.at[text.length - 1] == ' '))
            return true;
        for (uint32_t i = 0; i < text.length; i++) {
            char c = text.at[i];
            if (c == '\t' || c == '\n' || c == '\r')
                return true;
            if (i + 1 < text.length && c == ' ' && text.at[i + 1] == ' ')
                return true;
        }
        return false;
    }
    bool previous_space = false;
    uint32_t index = 0;
    for (uint32_t pos = 0; pos < text.length;) {
        uint32_t ch = next_code_point(text, &pos);
        if (whitespace_is_bidi_control(ch))
            continue;
        if (ch == '\t' || ch == '\n' || ch == '\r' || (ch == ' ' && (index == 0 || previous_space)))
            return true;
        previous_space = ch == ' ';
        index++;
    }
    return previous_space;
}

// whitespace.rs:317-367
struct slice whitespace_collapse_normal(struct slice text) {
    if (!whitespace_needs_normal_collapse(text))
        return text;
    struct builder out = {};
    bool ascii = true;
    for (uint32_t i = 0; i < text.length && ascii; i++)
        ascii = (uint8_t)text.at[i] < 0x80;
    if (ascii) {
        for (uint32_t i = 0; i < text.length;) {
            if (whitespace_is_collapsible_ws((uint8_t)text.at[i])) {
                i++;
                continue;
            }
            uint32_t start = i;
            while (i < text.length && !whitespace_is_collapsible_ws((uint8_t)text.at[i]))
                i++;
            if (built(&out).length)
                put_byte(&out, ' ');
            put(&out, slice_range(text, start, i));
        }
        return built(&out);
    }
    bool has_prev = false;
    uint32_t prev_non_bidi = 0;
    uint32_t pos = 0;
    while (pos < text.length) {
        uint32_t at = pos;
        uint32_t ch = next_code_point(text, &pos);
        if (!whitespace_is_collapsible_ws(ch)) {
            put_code_point(&out, ch);
            if (!whitespace_is_bidi_control(ch)) {
                prev_non_bidi = ch;
                has_prev = true;
            }
            continue;
        }
        // The run starts at this character and takes the collapsible spaces and bidi controls after it.
        uint32_t run_end = pos;
        bool has_break = ch == '\n' || ch == '\r';
        while (pos < text.length) {
            uint32_t after = pos;
            uint32_t c = next_code_point(text, &after);
            if (!whitespace_is_collapsible_ws(c) && !whitespace_is_bidi_control(c))
                break;
            has_break |= c == '\n' || c == '\r';
            run_end = after;
            pos = after;
        }
        bool has_next = pos < text.length;
        uint32_t next_non_bidi = 0;
        if (has_next) {
            uint32_t peek = pos;
            next_non_bidi = next_code_point(text, &peek);
        }
        bool at_edge = !has_prev || !has_next;
        bool drop_for_zwsp =
            has_break && ((has_prev && prev_non_bidi == 0x200b) || (has_next && next_non_bidi == 0x200b));
        if (!at_edge && !drop_for_zwsp)
            put_byte(&out, ' ');
        struct slice run = slice_range(text, at, run_end);
        for (uint32_t k = 0; k < run.length;) {
            uint32_t c = next_code_point(run, &k);
            if (whitespace_is_bidi_control(c))
                put_code_point(&out, c);
        }
    }
    return built(&out);
}
