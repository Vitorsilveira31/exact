#include "base.h"
#include "unicode-data.h"

char *slice_c(struct slice a) {
    char *at = allocate((size_t)a.length + 1);
    if (a.length) memcpy(at, a.at, a.length);
    at[a.length] = 0;
    return at;
}

struct slice slice_copy(struct slice a) { return (struct slice){copied(a.at, a.length), a.length}; }
bool slice_contains(struct slice a, struct slice needle) { return slice_find(a, needle, 0) != NONE; }
uint32_t slice_rfind(struct slice a, struct slice needle) {
    if (needle.length > a.length) return NONE;
    for (uint32_t i = a.length - needle.length + 1; i--;)
        if (!needle.length || !memcmp(a.at + i, needle.at, needle.length)) return i;
    return NONE;
}
bool slice_any(struct slice a, const char *const *literals, uint32_t count) {
    for (uint32_t i = 0; i < count; i++)
        if (slice_is(a, literals[i])) return true;
    return false;
}
bool slice_list_has(struct slice_list list, struct slice item) {
    EACH (each, list)
        if (slice_equal(*each, item)) return true;
    return false;
}
bool slice_equal_ignore_case(struct slice a, struct slice b) {
    if (a.length != b.length) return false;
    for (uint32_t i = 0; i < a.length; i++)
        if (ascii_lower((unsigned char)a.at[i]) != ascii_lower((unsigned char)b.at[i])) return false;
    return true;
}
bool slice_is_ignore_case(struct slice a, const char *terminated) {
    return slice_equal_ignore_case(a, slice_of(terminated));
}

bool slice_strip_prefix(struct slice a, struct slice prefix, struct slice *rest) {
    if (!slice_starts(a, prefix)) return false;
    if (rest) *rest = slice_from(a, prefix.length);
    return true;
}
bool slice_strip_suffix(struct slice a, struct slice suffix, struct slice *rest) {
    if (!slice_ends(a, suffix)) return false;
    if (rest) *rest = slice_to(a, a.length - suffix.length);
    return true;
}
static bool around(struct slice a, uint32_t at, uint32_t length, struct slice *before, struct slice *after) {
    if (at == NONE) return false;
    if (before) *before = slice_to(a, at);
    if (after) *after = slice_from(a, at + length);
    return true;
}
bool slice_split_once(struct slice a, struct slice separator, struct slice *before, struct slice *after) {
    return around(a, slice_find(a, separator, 0), separator.length, before, after);
}
bool slice_rsplit_once(struct slice a, struct slice separator, struct slice *before, struct slice *after) {
    return around(a, slice_rfind(a, separator), separator.length, before, after);
}
struct slice_list slice_split(struct slice a, struct slice separator) {
    struct slice_list pieces = {};
    uint32_t start = 0;
    if (!separator.length) {
        // As `split("")`: an empty piece at both ends and one for each character.
        PUSH(&pieces, slice_to(a, 0));
        for (uint32_t end = 0; end < a.length; start = end) {
            next_code_point(a, &end);
            PUSH(&pieces, slice_range(a, start, end));
        }
        PUSH(&pieces, slice_from(a, a.length));
        return pieces;
    }
    for (uint32_t end; (end = slice_find(a, separator, start)) != NONE; start = end + separator.length)
        PUSH(&pieces, slice_range(a, start, end));
    PUSH(&pieces, slice_from(a, start));
    return pieces;
}
static struct slice_list words(struct slice a, bool ascii) {
    struct slice_list pieces = {};
    uint32_t start = NONE;
    for (uint32_t at = 0; at < a.length;) {
        uint32_t before = at, code = next_code_point(a, &at);
        if (ascii ? is_ascii_space(code) : is_whitespace(code)) {
            if (start != NONE) PUSH(&pieces, slice_range(a, start, before));
            start = NONE;
        } else if (start == NONE) {
            start = before;
        }
    }
    if (start != NONE) PUSH(&pieces, slice_from(a, start));
    return pieces;
}
struct slice_list slice_split_whitespace(struct slice a) { return words(a, false); }
struct slice_list slice_split_ascii_whitespace(struct slice a) { return words(a, true); }
struct slice_list slice_lines(struct slice a) {
    struct slice_list lines = {};
    for (uint32_t start = 0; start < a.length;) {
        uint32_t end = slice_find(a, TEXT("\n"), start), next = end == NONE ? a.length : end + 1;
        if (end == NONE)
            end = a.length;
        else if (end > start && a.at[end - 1] == '\r')
            end--;
        PUSH(&lines, slice_range(a, start, end));
        start = next;
    }
    return lines;
}

