// kernel/schema/src/font_features.rs
#include "schema.h"

#define SHAPE                                                                                                \
    TEXT("each feature is a quoted tag, as `\"cv05\"`, then an optional value; features are separated by "   \
         "commas")
static const uint32_t FONT_FEATURES_MAX_VALUE = UINT16_MAX;

static bool font_features_is_ws(uint8_t b);
static struct u32_option font_features_hex_val(uint8_t b);
static bool word_buf_eq_ascii_ci(const struct word_buf *self, struct u8_list target);
static bool font_features_tokens_is_eof(const struct font_features_tokens *self);
static struct u8_option font_features_tokens_peek_byte(const struct font_features_tokens *self, size_t ahead);
static struct scalar_option font_features_tokens_next_char(struct font_features_tokens *self);

// font_features.rs:19-22
const struct font_features FONT_FEATURES_DEFAULT = {};

// font_features.rs:47-49
struct font_features_option font_features_parse(struct slice css) {
    struct font_features value = {};
    struct slice error = {};
    if (!font_features_check(css, &value, &error))
        return (struct font_features_option){};
    return (struct font_features_option){true, value};
}

// font_features.rs:57-91
bool font_features_check(struct slice css, struct font_features *out, struct slice *error) {
    *out = (struct font_features){};
    struct font_features_tokens t = {css, 0};
    font_features_tokens_space(&t);
    struct word_buf word = font_features_tokens_word(&t);
    if (word_buf_eq_ascii_ci(&word, LIST_OF(struct u8_list, 'n', 'o', 'r', 'm', 'a', 'l'))) {
        font_features_tokens_space(&t);
        if (font_features_tokens_is_eof(&t))
            return true;
        *error = SHAPE;
        return false;
    }
    t.i = 0;
    for (;;) {
        font_features_tokens_space(&t);
        uint32_t tag = 0;
        TRY(font_features_tokens_tag(&t, &tag, error));
        font_features_tokens_space(&t);
        uint32_t value = 0;
        TRY(font_features_tokens_value(&t, &value, error));
        font_features_tokens_space(&t);
        bool found = false;
        for (uint32_t i = 0; i < out->len && !found; i++) {
            if (out->features.at[i].first == tag) {
                out->features.at[i].second = value;
                found = true;
            }
        }
        if (!found) {
            if (out->len == FONT_FEATURES_MAX) {
                *error = TEXT("at most 16 distinct features in one font-feature-settings");
                return false;
            }
            out->features.at[out->len] = (struct u32_u32_pair){tag, value};
            out->len++;
        }
        struct scalar_option next = font_features_tokens_next_char(&t);
        if (!next.some)
            return true;
        if (next.value != ',') {
            *error = SHAPE;
            return false;
        }
    }
}

// font_features.rs:122-125
struct u32_slice_pair_option font_features_split_tag(struct slice css) {
    struct font_features_tokens tokens = {css, 0};
    uint32_t tag = 0;
    struct slice error = {};
    if (!font_features_tokens_tag(&tokens, &tag, &error))
        return (struct u32_slice_pair_option){};
    return (struct u32_slice_pair_option){true, {tag, slice_from(tokens.s, (uint32_t)tokens.i)}};
}

// font_features.rs:141-143
static bool font_features_is_ws(uint8_t b) {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0c;
}

// font_features.rs:146-153
static struct u32_option font_features_hex_val(uint8_t b) {
    if (b >= '0' && b <= '9')
        return (struct u32_option){true, (uint32_t)(b - '0')};
    if (b >= 'a' && b <= 'f')
        return (struct u32_option){true, (uint32_t)(b - 'a' + 10)};
    if (b >= 'A' && b <= 'F')
        return (struct u32_option){true, (uint32_t)(b - 'A' + 10)};
    return (struct u32_option){};
}

