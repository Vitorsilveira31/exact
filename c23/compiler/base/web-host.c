#include "web-host.h"
#include "../../engine/unicode.h"

// ---- the tables, which web-host-tables.c writes into web-host-data.bin (see there for the layout)

static const uint8_t web_host_data[] = {
#if EXACT_ANDROID && !defined(__has_embed)
#include "web-host-data.inc"
#else
#embed "web-host-data.bin"
#endif
};

enum { RANGE_SIZE = 17, PROPERTY_SIZE = 9, BIDI_SIZE = 9 };

static uint32_t table_u32(uint32_t at) {
    return (uint32_t)web_host_data[at] | (uint32_t)web_host_data[at + 1] << 8
           | (uint32_t)web_host_data[at + 2] << 16 | (uint32_t)web_host_data[at + 3] << 24;
}

static uint32_t range_count(void) {
    return table_u32(0);
}
static uint32_t property_count(void) {
    return table_u32(4);
}
static uint32_t bidi_count(void) {
    return table_u32(8);
}
static uint32_t ranges_at(void) {
    return 16;
}
static uint32_t properties_at(void) {
    return ranges_at() + RANGE_SIZE * range_count();
}
static uint32_t bidis_at(void) {
    return properties_at() + PROPERTY_SIZE * property_count();
}
static uint32_t mapped_at(void) {
    return bidis_at() + BIDI_SIZE * bidi_count();
}

// The byte offset of the record that holds `code` in a sorted table of `count` records of `size` bytes that
// start at `at`, each record beginning with its first and last code point; -1 when no record holds it.
static int64_t find_record(uint32_t at, uint32_t size, uint32_t count, uint32_t code) {
    uint32_t low = 0, high = count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t record = at + size * middle;
        if (code < table_u32(record))
            high = middle;
        else if (code > table_u32(record + 4))
            low = middle + 1;
        else
            return record;
    }
    return -1;
}

LIST(web_code_list, uint32_t);
LIST(web_label_list, struct web_code_list);

struct slice web_error_text(enum web_error error) {
    switch (error) {
    case WEB_ERROR_EMPTY_HOST: return TEXT("empty host");
    case WEB_ERROR_IDNA: return TEXT("invalid international domain name");
    case WEB_ERROR_INVALID_PORT: return TEXT("invalid port number");
    case WEB_ERROR_INVALID_IPV4: return TEXT("invalid IPv4 address");
    case WEB_ERROR_INVALID_IPV6: return TEXT("invalid IPv6 address");
    case WEB_ERROR_INVALID_DOMAIN_CHARACTER: return TEXT("invalid domain character");
    case WEB_ERROR_RELATIVE_WITHOUT_BASE: return TEXT("relative URL without a base");
    }
    UNREACHABLE("web_error_text: unknown error");
}

// ---- percent decoding and IPv4 --------------------------------------------------------------------

static struct slice percent_decoded(struct slice input) {
    struct builder out = {};
    for (uint32_t i = 0; i < input.length; i++) {
        int high = i + 2 < input.length ? hex_digit((uint8_t)input.at[i + 1]) : -1;
        int low = i + 2 < input.length ? hex_digit((uint8_t)input.at[i + 2]) : -1;
        if (input.at[i] == '%' && high >= 0 && low >= 0) {
            put_byte(&out, (char)(high * 16 + low));
            i += 2;
        } else {
            put_byte(&out, input.at[i]);
        }
    }
    return built(&out);
}

// `parse_ipv4number`: 0 when invalid, 1 when it overflows a u32, 2 with the value.
static int ipv4_number(struct slice text, uint32_t *out) {
    if (!text.length) return 0;
    uint32_t radix = 10;
    if (slice_starts(text, TEXT("0x")) || slice_starts(text, TEXT("0X"))) {
        text = slice_from(text, 2);
        radix = 16;
    } else if (text.length >= 2 && text.at[0] == '0') {
        text = slice_from(text, 1);
        radix = 8;
    }
    if (!text.length) {
        *out = 0;
        return 2;
    }
    uint64_t value = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        int digit = hex_digit((uint8_t)text.at[i]);
        if (digit < 0 || (uint32_t)digit >= radix) return 0;
        value = value * radix + (uint32_t)digit;
        if (value > UINT32_MAX) value = (uint64_t)UINT32_MAX + 1;
    }
    if (value > UINT32_MAX) return 1;
    *out = (uint32_t)value;
    return 2;
}

