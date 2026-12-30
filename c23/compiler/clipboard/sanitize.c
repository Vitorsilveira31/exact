// modules/packages/clipboard/src/sanitize.rs
#include "clipboard.h"

static const struct slice ALLOWED_TAGS_1[] = {
    TEXT("a"),     TEXT("b"),    TEXT("blockquote"), TEXT("br"),    TEXT("code"),  TEXT("div"), TEXT("em"),
    TEXT("h1"),    TEXT("h2"),   TEXT("h3"),         TEXT("h4"),    TEXT("h5"),    TEXT("h6"),  TEXT("hr"),
    TEXT("i"),     TEXT("li"),   TEXT("ol"),         TEXT("p"),     TEXT("pre"),   TEXT("rp"),  TEXT("rt"),
    TEXT("ruby"),  TEXT("span"), TEXT("strong"),     TEXT("table"), TEXT("tbody"), TEXT("td"),  TEXT("th"),
    TEXT("thead"), TEXT("tr"),   TEXT("u"),          TEXT("ul"),
};
const struct slice_list ALLOWED_TAGS = {(void *)ALLOWED_TAGS_1, 32, 0};
static const struct slice DROP_BODY_TAGS_1[] = {
    TEXT("script"), TEXT("style"),    TEXT("iframe"),   TEXT("object"),   TEXT("svg"),
    TEXT("math"),   TEXT("template"), TEXT("noscript"), TEXT("textarea"), TEXT("title"),
    TEXT("xmp"),    TEXT("noembed"),  TEXT("noframes"),
};
const struct slice_list DROP_BODY_TAGS = {(void *)DROP_BODY_TAGS_1, 13, 0};
static const struct slice VOID_TAGS_1[] = {TEXT("br"), TEXT("hr")};
static const struct slice_list VOID_TAGS = {(void *)VOID_TAGS_1, 2, 0};
static const struct slice BLOCK_TAGS_1[] = {
    TEXT("blockquote"), TEXT("div"), TEXT("h1"),    TEXT("h2"), TEXT("h3"),
    TEXT("h4"),         TEXT("h5"),  TEXT("h6"),    TEXT("li"), TEXT("ol"),
    TEXT("p"),          TEXT("pre"), TEXT("table"), TEXT("tr"), TEXT("ul"),
};
static const struct slice_list BLOCK_TAGS = {(void *)BLOCK_TAGS_1, 15, 0};
static const struct slice ALLOWED_SCHEMES_1[] = {TEXT("http://"), TEXT("https://"), TEXT("mailto:")};
static const struct slice_list ALLOWED_SCHEMES = {(void *)ALLOWED_SCHEMES_1, 3, 0};

static bool sanitize_is_space(uint8_t b);
static struct slice sanitize_decode_entities(struct slice raw);
static void sanitize_decode_entities_into(struct builder *out, struct slice raw);
static struct scalar_size_pair_option sanitize_entity_at(struct u8_list rest);
static bool sanitize_parse_tag(struct slice input, size_t i, struct sanitize_tag_size_pair_option *out);
static struct size_option sanitize_skip_body(struct slice input, size_t from, struct slice name);
static struct size_option sanitize_emit_tag(struct slice input, struct builder *out, struct slice_list *open,
                                            struct sanitize_tag tag, size_t after);

