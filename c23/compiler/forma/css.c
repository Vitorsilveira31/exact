// forma/src/css.rs
#include "forma.h"

static struct slice css_depth_words(void);
static struct size_option css_ident_len(struct u8_list s);
static bool css_ident_start(uint8_t b);
static bool css_ident_char(uint8_t b);
static void css_reader_skip_space(struct css_reader *self);
static bool css_reader_call_in(struct css_reader *self, size_t start, struct slice name, struct item *out,
                               struct slice *error);

// css.rs:40-50
struct slice_slice_pair_option css_over_bytes(struct slice what, struct slice text) {
    if (text.length <= CSS_MAX_VALUE_BYTES)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){
        true,
        {TEXT("forma-value-size"),
         format("{} is at most {} bytes; this one is {}", what, CSS_MAX_VALUE_BYTES, text.length)}};
}

// css.rs:54-87
struct slice_slice_pair_option css_over_limit(struct slice text) {
    if (text.length > CSS_MAX_VALUE_BYTES)
        return (struct slice_slice_pair_option){
            true,
            {TEXT("forma-value-size"),
             format("a value is at most {} bytes; this one is {}", CSS_MAX_VALUE_BYTES, text.length)}};
    // As the reader nests: a quoted string's text is no function.
    // (a single-quoted family's text is no function either: the reader
    // counts the levels it recurses whatever this scan saw)
    size_t depth = 0, deepest = 0;
    uint8_t quoted = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = text.at[i];
        if (!quoted && (b == '"' || b == '\''))
            quoted = b;
        else if (quoted) {
            if (b == quoted)
                quoted = 0;
        } else if (b == '(') {
            depth++;
            if (depth > deepest)
                deepest = depth;
        } else if (b == ')')
            depth = depth > 0 ? depth - 1 : 0;
    }
    if (deepest <= CSS_MAX_VALUE_DEPTH)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){
        true, {TEXT("forma-value-depth"), format("{}; this one nests {}", css_depth_words(), deepest)}};
}

// What a value nested past `MAX_VALUE_DEPTH` is refused with: the scan above says it with its
// depth; the reader, which also counts the levels it recurses (a platform colour's fallback is
// read again), says it alone.
static struct slice css_depth_words(void) {
    return format("a value nests at most {} functions deep", CSS_MAX_VALUE_DEPTH);
}

// css.rs:98-104
struct slice css_refusal_id(struct slice text, struct slice why) {
    struct slice_slice_pair_option limit = css_over_limit(text);
    if (limit.some)
        return limit.value.first;
    if (slice_starts(why, css_depth_words()))
        return TEXT("forma-value-depth");
    return TEXT("forma-syntax");
}

// css.rs:107-109
bool css_is_single_ident(struct slice text) {
    struct size_option len = css_ident_len(bytes_of_text(text));
    return text.length <= CSS_MAX_VALUE_BYTES && len.some && len.value == text.length;
}

// The length of the leading identifier, before a possible function call.
static struct size_option css_ident_len(struct u8_list s) {
    if (!s.count)
        return (struct size_option){};
    uint8_t first = s.at[0];
    if (!css_ident_start(first)
        && !(first == '-' && s.count > 1 && (css_ident_start(s.at[1]) || s.at[1] == '-')))
        return (struct size_option){};
    size_t i = 1;
    while (i < s.count) {
        uint8_t b = s.at[i];
        if (!css_ident_char(b) && !(b == '.' && i + 1 < s.count && css_ident_start(s.at[i + 1])))
            break;
        i++;
    }
    return (struct size_option){true, i};
}

// css.rs:132-137
bool css_parse(struct slice text, struct item_list *out, struct slice *error) {
    struct slice_slice_pair_option limit = css_over_limit(text);
    if (limit.some) {
        *error = limit.value.second;
        return false;
    }
    return css_parse_at(text, 0, out, error);
}

// css.rs:141-156
bool css_parse_at(struct slice text, size_t depth, struct item_list *out, struct slice *error) {
    struct css_reader p = {bytes_of_text(text), text, 0, depth};
    struct item_list items = {};
    TRY(css_reader_items(&p, false, &items, error));
    if (p.i < p.s.count) {
        *error = format("`{}` is not CSS value text", slice_from(text, (uint32_t)p.i));
        return false;
    }
    if (!items.count) {
        *error = TEXT("an empty value");
        return false;
    }
    *out = items;
    return true;
}

// css.rs:166-168
static bool css_ident_start(uint8_t b) {
    return is_ascii_letter(b) || b == '_' || b >= 0x80;
}