// The last part of a dotted text, skipping one empty part at the end; the crate's `ends-in-a-number` check.
static bool ends_in_a_number(struct slice text) {
    struct slice_list parts = slice_split(text, TEXT("."));
    if (!parts.count) return false;
    struct slice last = parts.at[parts.count - 1];
    if (!last.length) {
        if (parts.count < 2) return false;
        last = parts.at[parts.count - 2];
    }
    if (!last.length) return false;
    bool digits = true;
    for (uint32_t i = 0; i < last.length; i++)
        digits = digits && is_ascii_digit((uint8_t)last.at[i]);
    if (digits) return true;
    uint32_t ignored;
    return ipv4_number(last, &ignored) != 0;
}

static bool parse_ipv4(struct slice text, uint32_t *out) {
    struct slice_list parts = slice_split(text, TEXT("."));
    if (parts.count && !parts.at[parts.count - 1].length) parts.count--;
    if (parts.count > 4 || !parts.count) return false;
    uint32_t numbers[4] = {};
    uint32_t count = parts.count - 1;
    for (uint32_t i = 0; i < parts.count; i++) {
        int status = ipv4_number(parts.at[i], &numbers[i]);
        if (status != 2) return false;
    }
    uint32_t last = numbers[count];
    if (last > (UINT32_MAX >> (8 * count))) return false;
    for (uint32_t i = 0; i < count; i++)
        if (numbers[i] > 255) return false;
    uint32_t address = last;
    for (uint32_t i = 0; i < count; i++)
        address += numbers[i] << (8 * (3 - i));
    *out = address;
    return true;
}

// ---- IPv6 -----------------------------------------------------------------------------------------

// `parse_ipv6addr` of the crate, on the text between the brackets.
static bool parse_ipv6(struct slice in, uint16_t pieces[8]) {
    uint32_t len = in.length, i = 0, piece = 0;
    int32_t compress = -1;
    bool ipv4_tail = false;
    if (len < 2) return false;
    if (in.at[0] == ':') {
        if (in.at[1] != ':') return false;
        i = 2;
        piece = 1;
        compress = 1;
    }
    while (i < len) {
        if (piece == 8) return false;
        if (in.at[i] == ':') {
            if (compress >= 0) return false;
            i++;
            piece++;
            compress = (int32_t)piece;
            continue;
        }
        uint32_t start = i, end = len < start + 4 ? len : start + 4;
        uint16_t value = 0;
        while (i < end && hex_digit((uint8_t)in.at[i]) >= 0)
            value = (uint16_t)(value * 16 + hex_digit((uint8_t)in.at[i++]));
        if (i < len) {
            if (in.at[i] == '.') {
                if (i == start || piece > 6) return false;
                i = start;
                ipv4_tail = true;
            } else if (in.at[i] == ':') {
                if (++i == len) return false;
            } else {
                return false;
            }
        }
        if (ipv4_tail) break;
        pieces[piece++] = value;
    }
    if (ipv4_tail) {
        if (piece > 6) return false;
        uint32_t seen = 0;
        while (i < len) {
            if (seen > 0) {
                if (seen >= 4 || in.at[i] != '.') return false;
                i++;
            }
            int32_t octet = -1;
            while (i < len && is_ascii_digit((uint8_t)in.at[i])) {
                int32_t digit = in.at[i] - '0';
                if (octet < 0) {
                    octet = digit;
                } else if (octet == 0) {
                    return false;
                } else {
                    octet = octet * 10 + digit;
                    if (octet > 255) return false;
                }
                i++;
            }
            if (octet < 0) return false;
            pieces[piece] = (uint16_t)(pieces[piece] * 0x100 + octet);
            seen++;
            if (seen == 2 || seen == 4) piece++;
        }
        if (seen != 4) return false;
    }
    if (i < len) return false;
    if (compress < 0) return piece == 8;
    uint32_t swaps = piece - (uint32_t)compress;
    piece = 7;
    for (; swaps > 0; swaps--, piece--) {
        uint16_t kept = pieces[piece];
        pieces[piece] = pieces[(uint32_t)compress + swaps - 1];
        pieces[(uint32_t)compress + swaps - 1] = kept;
    }
    return true;
}

