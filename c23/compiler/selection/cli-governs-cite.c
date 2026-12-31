// cli/governs/src/cite.rs
#include "cli-governs-internal.h"

static bool digit_at(struct slice text, uint32_t index) {
    return index < text.length && is_digit(text.at[index]);
}

static bool number_len(struct slice text, uint32_t *out) {
    for (uint32_t i = 0; i < 4; i++)
        if (!digit_at(text, i))
            return false;
    uint32_t n = 4;
    while (n < text.length && text.at[n] == '.' && digit_at(text, n + 1) && digit_at(text, n + 2)
           && digit_at(text, n + 3) && !digit_at(text, n + 4))
        n += 4;
    if (digit_at(text, n))
        return false;
    *out = n;
    return true;
}

static uint32_t word_end(struct slice rest, uint32_t from) {
    uint32_t n = from;
    while (n < rest.length) {
        unsigned char c = (unsigned char)rest.at[n];
        if (!(is_ascii_alphanumeric(c) || c == '.'))
            break;
        n++;
    }
    while (n > from && rest.at[n - 1] == '.')
        n--;
    return n;
}

static bool section_len(struct slice text, uint32_t *out) {
    if (!text.length || text.at[0] != ' ')
        return false;
    struct slice rest = slice_from(text, 1);
    uint32_t n = 0;
    if (slice_starts(rest, TEXT("§"))) {
        uint32_t len = 2;
        uint32_t end = word_end(rest, len);
        if (!(end > len && digit_at(rest, len)))
            return false;
        n = end;
    } else if (slice_starts(rest, TEXT("step "))) {
        uint32_t end = word_end(rest, 5);
        if (end <= 5)
            return false;
        for (uint32_t i = 5; i < end; i++)
            if (!is_digit(rest.at[i]))
                return false;
        n = end;
    } else {
        uint32_t letters = 0;
        while (letters < rest.length && is_ascii_upper((unsigned char)rest.at[letters]))
            letters++;
        uint32_t digits = 0;
        while (letters + digits < rest.length && is_digit(rest.at[letters + digits]))
            digits++;
        uint32_t end = letters + digits;
        bool bounded = !(end < rest.length && is_ascii_alphanumeric((unsigned char)rest.at[end]));
        if (!(letters >= 1 && letters <= 2 && digits > 0 && bounded))
            return false;
        n = end;
    }
    *out = n + 1;
    return true;
}

struct governs_cite_list governs_cite_scan(struct slice text) {
    struct governs_cite_list out = {};
    uint32_t from = 0;
    for (;;) {
        uint32_t found = slice_find(text, TEXT("LLP "), from);
        if (found == NONE)
            break;
        uint32_t at = found;
        from = at + 4;
        if (at > 0) {
            unsigned char previous = (unsigned char)text.at[at - 1];
            if (is_ascii_alphanumeric(previous) || previous == '_')
                continue;
        }
        uint32_t start = at + 4;
        uint32_t length = 0;
        while (number_len(slice_from(text, start), &length)) {
            uint32_t end = start + length;
            uint32_t section_after = 0;
            bool has_section = section_len(slice_from(text, end), &section_after);
            uint32_t section_end = has_section ? end + section_after : 0;
            struct governs_cite cite = {
                .number = slice_range(text, start, end),
                .section = has_section ? (struct slice_option){true, slice_range(text, end + 1, section_end)}
                                       : (struct slice_option){},
                .start = start,
                .end = end,
            };
            PUSH(&out, cite);
            uint32_t after = has_section ? section_end : end;
            from = after;
            uint32_t joined = NONE;
            uint32_t joined_len = 0;
            const struct slice separators[] = {TEXT(", "), TEXT(" and "), TEXT(" or ")};
            for (size_t s = 0; s < sizeof separators / sizeof *separators; s++)
                if (slice_starts(slice_from(text, after), separators[s])) {
                    joined = after;
                    joined_len = separators[s].length;
                    break;
                }
            if (joined == NONE)
                break;
            start = joined + joined_len;
        }
    }
    return out;
}