// css.rs:170-172
static bool css_ident_char(uint8_t b) {
    return css_ident_start(b) || is_ascii_digit(b) || b == '-';
}

// css.rs:175-177
struct u8_option css_reader_peek(const struct css_reader *self, size_t at) {
    if (self->i + at < self->s.count)
        return (struct u8_option){true, self->s.at[self->i + at]};
    return (struct u8_option){};
}

// Whether the byte at `at` from the reader's position passes `test`.
static bool css_reader_is(const struct css_reader *self, size_t at, bool (*test)(uint32_t)) {
    struct u8_option b = css_reader_peek(self, at);
    return b.some && test(b.value);
}

// Whether the byte at `at` from the reader's position is `c`.
static bool css_reader_is_byte(const struct css_reader *self, size_t at, uint8_t c) {
    struct u8_option b = css_reader_peek(self, at);
    return b.some && b.value == c;
}

// css.rs:179-183
static void css_reader_skip_space(struct css_reader *self) {
    while (css_reader_is(self, 0, is_ascii_space))
        self->i++;
}

// css.rs:186-202
bool css_reader_items(struct css_reader *self, bool nested, struct item_list *out, struct slice *error) {
    *out = (struct item_list){};
    while (true) {
        css_reader_skip_space(self);
        struct u8_option c = css_reader_peek(self, 0);
        if (!c.some)
            return true;
        if (c.value == ',' || c.value == ')') {
            if (nested)
                return true;
            *error = format("`{}` outside a function", CHAR(c.value));
            return false;
        }
        struct item it = {};
        TRY(css_reader_item(self, &it, error));
        PUSH(out, it);
    }
}

// css.rs:204-258
bool css_reader_item(struct css_reader *self, struct item *out, struct slice *error) {
    uint8_t b = css_reader_peek(self, 0).value;
    size_t start = self->i;
    if (b == '/') {
        self->i++;
        *out = (struct item){.kind = ITEM_SLASH};
        return true;
    }
    if (b == '*') {
        self->i++;
        *out = (struct item){.kind = ITEM_OP, .op = '*'};
        return true;
    }
    // A calc() group, `(r + g)`: a function with no name.
    if (b == '(')
        return css_reader_call(self, start, TEXT(""), out, error);
    if (b == '#') {
        self->i++;
        while (css_reader_is(self, 0, is_ascii_alphanumeric))
            self->i++;
        *out = (struct item){.kind = ITEM_HASH,
                             .hash = slice_ascii_lower(slice_range(self->text, start + 1, self->i))};
        return true;
    }
    if (b == '"') {
        uint32_t end = slice_find(slice_from(self->text, start + 1), TEXT("\""), 0);
        if (end == NONE) {
            *error = TEXT("a string with no closing `\"`");
            return false;
        }
        self->i = start + 1 + end + 1;
        *out = (struct item){.kind = ITEM_STR, .str = slice_range(self->text, start + 1, start + 1 + end)};
        return true;
    }
    bool signed_ = b == '+' || b == '-';
    struct u8_option after_sign = signed_ ? css_reader_peek(self, 1) : (struct u8_option){true, b};
    size_t digit_at = signed_ ? 2 : 1;
    bool numeric =
        (after_sign.some && is_ascii_digit(after_sign.value))
        || (after_sign.some && after_sign.value == '.' && css_reader_is(self, digit_at, is_ascii_digit));
    if (numeric)
        return css_reader_number(self, out, error);
    struct u8_option next = css_reader_peek(self, 1);
    if (signed_ && (!next.some || is_ascii_space(next.value))) {
        self->i++;
        *out = (struct item){.kind = ITEM_OP, .op = b};
        return true;
    }
    struct size_option len = css_ident_len(SUBLIST(self->s, (uint32_t)start, self->s.count));
    if (len.some) {
        self->i += len.value;
        struct slice name = slice_range(self->text, (uint32_t)start, (uint32_t)self->i);
        if (css_reader_is_byte(self, 0, '('))
            return css_reader_call(self, start, name, out, error);
        *out = (struct item){.kind = ITEM_IDENT, .ident = name};
        return true;
    }
    *error = format("`{}` is not CSS value text", slice_from(self->text, (uint32_t)start));
    return false;
}