// The longest run of zero pieces, two or more, as `longest_zero_sequence`: start and end, or -1.
static void longest_zero_run(const uint16_t pieces[8], int *start_out, int *end_out) {
    int longest = -1, longest_length = -1, start = -1;
    for (int i = 0; i <= 8; i++) {
        bool zero = i < 8 && pieces[i] == 0;
        if (zero && start < 0) {
            start = i;
        } else if (!zero && start >= 0) {
            if (i - start > longest_length) {
                longest = start;
                longest_length = i - start;
            }
            start = -1;
        }
    }
    *start_out = longest_length < 2 ? -1 : longest;
    *end_out = longest_length < 2 ? -2 : longest + longest_length;
}

static void put_ipv6(struct builder *out, const uint16_t pieces[8]) {
    int compress_start, compress_end;
    longest_zero_run(pieces, &compress_start, &compress_end);
    for (int i = 0; i < 8;) {
        if (i == compress_start) {
            put_byte(out, ':');
            if (i == 0) put_byte(out, ':');
            if (compress_end >= 8) break;
            i = compress_end;
        }
        put_format(out, "{:x}", (uint64_t)pieces[i]);
        if (i < 7) put_byte(out, ':');
        i++;
    }
}

// ---- Punycode (RFC 3492) and labels ---------------------------------------------------------------

static const uint32_t punycode_base = 36, punycode_tmin = 1, punycode_tmax = 26, punycode_skew = 38,
                      punycode_damp = 700, punycode_initial_bias = 72, punycode_initial_n = 128;

static uint32_t punycode_adapt(uint32_t delta, uint32_t points, bool first) {
    delta = first ? delta / punycode_damp : delta / 2;
    delta += delta / points;
    uint32_t k = 0;
    while (delta > ((punycode_base - punycode_tmin) * punycode_tmax) / 2) {
        delta /= punycode_base - punycode_tmin;
        k += punycode_base;
    }
    return k + (punycode_base - punycode_tmin + 1) * delta / (delta + punycode_skew);
}

static uint32_t punycode_threshold(uint32_t k, uint32_t bias) {
    if (k <= bias) return punycode_tmin;
    return k >= bias + punycode_tmax ? punycode_tmax : k - bias;
}

static char punycode_digit(uint32_t d) {
    return (char)(d < 26 ? 'a' + d : '0' + (d - 26));
}

// The basic code points, a hyphen when there are any, then the inserted ones, as RFC 3492 section 6.3.
static void punycode_encode(const uint32_t *codes, uint32_t count, struct builder *out) {
    uint32_t basic = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (codes[i] < 0x80) {
            put_byte(out, (char)codes[i]);
            basic++;
        }
    }
    if (basic) put_byte(out, '-');
    uint32_t n = punycode_initial_n, delta = 0, bias = punycode_initial_bias, handled = basic;
    while (handled < count) {
        uint32_t next = UINT32_MAX;
        for (uint32_t i = 0; i < count; i++)
            if (codes[i] >= n && codes[i] < next) next = codes[i];
        delta += (next - n) * (handled + 1);
        n = next;
        for (uint32_t i = 0; i < count; i++) {
            if (codes[i] < n) delta++;
            if (codes[i] != n) continue;
            uint32_t q = delta;
            for (uint32_t k = punycode_base;; k += punycode_base) {
                uint32_t t = punycode_threshold(k, bias);
                if (q < t) break;
                put_byte(out, punycode_digit(t + (q - t) % (punycode_base - t)));
                q = (q - t) / (punycode_base - t);
            }
            put_byte(out, punycode_digit(q));
            bias = punycode_adapt(delta, handled + 1, handled == basic);
            delta = 0;
            handled++;
        }
        delta++;
        n++;
    }
}