// font_features.rs:166-170
static bool word_buf_eq_ascii_ci(const struct word_buf *self, struct u8_list target) {
    if (self->total_chars != target.count || self->len != target.count)
        return false;
    for (uint32_t i = 0; i < target.count; i++) {
        uint8_t a = self->buf.at[i];
        uint8_t b = target.at[i];
        if (is_ascii_upper(a))
            a = (uint8_t)(a + ('a' - 'A'));
        if (is_ascii_upper(b))
            b = (uint8_t)(b + ('a' - 'A'));
        if (a != b)
            return false;
    }
    return true;
}

// font_features.rs:181-183
static bool font_features_tokens_is_eof(const struct font_features_tokens *self) {
    return self->i >= self->s.length;
}

// font_features.rs:186-188
static struct u8_option font_features_tokens_peek_byte(const struct font_features_tokens *self,
                                                       size_t ahead) {
    if (self->i + ahead >= self->s.length)
        return (struct u8_option){};
    return (struct u8_option){true, (uint8_t)self->s.at[self->i + ahead]};
}

// font_features.rs:191-200
static struct scalar_option font_features_tokens_next_char(struct font_features_tokens *self) {
    if (self->i >= self->s.length)
        return (struct scalar_option){};
    uint8_t b = (uint8_t)self->s.at[self->i];
    if (b < 0x80) {
        self->i++;
        return (struct scalar_option){true, b};
    }
    uint32_t at = (uint32_t)self->i;
    uint32_t c = next_code_point(self->s, &at);
    self->i = at;
    return (struct scalar_option){true, c};
}

// font_features.rs:203-222
void font_features_tokens_space(struct font_features_tokens *self) {
    const struct slice s = self->s;
    for (;;) {
        while (self->i < s.length && font_features_is_ws((uint8_t)s.at[self->i]))
            self->i++;
        if (self->i + 1 < s.length && s.at[self->i] == '/' && s.at[self->i + 1] == '*') {
            self->i += 2;
            while (self->i < s.length) {
                if (s.at[self->i] == '*' && self->i + 1 < s.length && s.at[self->i + 1] == '/') {
                    self->i += 2;
                    break;
                }
                self->i++;
            }
        } else {
            return;
        }
    }
}