// css.rs:260-299
bool css_reader_number(struct css_reader *self, struct item *out, struct slice *error) {
    size_t start = self->i;
    if (css_reader_is_byte(self, 0, '+') || css_reader_is_byte(self, 0, '-'))
        self->i++;
    while (css_reader_is(self, 0, is_ascii_digit))
        self->i++;
    if (css_reader_is_byte(self, 0, '.') && css_reader_is(self, 1, is_ascii_digit)) {
        self->i++;
        while (css_reader_is(self, 0, is_ascii_digit))
            self->i++;
    }
    if (css_reader_is_byte(self, 0, 'e') || css_reader_is_byte(self, 0, 'E')) {
        size_t sign = css_reader_is_byte(self, 1, '+') || css_reader_is_byte(self, 1, '-') ? 1 : 0;
        if (css_reader_is(self, 1 + sign, is_ascii_digit)) {
            self->i += 1 + sign;
            while (css_reader_is(self, 0, is_ascii_digit))
                self->i++;
        }
    }
    struct slice text = slice_range(self->text, (uint32_t)start, (uint32_t)self->i);
    double n = 0;
    struct parse_float_error float_error = {};
    if (!num_parse_f64(text, &n, &float_error) || !isfinite(n)) {
        *error = format("`{}` is not a number", text);
        return false;
    }
    if (css_reader_is_byte(self, 0, '%')) {
        self->i++;
        *out = (struct item){.kind = ITEM_PERCENT, .percent = n};
        return true;
    }
    size_t unit = self->i;
    while (css_reader_is(self, 0, is_ascii_letter))
        self->i++;
    if (self->i > unit) {
        struct slice name = slice_ascii_lower(slice_range(self->text, (uint32_t)unit, (uint32_t)self->i));
        *out = (struct item){.kind = ITEM_DIM, .dim = {.value = n, .unit = name}};
        return true;
    }
    *out = (struct item){.kind = ITEM_NUMBER, .number = n};
    return true;
}

// css.rs:302-311
bool css_reader_call(struct css_reader *self, size_t start, struct slice name, struct item *out,
                     struct slice *error) {
    // Counted as it recurses, whatever the scan before it saw.
    if (self->depth >= CSS_MAX_VALUE_DEPTH) {
        *error = css_depth_words();
        return false;
    }
    self->depth++;
    bool ok = css_reader_call_in(self, start, name, out, error);
    self->depth--;
    return ok;
}

// css.rs:313-338
static bool css_reader_call_in(struct css_reader *self, size_t start, struct slice name, struct item *out,
                               struct slice *error) {
    self->i++;
    if (slice_equal_ignore_case(name, TEXT("-exact-platform-color")))
        return css_reader_platform(self, start, name, out, error);
    struct item_list_list args = {};
    while (true) {
        struct item_list arg = {};
        TRY(css_reader_items(self, true, &arg, error));
        PUSH(&args, arg);
        struct u8_option c = css_reader_peek(self, 0);
        if (!c.some || (c.value != ',' && c.value != ')')) {
            *error = format("`{}(` has no closing `)`", name);
            return false;
        }
        self->i++;
        if (c.value == ')')
            break;
    }
    if (args.count == 1 && args.at[0].count == 0)
        args.count = 0;
    *out = (struct item){
        .kind = ITEM_FUNC,
        .func = {slice_ascii_lower(name), args, slice_range(self->text, (uint32_t)start, (uint32_t)self->i)}};
    return true;
}

// css.rs:345-380
bool css_reader_platform(struct css_reader *self, size_t start, struct slice name, struct item *out,
                         struct slice *error) {
    struct slice text = self->text;
    size_t open = self->i;
    size_t depth = 0;
    bool quoted = false, found = false;
    size_t close = 0;
    for (size_t i = open; i < text.length; i++) {
        uint8_t c = text.at[i];
        if (c == '"')
            quoted = !quoted;
        else if (quoted)
            continue;
        else if (c == '(')
            depth++;
        else if (c == ')' && depth == 0) {
            close = i;
            found = true;
            break;
        } else if (c == ')')
            depth--;
    }
    if (!found) {
        *error = format("`{}(` has no closing `)`", name);
        return false;
    }
    struct slice rest = slice_range(text, (uint32_t)open, (uint32_t)close);
    struct slice_list parts = {};
    struct slice_slice_pair_option split;
    while ((split = lex_split_top(rest, ',')).some) {
        PUSH(&parts, split.value.first);
        rest = split.value.second;
    }
    struct item_list_list args = {};
    EACH (part, parts) {
        struct item_list one = {};
        PUSH(&one, ((struct item){.kind = ITEM_STR, .str = slice_trim(*part)}));
        PUSH(&args, one);
    }
    struct item_list fallback = {};
    TRY(css_parse_at(slice_trim(rest), self->depth, &fallback, error));
    PUSH(&args, fallback);
    self->i = close + 1;
    *out = (struct item){
        .kind = ITEM_FUNC,
        .func = {slice_ascii_lower(name), args, slice_range(text, (uint32_t)start, (uint32_t)self->i)}};
    return true;
}