// The code points of a punycode text (after `xn--`), or false when it is not valid.
static bool punycode_decode(struct slice text, struct web_code_list *out) {
    uint32_t hyphen = 0, i = 0, n = punycode_initial_n, bias = punycode_initial_bias;
    bool has_hyphen = false;
    for (uint32_t j = 0; j < text.length; j++) {
        if (text.at[j] == '-') {
            hyphen = j;
            has_hyphen = true;
        }
    }
    // A hyphen at the start leaves no basic code points, and the crate then reads the whole text as digits.
    if (has_hyphen && !hyphen) return false;
    for (uint32_t j = 0; has_hyphen && j < hyphen; j++) {
        if ((uint8_t)text.at[j] >= 0x80) return false;
        PUSH(out, (uint8_t)text.at[j]);
    }
    uint32_t pos = has_hyphen ? hyphen + 1 : 0;
    while (pos < text.length) {
        uint32_t old = i, weight = 1;
        for (uint32_t k = punycode_base;; k += punycode_base) {
            if (pos >= text.length) return false;
            char c = text.at[pos++];
            uint32_t digit;
            if (c >= '0' && c <= '9')
                digit = (uint32_t)(c - '0') + 26;
            else if (c >= 'a' && c <= 'z')
                digit = (uint32_t)(c - 'a');
            else if (c >= 'A' && c <= 'Z')
                digit = (uint32_t)(c - 'A');
            else
                return false;
            if (digit > (UINT32_MAX - i) / weight) return false;
            i += digit * weight;
            uint32_t t = punycode_threshold(k, bias);
            if (digit < t) break;
            if (weight > UINT32_MAX / (punycode_base - t)) return false;
            weight *= punycode_base - t;
        }
        uint32_t length = out->count + 1;
        bias = punycode_adapt(i - old, length, old == 0);
        n += i / length;
        i %= length;
        if (n > 0x10FFFF || (n >= 0xD800 && n <= 0xDFFF)) return false;
        INSERT(out, i, n);
        i++;
    }
    return true;
}

// ---- UTS 46 ---------------------------------------------------------------------------------------

struct web_host_range {
    char status;
    int32_t value;
    uint32_t count;
};

// The mapping of `code`, or false when the code point is disallowed.
static bool mapping_of(uint32_t code, struct web_host_range *out) {
    int64_t record = find_record(ranges_at(), RANGE_SIZE, range_count(), code);
    if (record < 0) return false;
    uint32_t at = (uint32_t)record;
    out->status = (char)web_host_data[at + 16];
    out->value = (int32_t)table_u32(at + 8);
    out->count = table_u32(at + 12);
    return true;
}

// Appends what UTS 46 maps `code` to; false when the code point is disallowed.
static bool map_code(uint32_t code, struct web_code_list *codes) {
    struct web_host_range range;
    if (!mapping_of(code, &range)) return false;
    switch (range.status) {
    case 'V':
    case 'J': PUSH(codes, code); return true;
    case 'I': return true;
    case 'M': PUSH(codes, (uint32_t)((int32_t)code + range.value)); return true;
    case 'N':
        for (uint32_t i = 0; i < range.count; i++)
            PUSH(codes, table_u32(mapped_at() + 4 * ((uint32_t)range.value + i)));
        return true;
    }
    return false;
}

static bool map_text(struct slice text, struct web_code_list *codes) {
    for (uint32_t offset = 0; offset < text.length;) {
        if (!map_code(next_code_point(text, &offset), codes)) return false;
    }
    return true;
}

static struct slice text_of(const struct web_code_list *codes) {
    struct builder text = {};
    for (uint32_t i = 0; i < codes->count; i++)
        put_code_point(&text, codes->at[i]);
    return built(&text);
}

static struct web_code_list codes_of(struct slice text) {
    struct web_code_list codes = {};
    for (uint32_t offset = 0; offset < text.length;)
        PUSH(&codes, next_code_point(text, &offset));
    return codes;
}