// font_features.rs:226-268
bool font_features_tokens_tag(struct font_features_tokens *self, uint32_t *out, struct slice *error) {
    const struct slice TAG =
        TEXT("a feature's tag is exactly four printable ASCII characters, as `\"tnum\"`");
    struct u8_option open = font_features_tokens_peek_byte(self, 0);
    if (!open.some || (open.value != '"' && open.value != '\'')) {
        *error = SHAPE;
        return false;
    }
    self->i++;
    uint32_t quote = open.value;
    uint8_t bytes[4] = {};
    uint32_t len = 0;
    struct scalar_option c;
    while ((c = font_features_tokens_next_char(self)).some) {
        if (c.value == quote)
            break;
        if (c.value == '\n' || c.value == '\r' || c.value == 0x0c) {
            *error = TEXT("a feature's tag is a string on one line");
            return false;
        }
        if (c.value == '\\') {
            struct u8_option after = font_features_tokens_peek_byte(self, 0);
            if (!after.some)
                break;
            if (after.value == '\r') {
                self->i++;
                struct u8_option lf = font_features_tokens_peek_byte(self, 0);
                if (lf.some && lf.value == '\n')
                    self->i++;
                continue;
            }
            if (after.value == '\n' || after.value == 0x0c) {
                self->i++;
                continue;
            }
            c.value = font_features_tokens_escape(self);
        }
        if (c.value < ' ' || c.value > '~' || len == sizeof bytes) {
            *error = TAG;
            return false;
        }
        bytes[len++] = (uint8_t)c.value;
    }
    if (len != sizeof bytes) {
        *error = TAG;
        return false;
    }
    *out = (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
    return true;
}

// font_features.rs:272-296
uint32_t font_features_tokens_escape(struct font_features_tokens *self) {
    uint32_t val = 0;
    size_t count = 0;
    while (count < 6) {
        struct u8_option b = font_features_tokens_peek_byte(self, 0);
        struct u32_option digit = b.some ? font_features_hex_val(b.value) : (struct u32_option){};
        if (!digit.some)
            break;
        self->i++;
        val = (val << 4) | digit.value;
        count++;
    }
    if (count == 0) {
        struct scalar_option c = font_features_tokens_next_char(self);
        return c.some ? c.value : 0xFFFD;
    }
    struct u8_option first = font_features_tokens_peek_byte(self, 0);
    struct u8_option second = font_features_tokens_peek_byte(self, 1);
    if (first.some && first.value == '\r' && second.some && second.value == '\n')
        self->i += 2;
    else if (first.some && font_features_is_ws(first.value))
        self->i++;
    // Zero, a surrogate and a value past U+10FFFF are not characters.
    if (val == 0 || val > 0x10FFFF || (val >= 0xD800 && val <= 0xDFFF))
        return 0xFFFD;
    return val;
}

// Adds one character to `word`.
static void word_buf_push_char(struct word_buf *self, uint32_t c) {
    size_t idx = self->total_chars;
    self->total_chars++;
    if (c >= 0x80) {
        self->all_ascii_digits = false;
        return;
    }
    uint8_t b = (uint8_t)c;
    if (self->len < sizeof self->buf.at) {
        self->buf.at[self->len] = b;
        self->len++;
    }
    if (idx == 0 && b == '+')
        return;
    if (is_ascii_digit(b)) {
        self->has_digits = true;
        uint64_t n = (uint64_t)self->sat_num * 10 + (uint64_t)(b - '0');
        self->sat_num = n > UINT32_MAX ? UINT32_MAX : (uint32_t)n;
    } else {
        self->all_ascii_digits = false;
    }
}

// font_features.rs:300-365
struct word_buf font_features_tokens_word(struct font_features_tokens *self) {
    struct word_buf out = {};
    out.all_ascii_digits = true;
    for (;;) {
        struct u8_option b = font_features_tokens_peek_byte(self, 0);
        if (!b.some)
            return out;
        struct u8_option after = font_features_tokens_peek_byte(self, 1);
        if (b.value == '\\' && after.some && after.value != '\n' && after.value != '\r'
            && after.value != 0x0c) {
            self->i++;
            uint32_t c = font_features_tokens_escape(self);
            word_buf_push_char(&out, c);
            out.escaped = true;
        } else if (b.value < 0x80) {
            uint8_t ch = b.value;
            if (!is_ascii_alphanumeric(ch) && ch != '+' && ch != '-' && ch != '.' && ch != '_' && ch != '%')
                return out;
            self->i++;
            word_buf_push_char(&out, ch);
        } else {
            struct scalar_option c = font_features_tokens_next_char(self);
            if (!c.some)
                return out;
            word_buf_push_char(&out, c.value);
        }
    }
}

// font_features.rs:369-385
bool font_features_tokens_value(struct font_features_tokens *self, uint32_t *out, struct slice *error) {
    const struct slice WHY = TEXT("a feature's value is a non-negative integer, `on` or `off`");
    struct word_buf word = font_features_tokens_word(self);
    if (word.total_chars == 0) {
        *out = 1;
        return true;
    }
    if (word_buf_eq_ascii_ci(&word, LIST_OF(struct u8_list, 'o', 'n'))) {
        *out = 1;
        return true;
    }
    if (word_buf_eq_ascii_ci(&word, LIST_OF(struct u8_list, 'o', 'f', 'f'))) {
        *out = 0;
        return true;
    }
    if (word.escaped || !word.all_ascii_digits || !word.has_digits) {
        *error = WHY;
        return false;
    }
    *out = word.sat_num < FONT_FEATURES_MAX_VALUE ? word.sat_num : FONT_FEATURES_MAX_VALUE;
    return true;
}