static bool in_set(uint32_t code, struct slice set) {
    for (uint32_t at = 0; at < set.length;)
        if (next_code_point(set, &at) == code) return true;
    return false;
}
// The start of the character that ends at `end`.
static uint32_t character_before(struct slice a, uint32_t end) {
    do end--;
    while (end && ((unsigned char)a.at[end] & 0xc0) == 0x80);
    return end;
}
static struct slice trim(struct slice a, const struct slice *set, bool start, bool end) {
    while (start && a.length) {
        uint32_t at = 0, code = next_code_point(a, &at);
        if (!(set ? in_set(code, *set) : is_whitespace(code))) break;
        a = slice_from(a, at);
    }
    while (end && a.length) {
        uint32_t before = character_before(a, a.length), at = before, code = next_code_point(a, &at);
        if (!(set ? in_set(code, *set) : is_whitespace(code))) break;
        a.length = before;
    }
    return a;
}
struct slice slice_trim(struct slice a) { return trim(a, nullptr, true, true); }
struct slice slice_trim_start(struct slice a) { return trim(a, nullptr, true, false); }
struct slice slice_trim_end(struct slice a) { return trim(a, nullptr, false, true); }
struct slice slice_trim_of(struct slice a, struct slice set) { return trim(a, &set, true, true); }
struct slice slice_trim_start_of(struct slice a, struct slice set) { return trim(a, &set, true, false); }
struct slice slice_trim_end_of(struct slice a, struct slice set) { return trim(a, &set, false, true); }

struct slice slice_ascii_lower(struct slice a) {
    char *out = allocate(a.length);
    for (uint32_t i = 0; i < a.length; i++) out[i] = (char)ascii_lower((unsigned char)a.at[i]);
    return (struct slice){out, a.length};
}
struct slice slice_ascii_upper(struct slice a) {
    char *out = allocate(a.length);
    for (uint32_t i = 0; i < a.length; i++) out[i] = (char)ascii_upper((unsigned char)a.at[i]);
    return (struct slice){out, a.length};
}
static struct slice replace(struct slice a, struct slice from, struct slice to, uint32_t most) {
    struct builder b = {};
    uint32_t start = 0;
    if (!from.length) {
        for (uint32_t end = 0; most; start = end) {
            put(&b, to);
            most--;
            if (end >= a.length) break;
            next_code_point(a, &end);
            put(&b, slice_range(a, start, end));
        }
    }
    for (uint32_t end; from.length && most && (end = slice_find(a, from, start)) != NONE; most--) {
        put(&b, slice_range(a, start, end));
        put(&b, to);
        start = end + from.length;
    }
    put(&b, slice_from(a, start));
    return built(&b);
}
struct slice slice_replace(struct slice a, struct slice from, struct slice to) { return replace(a, from, to, NONE); }
struct slice slice_replace_first(struct slice a, struct slice from, struct slice to) { return replace(a, from, to, 1); }
struct slice slice_repeat(struct slice a, uint32_t times) {
    struct builder b = {};
    while (times--) put(&b, a);
    return built(&b);
}
struct slice slice_join(struct slice_list list, struct slice separator) {
    struct builder b = {};
    EACH (each, list) {
        if (each != list.at) put(&b, separator);
        put(&b, *each);
    }
    return built(&b);
}
uint32_t slice_count(struct slice a, struct slice needle) {
    if (!needle.length) return slice_characters(a) + 1;
    uint32_t count = 0;
    for (uint32_t at = 0; (at = slice_find(a, needle, at)) != NONE; at += needle.length) count++;
    return count;
}
bool slice_is_boundary(struct slice a, uint32_t offset) {
    return offset == a.length || (offset < a.length && ((unsigned char)a.at[offset] & 0xc0) != 0x80);
}