static bool is_ascii_text(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((uint8_t)text.at[i] >= 0x80) return false;
    return true;
}

static bool has_punycode_prefix(struct slice label) {
    return label.length >= 4 && slice_equal_ignore_case(slice_to(label, 4), TEXT("xn--"));
}

// ---- joiners: ZWNJ and ZWJ need a virama or joining letters around them

enum { PROP_LEFT = 1, PROP_RIGHT = 2, PROP_TRANSPARENT = 4, PROP_VIRAMA = 8, PROP_MARK = 16 };

// The properties of a code point, 0 for none.
static uint8_t property_of(uint32_t code) {
    int64_t record = find_record(properties_at(), PROPERTY_SIZE, property_count(), code);
    return record < 0 ? 0 : web_host_data[record + 8];
}

// The context rule of a joiner (ZWNJ or ZWJ): a virama before it, or for ZWNJ joining letters around it,
// with transparent code points skipped. A joiner without a previous code point is not allowed.
static bool joiner_allowed(const struct web_code_list *codes, uint32_t at) {
    if (!at) return false;
    if (property_of(codes->at[at - 1]) & PROP_VIRAMA) return true;
    if (codes->at[at] == 0x200D) return false;
    bool left = false;
    for (uint32_t i = at; i-- > 0 && !left;) {
        uint8_t flags = property_of(codes->at[i]);
        if (flags & PROP_LEFT)
            left = true;
        else if (!(flags & PROP_TRANSPARENT))
            return false;
    }
    if (!left) return false;
    for (uint32_t i = at + 1; i < codes->count; i++) {
        uint8_t flags = property_of(codes->at[i]);
        if (flags & PROP_RIGHT) return true;
        if (!(flags & PROP_TRANSPARENT)) return false;
    }
    return false;
}

static bool joiners_allowed(const struct web_code_list *codes) {
    for (uint32_t i = 0; i < codes->count; i++)
        if ((codes->at[i] == 0x200C || codes->at[i] == 0x200D) && !joiner_allowed(codes, i)) return false;
    return true;
}

// ---- bidi: the rule of RFC 5893, applied to every label of a domain that has a right-to-left code point

enum bidi_group { BIDI_L = 1, BIDI_RA, BIDI_AN, BIDI_EN, BIDI_NEUTRAL, BIDI_NSM, BIDI_OTHER };
#define BIDI_BIT(group) (1u << (group))

static enum bidi_group bidi_group_of(uint32_t code) {
    if (code == 0x200C || code == 0x200D) return BIDI_NEUTRAL;
    int64_t record = find_record(bidis_at(), BIDI_SIZE, bidi_count(), code);
    return record < 0 ? BIDI_OTHER : (enum bidi_group)web_host_data[record + 8];
}

// The code points that is_bidi counts: the Hebrew range and up, except the ranges that the crate skips.
static bool counts_for_bidi(uint32_t code) {
    if (code < 0x0590) return false;
    return !(code >= 0x0900 && code <= 0xFB1C) && !(code >= 0x1F000 && code <= 0x3FFFF)
           && !(code >= 0xFF00 && code <= 0x107FF) && !(code >= 0x11000 && code <= 0x1E7FF);
}

static bool domain_is_bidi(const struct web_label_list *labels) {
    EACH (label, *labels) {
        for (uint32_t i = 0; i < label->count; i++) {
            enum bidi_group group = bidi_group_of(label->at[i]);
            if (counts_for_bidi(label->at[i]) && (group == BIDI_RA || group == BIDI_AN)) return true;
        }
    }
    return false;
}

// A numeral may not mix European and Arabic digits in one label; `state` follows the first numeral kind.
static bool numerals_agree(const struct web_code_list *codes, uint32_t end, enum bidi_group last) {
    enum bidi_group state = BIDI_OTHER;
    for (uint32_t i = 1; i < end; i++) {
        enum bidi_group group = bidi_group_of(codes->at[i]);
        if (state == BIDI_OTHER && (group == BIDI_EN || group == BIDI_AN))
            state = group;
        else if (state != BIDI_OTHER && group != state && (group == BIDI_EN || group == BIDI_AN))
            return false;
    }
    return !((state == BIDI_EN && last == BIDI_AN) || (state == BIDI_AN && last == BIDI_EN));
}

