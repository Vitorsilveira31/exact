// scene/src/reorder_payload.rs
#include "scene.h"

static void reorder_payload_skip_ws(struct u8_list b, size_t *i);
static bool reorder_payload_expect_comma(struct u8_list b, size_t *i);
static struct slice_option reorder_payload_parse_json_string(struct u8_list b, size_t *i);
static struct u16_option reorder_payload_parse_hex4(struct u8_list b, size_t *i);

// reorder_payload.rs:24-72
struct reorder_drop_payload_option reorder_payload_parse_reorder_drop_payload(struct slice raw) {
    if (raw.length > REORDER_PAYLOAD_REORDER_DROP_MAX_PAYLOAD_BYTES)
        return (struct reorder_drop_payload_option){};
    struct u8_list bytes = bytes_of_text(raw);
    size_t i = 0;
    reorder_payload_skip_ws(bytes, &i);
    if (i >= bytes.count || bytes.at[i] != '[')
        return (struct reorder_drop_payload_option){};
    i++;

    reorder_payload_skip_ws(bytes, &i);
    struct slice_option item_key = reorder_payload_parse_json_string(bytes, &i);
    if (!item_key.some)
        return (struct reorder_drop_payload_option){};
    if (!reorder_payload_expect_comma(bytes, &i))
        return (struct reorder_drop_payload_option){};

    reorder_payload_skip_ws(bytes, &i);
    struct slice_option before_key = {};
    if (i + 4 <= bytes.count && slice_equal((struct slice){(const char *)(bytes.at + i), 4}, TEXT("null"))) {
        i += 4;
    } else {
        before_key = reorder_payload_parse_json_string(bytes, &i);
        if (!before_key.some)
            return (struct reorder_drop_payload_option){};
    }
    if (!reorder_payload_expect_comma(bytes, &i))
        return (struct reorder_drop_payload_option){};

    reorder_payload_skip_ws(bytes, &i);
    struct slice_option from_list_id = reorder_payload_parse_json_string(bytes, &i);
    if (!from_list_id.some)
        return (struct reorder_drop_payload_option){};
    if (!reorder_payload_expect_comma(bytes, &i))
        return (struct reorder_drop_payload_option){};

    reorder_payload_skip_ws(bytes, &i);
    struct slice_option to_list_id = reorder_payload_parse_json_string(bytes, &i);
    if (!to_list_id.some)
        return (struct reorder_drop_payload_option){};

    reorder_payload_skip_ws(bytes, &i);
    if (i >= bytes.count || bytes.at[i] != ']')
        return (struct reorder_drop_payload_option){};
    i++;
    reorder_payload_skip_ws(bytes, &i);
    if (i != bytes.count)
        return (struct reorder_drop_payload_option){};
    if (from_list_id.value.length == 0 || to_list_id.value.length == 0)
        return (struct reorder_drop_payload_option){};
    if (before_key.some && slice_equal(before_key.value, item_key.value))
        return (struct reorder_drop_payload_option){};
    return (struct reorder_drop_payload_option){
        true,
        {item_key.value, before_key, from_list_id.value, to_list_id.value},
    };
}

// reorder_payload.rs:74-78
static void reorder_payload_skip_ws(struct u8_list b, size_t *i) {
    while (*i < b.count && (b.at[*i] == ' ' || b.at[*i] == '\t' || b.at[*i] == '\r' || b.at[*i] == '\n'))
        (*i)++;
}

// reorder_payload.rs:80-88
static bool reorder_payload_expect_comma(struct u8_list b, size_t *i) {
    reorder_payload_skip_ws(b, i);
    if (*i < b.count && b.at[*i] == ',') {
        (*i)++;
        return true;
    }
    return false;
}

// reorder_payload.rs:90-150
static struct slice_option reorder_payload_parse_json_string(struct u8_list b, size_t *i) {
    if (*i >= b.count || b.at[*i] != '"')
        return (struct slice_option){};
    (*i)++;
    struct builder out = {};
    while (*i < b.count) {
        uint8_t c = b.at[*i];
        if (c == '"') {
            (*i)++;
            return (struct slice_option){true, built(&out)};
        }
        if (c == '\\') {
            (*i)++;
            if (*i >= b.count)
                return (struct slice_option){};
            uint8_t esc = b.at[*i];
            (*i)++;
            switch (esc) {
            case '"':
                put_byte(&out, '"');
                break;
            case '\\':
                put_byte(&out, '\\');
                break;
            case '/':
                put_byte(&out, '/');
                break;
            case 'b':
                put_byte(&out, '\b');
                break;
            case 'f':
                put_byte(&out, '\f');
                break;
            case 'n':
                put_byte(&out, '\n');
                break;
            case 'r':
                put_byte(&out, '\r');
                break;
            case 't':
                put_byte(&out, '\t');
                break;
            case 'u': {
                struct u16_option code = reorder_payload_parse_hex4(b, i);
                if (!code.some)
                    return (struct slice_option){};
                if (code.value >= 0xD800 && code.value <= 0xDBFF) {
                    if (*i + 2 > b.count || b.at[*i] != '\\' || b.at[*i + 1] != 'u')
                        return (struct slice_option){};
                    *i += 2;
                    struct u16_option low = reorder_payload_parse_hex4(b, i);
                    if (!low.some || low.value < 0xDC00 || low.value > 0xDFFF)
                        return (struct slice_option){};
                    uint32_t scalar =
                        0x10000 + ((((uint32_t)code.value - 0xD800) << 10) | ((uint32_t)low.value - 0xDC00));
                    put_code_point(&out, scalar);
                } else if (code.value >= 0xDC00 && code.value <= 0xDFFF) {
                    return (struct slice_option){};
                } else {
                    put_code_point(&out, code.value);
                }
                break;
            }
            default:
                return (struct slice_option){};
            }
        } else if (c <= 0x1F) {
            return (struct slice_option){};
        } else {
            size_t start = *i;
            while (*i < b.count && b.at[*i] >= 0x20 && b.at[*i] != '"' && b.at[*i] != '\\')
                (*i)++;
            struct slice seg = {(const char *)(b.at + start), (uint32_t)(*i - start)};
            if (!text_is_utf8(seg))
                return (struct slice_option){};
            put(&out, seg);
        }
    }
    return (struct slice_option){};
}

// reorder_payload.rs:152-166
static struct u16_option reorder_payload_parse_hex4(struct u8_list b, size_t *i) {
    if (*i + 4 > b.count)
        return (struct u16_option){};
    uint16_t val = 0;
    for (size_t k = *i; k < *i + 4; k++) {
        uint8_t c = b.at[k];
        uint16_t d;
        if (c >= '0' && c <= '9')
            d = c - '0';
        else if (c >= 'a' && c <= 'f')
            d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F')
            d = c - 'A' + 10;
        else
            return (struct u16_option){};
        val = (uint16_t)((val << 4) | d);
    }
    *i += 4;
    return (struct u16_option){true, val};
}