uint32_t slice_characters(struct slice a) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < a.length; i++) count += ((unsigned char)a.at[i] & 0xc0) != 0x80;
    return count;
}
uint32_t slice_first(struct slice a) { return a.length ? next_code_point(a, &(uint32_t){0}) : NONE; }
uint32_t slice_last(struct slice a) {
    if (!a.length) return NONE;
    uint32_t at = character_before(a, a.length);
    return next_code_point(a, &at);
}
uint32_t character_length(uint32_t code) { return code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4; }
struct slice character_text(uint32_t code) {
    struct builder b = {};
    put_code_point(&b, code);
    return built(&b);
}

static bool in_ranges(const uint32_t (*ranges)[2], uint32_t count, uint32_t code) {
    uint32_t low = 0;
    while (low < count) {
        uint32_t middle = low + (count - low) / 2;
        if (ranges[middle][1] < code)
            low = middle + 1;
        else
            count = middle;
    }
    return ranges[low][0] <= code && code <= ranges[low][1];
}
#define IN(ranges, code) in_ranges(ranges, sizeof ranges / sizeof *ranges - 1, code)
bool is_whitespace(uint32_t code) {
    return (code >= '\t' && code <= '\r') || code == ' ' || code == 0x85 || code == 0xa0 || code == 0x1680 ||
           (code >= 0x2000 && code <= 0x200a) || code == 0x2028 || code == 0x2029 || code == 0x202f || code == 0x205f ||
           code == 0x3000;
}
bool is_alphabetic(uint32_t code) { return code < 0x80 ? is_ascii_letter(code) : IN(ALPHABETIC, code); }
bool is_numeric(uint32_t code) { return code < 0x80 ? is_ascii_digit(code) : IN(NUMERIC, code); }
bool is_uppercase(uint32_t code) { return code < 0x80 ? is_ascii_upper(code) : IN(UPPERCASE, code); }
bool is_lowercase(uint32_t code) { return code < 0x80 ? is_ascii_lower(code) : IN(LOWERCASE, code); }
bool is_control(uint32_t code) { return code < 0x20 || (code >= 0x7f && code < 0xa0); }

static void put_case(struct builder *b, uint32_t code, const struct case_run *runs, uint32_t count,
                     const struct case_text *texts, uint32_t text_count) {
    for (uint32_t i = 0; i < text_count; i++)
        if (texts[i].code == code) {
            put_text(b, texts[i].text);
            return;
        }
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (runs[middle].last < code)
            low = middle + 1;
        else
            high = middle;
    }
    bool mapped = low < count && runs[low].first <= code && (code - runs[low].first) % (uint32_t)runs[low].step == 0;
    put_code_point(b, mapped ? code + (uint32_t)runs[low].distance : code);
}
#define COUNT(array) (sizeof array / sizeof *array)
// Whether a cased letter is next to `at`, past the characters that case rules
// ignore. A capital sigma after one and before none ends its word.
static bool letter_beside(struct slice a, uint32_t at, bool after) {
    while (after ? at < a.length : at) {
        uint32_t start = after ? at : character_before(a, at), next = start, code = next_code_point(a, &next);
        bool ignored = code < 0x80 ? code == '\'' || code == '.' || code == ':' || code == '^' || code == '`' : IN(IGNORED, code);
        if (!ignored) return code < 0x80 ? is_ascii_letter(code) : IN(CASED, code);
        at = after ? next : start;
    }
    return false;
}
struct slice slice_lower(struct slice a) {
    struct builder b = {};
    for (uint32_t at = 0; at < a.length;) {
        uint32_t start = at, code = next_code_point(a, &at);
        if (code < 0x80) {
            put_byte(&b, (char)ascii_lower(code));
        } else if (code == 0x3a3) {
            put_code_point(&b, letter_beside(a, start, false) && !letter_beside(a, at, true) ? 0x3c2 : 0x3c3);
        } else {
            put_case(&b, code, LOWER, COUNT(LOWER), LOWER_TEXTS, COUNT(LOWER_TEXTS));
        }
    }
    return built(&b);
}
struct slice slice_upper(struct slice a) {
    struct builder b = {};
    for (uint32_t at = 0; at < a.length;) {
        uint32_t code = next_code_point(a, &at);
        if (code < 0x80)
            put_byte(&b, (char)ascii_upper(code));
        else
            put_case(&b, code, UPPER, COUNT(UPPER), UPPER_TEXTS, COUNT(UPPER_TEXTS));
    }
    return built(&b);
}
bool character_is_escaped(uint32_t code) { return IN(ESCAPED, code); }