static bool bidi_label_ok(const struct web_code_list *codes) {
    if (!codes->count) return true;
    enum bidi_group first = bidi_group_of(codes->at[0]);
    if (!(BIDI_BIT(first) & (BIDI_BIT(BIDI_L) | BIDI_BIT(BIDI_RA)))) return false;
    bool ltr = first == BIDI_L;
    uint32_t end = codes->count;
    while (end > 1 && bidi_group_of(codes->at[end - 1]) == BIDI_NSM)
        end--;
    if (end == 1) return true;
    enum bidi_group last = bidi_group_of(codes->at[end - 1]);
    uint32_t last_allowed = ltr ? BIDI_BIT(BIDI_L) | BIDI_BIT(BIDI_EN)
                                : BIDI_BIT(BIDI_RA) | BIDI_BIT(BIDI_EN) | BIDI_BIT(BIDI_AN);
    if (!(BIDI_BIT(last) & last_allowed)) return false;
    uint32_t middle_allowed =
        ltr ? BIDI_BIT(BIDI_L) | BIDI_BIT(BIDI_EN) | BIDI_BIT(BIDI_NEUTRAL) | BIDI_BIT(BIDI_NSM)
            : BIDI_BIT(BIDI_RA) | BIDI_BIT(BIDI_AN) | BIDI_BIT(BIDI_EN) | BIDI_BIT(BIDI_NEUTRAL)
                  | BIDI_BIT(BIDI_NSM);
    for (uint32_t i = 1; i + 1 < end; i++)
        if (!(BIDI_BIT(bidi_group_of(codes->at[i])) & middle_allowed)) return false;
    return ltr || numerals_agree(codes, end - 1, last);
}

// ---- labels and the domain ----------------------------------------------------------------------

// A label of the form `xn--…`: its decoded code points, which the mapping must give back unchanged.
static bool decoded_label(struct slice label, struct web_code_list *codes) {
    if (!is_ascii_text(label) || label.at[label.length - 1] == '-' || label.length - 4 > 2000) return false;
    struct web_code_list decoded = {};
    if (!punycode_decode(slice_from(label, 4), &decoded)) return false;
    for (uint32_t i = 0; i < decoded.count; i++)
        if (decoded.at[i] == '.') return false;
    struct slice text = text_of(&decoded);
    struct web_code_list mapped = {};
    if (!map_text(text, &mapped)) return false;
    if (!slice_equal(normalized(text_of(&mapped), FORM_NFC), text)) return false;
    *codes = decoded;
    return true;
}

// The output of a label: ASCII as it is, otherwise Punycode behind `xn--`.
static bool put_label(const struct web_code_list *codes, struct builder *out) {
    bool ascii = true;
    for (uint32_t i = 0; i < codes->count; i++)
        ascii = ascii && codes->at[i] < 0x80;
    if (ascii) {
        for (uint32_t i = 0; i < codes->count; i++)
            put_byte(out, (char)codes->at[i]);
        return true;
    }
    if (codes->count > 1000) return false;
    put(out, TEXT("xn--"));
    punycode_encode(codes->at, codes->count, out);
    return true;
}