// sanitize.rs:27-27
static const struct u8_x8 PNG_SIGNATURE_1 = {{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'}};
const struct u8_x8 *const PNG_SIGNATURE = &PNG_SIGNATURE_1;

// sanitize.rs:31-34
static const struct u8_x4 ALLOWED_PNG_CHUNKS_1[] = {
    {{'I', 'H', 'D', 'R'}}, {{'P', 'L', 'T', 'E'}}, {{'I', 'D', 'A', 'T'}}, {{'I', 'E', 'N', 'D'}},
    {{'t', 'R', 'N', 'S'}}, {{'a', 'c', 'T', 'L'}}, {{'f', 'c', 'T', 'L'}}, {{'f', 'd', 'A', 'T'}},
    {{'s', 'R', 'G', 'B'}}, {{'g', 'A', 'M', 'A'}}, {{'p', 'H', 'Y', 's'}}, {{'c', 'H', 'R', 'M'}},
};
const struct u8_x4_list ALLOWED_PNG_CHUNKS = {(void *)ALLOWED_PNG_CHUNKS_1, 12, 0};

// sanitize.rs:129-137
bool sanitize_check_cap(size_t len, struct sanitize_error *error) {
    if (len > MAX_CLIPBOARD_BYTES) {
        *error = (struct sanitize_error){.kind = SANITIZE_ERROR_PAYLOAD_TOO_LARGE,
                                         .payload_too_large = {len, MAX_CLIPBOARD_BYTES}};
        return false;
    }
    return true;
}

// Whether the chunk's four bytes are `name`.
static bool png_chunk_is(struct u8_x4 chunk, const char *name) {
    return memcmp(chunk.at, name, 4) == 0;
}

static bool png_chunk_allowed(struct u8_x4 chunk) {
    for (uint32_t i = 0; i < ALLOWED_PNG_CHUNKS.count; i++)
        if (memcmp(chunk.at, ALLOWED_PNG_CHUNKS.at[i].at, 4) == 0)
            return true;
    return false;
}

static uint32_t png_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

// sanitize.rs:140-187
bool sanitize_png(struct u8_list bytes, struct u8_list *out, struct sanitize_error *error) {
    if (!sanitize_check_cap(bytes.count, error))
        return false;
    if (bytes.count < 8 || memcmp(bytes.at, PNG_SIGNATURE->at, 8) != 0) {
        *error = (struct sanitize_error){.kind = SANITIZE_ERROR_INVALID_PNG_SIGNATURE};
        return false;
    }
    struct u8_list result = {};
    EXTEND(&result, ((struct u8_list){(uint8_t *)PNG_SIGNATURE->at, 8, 0}));
    size_t pos = 8;
    bool first = true;
    while (pos < bytes.count) {
        if (bytes.count - pos < 12) {
            *error = (struct sanitize_error){.kind = SANITIZE_ERROR_TRUNCATED_CHUNK};
            return false;
        }
        size_t length = png_be32(bytes.at + pos);
        struct u8_x4 chunk_type;
        memcpy(chunk_type.at, bytes.at + pos + 4, 4);
        if (length > bytes.count - pos - 12) {
            *error = (struct sanitize_error){.kind = SANITIZE_ERROR_TRUNCATED_CHUNK};
            return false;
        }
        if (pos > SIZE_MAX - 8 || length > SIZE_MAX - (pos + 8)) {
            *error = (struct sanitize_error){.kind = SANITIZE_ERROR_TRUNCATED_CHUNK};
            return false;
        }
        size_t data_end = pos + 8 + length;
        for (uint32_t i = 0; i < 4; i++) {
            if (!is_ascii_letter(chunk_type.at[i])) {
                *error = (struct sanitize_error){.kind = SANITIZE_ERROR_INVALID_CHUNK_TYPE,
                                                 .invalid_chunk_type = {chunk_type}};
                return false;
            }
        }
        uint32_t expected = png_be32(bytes.at + data_end);
        if (sanitize_crc32_ieee(SUBLIST(bytes, pos + 4, data_end)) != expected) {
            *error =
                (struct sanitize_error){.kind = SANITIZE_ERROR_BAD_CHUNK_CRC, .bad_chunk_crc = {chunk_type}};
            return false;
        }
        if (first && !png_chunk_is(chunk_type, "IHDR")) {
            *error = (struct sanitize_error){.kind = SANITIZE_ERROR_MISSING_IHDR};
            return false;
        }
        first = false;
        if (png_chunk_allowed(chunk_type)) {
            EXTEND(&result, SUBLIST(bytes, pos, data_end + 4));
        } else if (is_ascii_upper(chunk_type.at[0])) {
            *error = (struct sanitize_error){.kind = SANITIZE_ERROR_UNKNOWN_CRITICAL_CHUNK,
                                             .unknown_critical_chunk = {chunk_type}};
            return false;
        }
        pos = data_end + 4;
        if (png_chunk_is(chunk_type, "IEND")) {
            *out = result;
            return true;
        }
    }
    *error =
        (struct sanitize_error){.kind = first ? SANITIZE_ERROR_MISSING_IHDR : SANITIZE_ERROR_MISSING_IEND};
    return false;
}

// The reflected polynomial `0xedb88320` applied to every byte value: one lookup per byte.
static const uint32_t CRC_TABLE_1[256] = {
    0x00000000u, 0x77073096u, 0xee0e612cu, 0x990951bau, 0x076dc419u, 0x706af48fu, 0xe963a535u, 0x9e6495a3u,
    0x0edb8832u, 0x79dcb8a4u, 0xe0d5e91eu, 0x97d2d988u, 0x09b64c2bu, 0x7eb17cbdu, 0xe7b82d07u, 0x90bf1d91u,
    0x1db71064u, 0x6ab020f2u, 0xf3b97148u, 0x84be41deu, 0x1adad47du, 0x6ddde4ebu, 0xf4d4b551u, 0x83d385c7u,
    0x136c9856u, 0x646ba8c0u, 0xfd62f97au, 0x8a65c9ecu, 0x14015c4fu, 0x63066cd9u, 0xfa0f3d63u, 0x8d080df5u,
    0x3b6e20c8u, 0x4c69105eu, 0xd56041e4u, 0xa2677172u, 0x3c03e4d1u, 0x4b04d447u, 0xd20d85fdu, 0xa50ab56bu,
    0x35b5a8fau, 0x42b2986cu, 0xdbbbc9d6u, 0xacbcf940u, 0x32d86ce3u, 0x45df5c75u, 0xdcd60dcfu, 0xabd13d59u,
    0x26d930acu, 0x51de003au, 0xc8d75180u, 0xbfd06116u, 0x21b4f4b5u, 0x56b3c423u, 0xcfba9599u, 0xb8bda50fu,
    0x2802b89eu, 0x5f058808u, 0xc60cd9b2u, 0xb10be924u, 0x2f6f7c87u, 0x58684c11u, 0xc1611dabu, 0xb6662d3du,
    0x76dc4190u, 0x01db7106u, 0x98d220bcu, 0xefd5102au, 0x71b18589u, 0x06b6b51fu, 0x9fbfe4a5u, 0xe8b8d433u,
    0x7807c9a2u, 0x0f00f934u, 0x9609a88eu, 0xe10e9818u, 0x7f6a0dbbu, 0x086d3d2du, 0x91646c97u, 0xe6635c01u,
    0x6b6b51f4u, 0x1c6c6162u, 0x856530d8u, 0xf262004eu, 0x6c0695edu, 0x1b01a57bu, 0x8208f4c1u, 0xf50fc457u,
    0x65b0d9c6u, 0x12b7e950u, 0x8bbeb8eau, 0xfcb9887cu, 0x62dd1ddfu, 0x15da2d49u, 0x8cd37cf3u, 0xfbd44c65u,
    0x4db26158u, 0x3ab551ceu, 0xa3bc0074u, 0xd4bb30e2u, 0x4adfa541u, 0x3dd895d7u, 0xa4d1c46du, 0xd3d6f4fbu,
    0x4369e96au, 0x346ed9fcu, 0xad678846u, 0xda60b8d0u, 0x44042d73u, 0x33031de5u, 0xaa0a4c5fu, 0xdd0d7cc9u,
    0x5005713cu, 0x270241aau, 0xbe0b1010u, 0xc90c2086u, 0x5768b525u, 0x206f85b3u, 0xb966d409u, 0xce61e49fu,
    0x5edef90eu, 0x29d9c998u, 0xb0d09822u, 0xc7d7a8b4u, 0x59b33d17u, 0x2eb40d81u, 0xb7bd5c3bu, 0xc0ba6cadu,
    0xedb88320u, 0x9abfb3b6u, 0x03b6e20cu, 0x74b1d29au, 0xead54739u, 0x9dd277afu, 0x04db2615u, 0x73dc1683u,
    0xe3630b12u, 0x94643b84u, 0x0d6d6a3eu, 0x7a6a5aa8u, 0xe40ecf0bu, 0x9309ff9du, 0x0a00ae27u, 0x7d079eb1u,
    0xf00f9344u, 0x8708a3d2u, 0x1e01f268u, 0x6906c2feu, 0xf762575du, 0x806567cbu, 0x196c3671u, 0x6e6b06e7u,
    0xfed41b76u, 0x89d32be0u, 0x10da7a5au, 0x67dd4accu, 0xf9b9df6fu, 0x8ebeeff9u, 0x17b7be43u, 0x60b08ed5u,
    0xd6d6a3e8u, 0xa1d1937eu, 0x38d8c2c4u, 0x4fdff252u, 0xd1bb67f1u, 0xa6bc5767u, 0x3fb506ddu, 0x48b2364bu,
    0xd80d2bdau, 0xaf0a1b4cu, 0x36034af6u, 0x41047a60u, 0xdf60efc3u, 0xa867df55u, 0x316e8eefu, 0x4669be79u,
    0xcb61b38cu, 0xbc66831au, 0x256fd2a0u, 0x5268e236u, 0xcc0c7795u, 0xbb0b4703u, 0x220216b9u, 0x5505262fu,
    0xc5ba3bbeu, 0xb2bd0b28u, 0x2bb45a92u, 0x5cb36a04u, 0xc2d7ffa7u, 0xb5d0cf31u, 0x2cd99e8bu, 0x5bdeae1du,
    0x9b64c2b0u, 0xec63f226u, 0x756aa39cu, 0x026d930au, 0x9c0906a9u, 0xeb0e363fu, 0x72076785u, 0x05005713u,
    0x95bf4a82u, 0xe2b87a14u, 0x7bb12baeu, 0x0cb61b38u, 0x92d28e9bu, 0xe5d5be0du, 0x7cdcefb7u, 0x0bdbdf21u,
    0x86d3d2d4u, 0xf1d4e242u, 0x68ddb3f8u, 0x1fda836eu, 0x81be16cdu, 0xf6b9265bu, 0x6fb077e1u, 0x18b74777u,
    0x88085ae6u, 0xff0f6a70u, 0x66063bcau, 0x11010b5cu, 0x8f659effu, 0xf862ae69u, 0x616bffd3u, 0x166ccf45u,
    0xa00ae278u, 0xd70dd2eeu, 0x4e048354u, 0x3903b3c2u, 0xa7672661u, 0xd06016f7u, 0x4969474du, 0x3e6e77dbu,
    0xaed16a4au, 0xd9d65adcu, 0x40df0b66u, 0x37d83bf0u, 0xa9bcae53u, 0xdebb9ec5u, 0x47b2cf7fu, 0x30b5ffe9u,
    0xbdbdf21cu, 0xcabac28au, 0x53b39330u, 0x24b4a3a6u, 0xbad03605u, 0xcdd70693u, 0x54de5729u, 0x23d967bfu,
    0xb3667a2eu, 0xc4614ab8u, 0x5d681b02u, 0x2a6f2b94u, 0xb40bbe37u, 0xc30c8ea1u, 0x5a05df1bu, 0x2d02ef8du,
};
static const struct u32_list CRC_TABLE = {(void *)CRC_TABLE_1, 256, 0};

// sanitize.rs:189-196
// IEEE CRC-32 as PNG chunks carry it.
uint32_t sanitize_crc32_ieee(struct u8_list data) {
    uint32_t crc = 0xffffffffu;
    for (uint32_t i = 0; i < data.count; i++)
        crc = CRC_TABLE.at[(crc ^ data.at[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}

// sanitize.rs:217-219
static bool sanitize_is_space(uint8_t b) {
    return b == '\t' || b == '\n' || b == '\x0c' || b == '\r' || b == ' ';
}

// sanitize.rs:221-233
void sanitize_escape_into(struct builder *out, struct slice text) {
    for (size_t i = 0; i < text.length; i++) {
        switch (text.at[i]) {
        case '&':
            put(out, TEXT("&amp;"));
            break;
        case '<':
            put(out, TEXT("&lt;"));
            break;
        case '>':
            put(out, TEXT("&gt;"));
            break;
        case '"':
            put(out, TEXT("&quot;"));
            break;
        case '\'':
            put(out, TEXT("&#39;"));
            break;
        case '\0':
            put_code_point(out, 0xfffd);
            break;
        default:
            put_byte(out, text.at[i]);
            break;
        }
    }
}

// sanitize.rs:237-241
// Decodes numeric character references (`&#106;`, `&#x6a;`, the `;` optional) and `&amp;` `&lt;`
// `&gt;` `&quot;` `&apos;`; any other `&` stays literal.
static struct slice sanitize_decode_entities(struct slice raw) {
    struct builder out = {};
    sanitize_decode_entities_into(&out, raw);
    return built(&out);
}

// sanitize.rs:243-262
static void sanitize_decode_entities_into(struct builder *out, struct slice raw) {
    size_t run = 0;
    for (size_t i = 0; i < raw.length;) {
        if (raw.at[i] != '&') {
            i++;
            continue;
        }
        struct u8_list rest = {(uint8_t *)(raw.at + i + 1), raw.length - i - 1, 0};
        struct scalar_size_pair_option entity = sanitize_entity_at(rest);
        if (!entity.some) {
            i++;
            continue;
        }
        put(out, slice_range(raw, run, i));
        put_code_point(out, entity.value.first);
        i += 1 + entity.value.second;
        run = i;
    }
    put(out, slice_from(raw, run));
}

// The value of an ASCII digit in `radix`, or -1.
static int entity_digit(uint8_t b, uint32_t radix) {
    int value = is_ascii_digit(b) ? b - '0' : is_ascii_hex(b) ? (b | 32) - 'a' + 10 : 99;
    return value < (int)radix ? value : -1;
}

// sanitize.rs:264-304
static struct scalar_size_pair_option sanitize_entity_at(struct u8_list rest) {
    struct slice text = {(const char *)rest.at, rest.count};
    if (slice_starts(text, TEXT("amp;")))
        return (struct scalar_size_pair_option){true, {'&', 4}};
    if (slice_starts(text, TEXT("lt;")))
        return (struct scalar_size_pair_option){true, {'<', 3}};
    if (slice_starts(text, TEXT("gt;")))
        return (struct scalar_size_pair_option){true, {'>', 3}};
    if (slice_starts(text, TEXT("quot;")))
        return (struct scalar_size_pair_option){true, {'"', 5}};
    if (slice_starts(text, TEXT("apos;")))
        return (struct scalar_size_pair_option){true, {'\'', 5}};
    if (!text.length || text.at[0] != '#')
        return (struct scalar_size_pair_option){};
    bool hex = text.length > 1 && (text.at[1] == 'x' || text.at[1] == 'X');
    size_t start = hex ? 2 : 1;
    uint32_t radix = hex ? 16 : 10;
    size_t digits = 0;
    while (start + digits < rest.count && entity_digit(rest.at[start + digits], radix) >= 0)
        digits++;
    if (!digits)
        return (struct scalar_size_pair_option){};
    uint32_t value = 0;
    for (size_t k = start; k < start + digits; k++) {
        uint64_t next = (uint64_t)value * radix + entity_digit(rest.at[k], radix);
        value = next > 0x110000 ? 0x110000 : (uint32_t)next;
    }
    size_t used = start + digits;
    if (used < rest.count && rest.at[used] == ';')
        used++;
    bool invalid = value == 0 || (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff;
    return (struct scalar_size_pair_option){true, {invalid ? 0xfffd : value, used}};
}

// sanitize.rs:308-319
// The `href` value as emitted: decoded, with C0 controls and DEL removed and outer spaces trimmed.
// `None` unless it begins with an allowed scheme.
struct slice_option sanitize_safe_href(struct slice raw) {
    struct builder decoded = {};
    struct slice text = sanitize_decode_entities(raw);
    for (size_t i = 0; i < text.length; i++) {
        uint8_t b = text.at[i];
        if (b >= 0x20 && b != 0x7f)
            put_byte(&decoded, text.at[i]);
    }
    struct slice value = slice_trim_of(built(&decoded), TEXT(" "));
    struct slice lower = slice_ascii_lower(value);
    for (uint32_t i = 0; i < ALLOWED_SCHEMES.count; i++)
        if (slice_starts(lower, ALLOWED_SCHEMES.at[i]))
            return (struct slice_option){true, value};
    return (struct slice_option){};
}

// sanitize.rs:329-391
// Parses one tag at `bytes[i] == '<'`. `Ok(None)`: a literal `<`. `Err(())`: the tag never
// closes, so the rest of the input is dropped.
static bool sanitize_parse_tag(struct slice input, size_t i, struct sanitize_tag_size_pair_option *out) {
    *out = (struct sanitize_tag_size_pair_option){};
    size_t p = i + 1;
    bool end = p < input.length && input.at[p] == '/';
    if (end)
        p++;
    if (!(p < input.length && is_ascii_letter(input.at[p])))
        return true;
    size_t name_start = p;
    while (p < input.length && !sanitize_is_space(input.at[p]) && input.at[p] != '/' && input.at[p] != '>')
        p++;
    struct slice name = slice_ascii_lower(slice_range(input, name_start, p));
    struct slice_option href = {};
    for (;;) {
        while (p < input.length && (sanitize_is_space(input.at[p]) || input.at[p] == '/'))
            p++;
        if (p >= input.length)
            return false;
        if (input.at[p] == '>') {
            *out = (struct sanitize_tag_size_pair_option){true, {{name, end, href}, p + 1}};
            return true;
        }
        size_t attr_start = p;
        p++;
        while (p < input.length && !sanitize_is_space(input.at[p])
               && !(input.at[p] == '/' || input.at[p] == '>' || input.at[p] == '='))
            p++;
        struct slice attr = slice_range(input, attr_start, p);
        while (p < input.length && sanitize_is_space(input.at[p]))
            p++;
        struct slice value = {};
        if (p < input.length && input.at[p] == '=') {
            p++;
            while (p < input.length && sanitize_is_space(input.at[p]))
                p++;
            if (p < input.length && (input.at[p] == '"' || input.at[p] == '\'')) {
                struct slice quote = slice_range(input, p, p + 1);
                uint32_t close = slice_find(input, quote, p + 1);
                if (close == NONE)
                    return false;
                value = slice_range(input, p + 1, close);
                p = close + 1;
            } else {
                size_t start = p;
                while (p < input.length && !sanitize_is_space(input.at[p]) && input.at[p] != '>')
                    p++;
                value = slice_range(input, start, p);
            }
        }
        if (!href.some && slice_equal_ignore_case(attr, TEXT("href")))
            href = (struct slice_option){true, value};
    }
}

// sanitize.rs:395-412
// Byte offset just past the `>` closing `</name …>`, or `None` when the end tag never comes.
static struct size_option sanitize_skip_body(struct slice input, size_t from, struct slice name) {
    size_t p = from;
    for (;;) {
        uint32_t off = slice_find(input, TEXT("</"), p);
        if (off == NONE)
            return (struct size_option){};
        size_t at = off + 2;
        size_t after = at + name.length;
        bool named = after <= input.length && slice_equal_ignore_case(slice_range(input, at, after), name);
        if (named
            && (after >= input.length || sanitize_is_space(input.at[after]) || input.at[after] == '/'
                || input.at[after] == '>')) {
            uint32_t close = slice_find(input, TEXT(">"), after);
            if (close == NONE)
                return (struct size_option){};
            return (struct size_option){true, close + 1};
        }
        p = at;
    }
}

// sanitize.rs:416-452
// A block separates adjacent runs and each explicit break survives. Omit ruby annotations before
// decoding entities so escaped brackets always stay text.
struct slice sanitize_plain_text(struct slice clean) {
    struct builder plain = {};
    bool separate = false;
    size_t annotation_depth = 0;
    size_t start = 0;
    for (;;) {
        uint32_t next = slice_find(clean, TEXT("<"), start);
        size_t end = next == NONE ? clean.length : next;
        struct slice part = slice_range(clean, start, end);
        struct slice tag = {}, run = part;
        slice_split_once(part, TEXT(">"), &tag, &run);
        if (slice_in(tag, "rt", "rp"))
            annotation_depth++;
        else if (slice_in(tag, "/rt", "/rp"))
            annotation_depth = annotation_depth ? annotation_depth - 1 : 0;
        if (annotation_depth == 0) {
            while (tag.length && tag.at[0] == '/')
                tag = slice_from(tag, 1);
            struct slice_list words = slice_split_ascii_whitespace(tag);
            struct slice name = words.count ? words.at[0] : (struct slice){};
            bool line_break = slice_list_has(VOID_TAGS, name);
            if (slice_list_has(BLOCK_TAGS, name))
                separate = plain.length && plain.at[plain.length - 1] != '\n';
            if (run.length || line_break) {
                if (separate) {
                    put_byte(&plain, '\n');
                    separate = false;
                }
                if (line_break)
                    put_byte(&plain, '\n');
                sanitize_decode_entities_into(&plain, run);
            }
        }
        if (next == NONE)
            break;
        start = next + 1;
    }
    return built(&plain);
}

// The index of the `ALLOWED_TAGS` entry equal to `name`, or `NONE`.
static uint32_t sanitize_allowed_tag(struct slice name) {
    for (uint32_t k = 0; k < ALLOWED_TAGS.count; k++)
        if (slice_equal(ALLOWED_TAGS.at[k], name))
            return k;
    return NONE;
}

static void sanitize_put_close(struct builder *out, struct slice name) {
    put(out, TEXT("</"));
    put(out, name);
    put_byte(out, '>');
}

// sanitize.rs:455-496
bool sanitize_html(struct slice input, struct slice *out, struct sanitize_error *error) {
    if (!sanitize_check_cap(input.length, error))
        return false;
    struct builder html = {};
    struct slice_list open = {};
    size_t i = 0, text_start = 0;
    while (i < input.length) {
        if (input.at[i] != '<') {
            i++;
            continue;
        }
        sanitize_escape_into(&html, sanitize_decode_entities(slice_range(input, text_start, i)));
        bool has_second = i + 1 < input.length;
        uint8_t second = has_second ? input.at[i + 1] : 0;
        struct size_option next = {};
        if (has_second && second == '!' && slice_starts(slice_from(input, i), TEXT("<!--"))) {
            uint32_t end = slice_find(input, TEXT("-->"), i + 4);
            if (end != NONE)
                next = (struct size_option){true, end + 3};
        } else if (has_second && (second == '!' || second == '?')) {
            uint32_t end = slice_find(input, TEXT(">"), i);
            if (end != NONE)
                next = (struct size_option){true, end + 1};
        } else {
            struct sanitize_tag_size_pair_option tag = {};
            if (!sanitize_parse_tag(input, i, &tag)) {
                next = (struct size_option){};
            } else if (tag.some) {
                next = sanitize_emit_tag(input, &html, &open, tag.value.first, tag.value.second);
            } else {
                put(&html, TEXT("&lt;"));
                next = (struct size_option){true, i + 1};
            }
        }
        if (!next.some) {
            text_start = input.length;
            break;
        }
        i = next.value;
        text_start = next.value;
    }
    sanitize_escape_into(&html, sanitize_decode_entities(slice_from(input, text_start)));
    struct slice *name;
    while ((name = POP(&open)))
        sanitize_put_close(&html, *name);
    *out = built(&html);
    return true;
}

// sanitize.rs:499-538
// Emits an allowed tag and answers where scanning resumes (`None`: drop the rest).
static struct size_option sanitize_emit_tag(struct slice input, struct builder *out, struct slice_list *open,
                                            struct sanitize_tag tag, size_t after) {
    if (!tag.end && slice_list_has(DROP_BODY_TAGS, tag.name))
        return sanitize_skip_body(input, after, tag.name);
    uint32_t k = sanitize_allowed_tag(tag.name);
    if (k == NONE)
        return (struct size_option){true, after};
    struct slice name = ALLOWED_TAGS.at[k];
    bool void_tag = slice_list_has(VOID_TAGS, name);
    if (tag.end) {
        uint32_t at = NONE;
        for (uint32_t j = open->count; j > 0 && at == NONE; j--)
            if (slice_equal(open->at[j - 1], name))
                at = j - 1;
        if (at != NONE) {
            for (uint32_t j = open->count; j > at; j--)
                sanitize_put_close(out, open->at[j - 1]);
            open->count = at;
        }
        return (struct size_option){true, after};
    }
    if (!void_tag && open->count >= SANITIZE_MAX_DEPTH)
        return (struct size_option){true, after};
    put_byte(out, '<');
    put(out, name);
    if (tag.href.some && slice_is(name, "a")) {
        struct slice_option href = sanitize_safe_href(tag.href.value);
        if (href.some) {
            put(out, TEXT(" href=\""));
            sanitize_escape_into(out, href.value);
            put_byte(out, '"');
        }
    }
    put_byte(out, '>');
    if (!void_tag)
        PUSH(open, name);
    return (struct size_option){true, after};
}