// ---- Numbers -------------------------------------------------------------------

static bool natural(struct slice a, uint32_t radix, uint64_t most, uint64_t *out) {
    uint32_t i = a.length > 1 && a.at[0] == '+';
    if (!a.length) return false;
    uint64_t n = 0;
    for (; i < a.length; i++) {
        uint32_t c = ascii_lower((unsigned char)a.at[i]);
        uint32_t digit = is_ascii_digit(c) ? c - '0' : is_ascii_lower(c) ? c - 'a' + 10 : 99;
#ifdef __wasm__
        // The freestanding target has no compiler runtime for wide multiplication.
        if (digit >= radix || digit > most || n > (most - digit) / radix)
            return false;
        n = n * radix + digit;
#else
        if (digit >= radix || __builtin_mul_overflow(n, radix, &n) || __builtin_add_overflow(n, digit, &n) || n > most)
            return false;
#endif
    }
    *out = n;
    return true;
}
static bool integer(struct slice a, uint64_t most, int64_t *out) {
    bool minus = a.length > 1 && a.at[0] == '-';
    uint64_t n;
    if (minus && a.at[1] == '+') return false;
    if (!natural(minus ? slice_from(a, 1) : a, 10, most + minus, &n)) return false;
    *out = minus ? (int64_t)(0 - n) : (int64_t)n;
    return true;
}
#define NATURAL(name, type, most)                                                                  \
    bool name(struct slice a, type *out) {                                                         \
        uint64_t n;                                                                                \
        if (!natural(a, 10, most, &n)) return false;                                               \
        *out = (type)n;                                                                            \
        return true;                                                                               \
    }
NATURAL(slice_u8, uint8_t, UINT8_MAX)
NATURAL(slice_u16, uint16_t, UINT16_MAX)
NATURAL(slice_u32, uint32_t, UINT32_MAX)
NATURAL(slice_u64, uint64_t, UINT64_MAX)
NATURAL(slice_size, size_t, SIZE_MAX)
bool slice_i32(struct slice a, int32_t *out) {
    int64_t n;
    if (!integer(a, INT32_MAX, &n)) return false;
    *out = (int32_t)n;
    return true;
}
bool slice_i64(struct slice a, int64_t *out) { return integer(a, INT64_MAX, out); }
bool slice_u32_radix(struct slice a, uint32_t radix, uint32_t *out) {
    uint64_t n;
    if (!natural(a, radix, UINT32_MAX, &n)) return false;
    *out = (uint32_t)n;
    return true;
}
bool slice_u64_radix(struct slice a, uint32_t radix, uint64_t *out) { return natural(a, radix, UINT64_MAX, out); }

struct slice lossy_utf8(const char *bytes, size_t size) {
    struct builder b = {};
    for (size_t i = 0; i < size;) {
        uint8_t lead = (uint8_t)bytes[i];
        uint32_t want = lead < 0x80 ? 0 : lead < 0xc2 ? NONE : lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : lead < 0xf5 ? 3 : NONE;
        size_t end = i + 1;
        // The second byte has a narrower range after some first bytes.
        uint8_t low = lead == 0xe0 ? 0xa0 : lead == 0xf0 ? 0x90 : 0x80;
        uint8_t high = lead == 0xed ? 0x9f : lead == 0xf4 ? 0x8f : 0xbf;
        uint32_t read = 0;
        for (; want != NONE && read < want && end < size; ++read, ++end, low = 0x80, high = 0xbf)
            if ((uint8_t)bytes[end] < low || (uint8_t)bytes[end] > high)
                break;
        if (read == want)
            put(&b, (struct slice){bytes + i, (uint32_t)(end - i)});
        else
            put_code_point(&b, 0xfffd);
        i = end;
    }
    return built(&b);
}