// UTS 46 ToASCII with the deny list of the WHATWG URL Standard. The whole domain is mapped before its labels
// are split, then every label is decoded and checked, then the bidi rule is applied when it applies.
static bool domain_to_ascii(struct slice domain, struct slice *out) {
    if (!valid_utf8(domain.at, domain.length)) return false;
    struct web_code_list codes = {};
    if (!map_text(domain, &codes)) return false;
    struct slice_list labels = slice_split(normalized(text_of(&codes), FORM_NFC), TEXT("."));
    struct web_label_list decoded = {};
    for (uint32_t i = 0; i < labels.count; i++) {
        struct web_code_list label = {};
        if (has_punycode_prefix(labels.at[i]) && !decoded_label(labels.at[i], &label)) return false;
        if (!has_punycode_prefix(labels.at[i])) label = codes_of(labels.at[i]);
        PUSH(&decoded, label);
    }
    bool bidi = domain_is_bidi(&decoded);
    struct builder result = {};
    for (uint32_t i = 0; i < decoded.count; i++) {
        const struct web_code_list *label = &decoded.at[i];
        if (label->count && (property_of(label->at[0]) & PROP_MARK)) return false;
        if (!joiners_allowed(label) || (bidi && !bidi_label_ok(label))) return false;
        if (i) put_byte(&result, '.');
        if (!put_label(label, &result)) return false;
    }
    *out = built(&result);
    return true;
}

// ---- hosts ----------------------------------------------------------------------------------------

static bool parse_bracketed(struct slice input, struct web_host *out, enum web_error *error) {
    if (input.at[input.length - 1] != ']' || input.length < 2) {
        *error = WEB_ERROR_INVALID_IPV6;
        return false;
    }
    uint16_t pieces[8] = {};
    if (!parse_ipv6(slice_range(input, 1, input.length - 1), pieces)) {
        *error = WEB_ERROR_INVALID_IPV6;
        return false;
    }
    struct builder text = {};
    put_byte(&text, '[');
    put_ipv6(&text, pieces);
    put_byte(&text, ']');
    out->kind = WEB_HOST_IPV6;
    out->text = built(&text);
    for (int i = 0; i < 8; i++) {
        out->address[2 * i] = (uint8_t)(pieces[i] >> 8);
        out->address[2 * i + 1] = (uint8_t)pieces[i];
    }
    return true;
}

static bool parse_opaque(struct slice input, struct web_host *out, enum web_error *error) {
    static const char forbidden[] = "\0\t\n\r #/:<>?@[\\]^|";
    for (uint32_t i = 0; i < input.length; i++) {
        for (uint32_t j = 0; j < sizeof forbidden - 1; j++) {
            if (input.at[i] == forbidden[j]) {
                *error = WEB_ERROR_INVALID_DOMAIN_CHARACTER;
                return false;
            }
        }
    }
    struct builder text = {};
    for (uint32_t i = 0; i < input.length; i++) {
        uint8_t byte = (uint8_t)input.at[i];
        if (byte < 0x20 || byte >= 0x7F)
            put_format(&text, "%{:02X}", (uint64_t)byte);
        else
            put_byte(&text, input.at[i]);
    }
    out->kind = WEB_HOST_DOMAIN;
    out->text = built(&text);
    return true;
}

static bool parse_domain(struct slice input, struct web_host *out, enum web_error *error) {
    struct slice domain;
    if (!domain_to_ascii(percent_decoded(input), &domain)) {
        *error = WEB_ERROR_IDNA;
        return false;
    }
    if (!domain.length) {
        *error = WEB_ERROR_EMPTY_HOST;
        return false;
    }
    if (!ends_in_a_number(domain)) {
        out->kind = WEB_HOST_DOMAIN;
        out->text = domain;
        return true;
    }
    uint32_t address;
    if (!parse_ipv4(domain, &address)) {
        *error = WEB_ERROR_INVALID_IPV4;
        return false;
    }
    struct builder text = {};
    put_format(&text, "{}.{}.{}.{}", (uint64_t)(address >> 24), (uint64_t)((address >> 16) & 255),
               (uint64_t)((address >> 8) & 255), (uint64_t)(address & 255));
    out->kind = WEB_HOST_IPV4;
    out->text = built(&text);
    for (int i = 0; i < 4; i++)
        out->address[i] = (uint8_t)(address >> (24 - 8 * i));
    return true;
}

bool web_host_parse(struct slice input, bool special, struct web_host *out, enum web_error *error) {
    *out = (struct web_host){};
    if (input.length && input.at[0] == '[') return parse_bracketed(input, out, error);
    return special ? parse_domain(input, out, error) : parse_opaque(input, out, error);
}
