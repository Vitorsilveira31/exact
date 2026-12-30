// engine/core-http/src/json.rs
#include "core-http.h"

static void core_http_json_json_u8_list_count_byte(struct core_http_json_json_u8_list *self);
static bool core_http_json_json_u8_list_token_byte(struct core_http_json_json_u8_list *self, size_t *left,
                                                   uint8_t *out, struct core_fault *error);
static bool core_http_json_json_u8_list_unicode_escape(struct core_http_json_json_u8_list *self, size_t *left,
                                                       uint32_t *out, struct core_fault *error);

// The input is a list of chunks. The next byte is the first byte of the first chunk that has one;
// a read moves the start of its chunk on, and chunks that are used up leave the list.
static struct u8_list *json_front(struct core_http_json_json_u8_list *self) {
    while (self->input.count && !self->input.at[0].count)
        POP_FRONT(&self->input);
    return FIRST(self->input);
}

static void json_drop_byte(struct u8_list *chunk) {
    chunk->at++;
    chunk->count--;
    chunk->room -= chunk->room != 0;
}

static void json_skip(struct core_http_json_json_u8_list *self) {
    json_drop_byte(json_front(self));
    core_http_json_json_u8_list_count_byte(self);
}

static bool json_bad(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
    return false;
}

static int json_hex_value(uint8_t b) {
    if (b >= '0' && b <= '9')
        return b - '0';
    if (b >= 'a' && b <= 'f')
        return b - 'a' + 10;
    if (b >= 'A' && b <= 'F')
        return b - 'A' + 10;
    return -1;
}

// The plain ASCII run of a string, emitted as one piece once it is complete or the string ends.
struct json_run {
    bool (*emit)(void *context, struct slice, struct core_fault *error);
    void *context;
    uint8_t bytes[64];
    size_t held;
};

static bool json_flush(struct json_run *run, struct core_fault *error) {
    if (run->held) {
        // Plain ASCII, so the piece is valid UTF-8.
        if (!run->emit(run->context, (struct slice){(const char *)run->bytes, (uint32_t)run->held}, error))
            return false;
        run->held = 0;
    }
    return true;
}

// The state of one member name being read: its bytes so far, while they still fit in `max`.
struct json_name_scan {
    size_t max, len;
    bool fits;
    struct builder read;
};

static bool json_name_part(void *context, struct slice part, struct core_fault *error) {
    struct json_name_scan *scan = context;
    (void)error;
    scan->fits = scan->fits && part.length <= scan->max - scan->len;
    if (scan->fits) {
        put(&scan->read, part);
        scan->len += part.length;
    }
    return true;
}

// json.rs:20-31
struct core_http_json_json_u8_list core_http_json_json_u8_list_new(struct u8_list input, size_t token_limit) {
    return (struct core_http_json_json_u8_list){LIST_OF(struct u8_list_list, input), token_limit};
}

// json.rs:32-37
static void core_http_json_json_u8_list_count_byte(struct core_http_json_json_u8_list *self) {
    // Debug builds count the bytes read; this build does not.
    (void)self;
}

// json.rs:38-42
bool core_http_json_json_u8_list_next(struct core_http_json_json_u8_list *self, uint8_t *out,
                                      struct core_fault *error) {
    struct u8_list *chunk = json_front(self);
    if (!chunk)
        return json_bad(error);
    *out = chunk->at[0];
    json_drop_byte(chunk);
    core_http_json_json_u8_list_count_byte(self);
    return true;
}

// json.rs:43-45
struct u8_option core_http_json_json_u8_list_peek(struct core_http_json_json_u8_list *self) {
    struct u8_list *chunk = json_front(self);
    return chunk ? (struct u8_option){true, chunk->at[0]} : (struct u8_option){};
}

// json.rs:46-51
void core_http_json_json_u8_list_space(struct core_http_json_json_u8_list *self) {
    for (;;) {
        struct u8_option p = core_http_json_json_u8_list_peek(self);
        if (!p.some || !(p.value == ' ' || p.value == '\r' || p.value == '\n' || p.value == '\t'))
            return;
        json_skip(self);
    }
}

// json.rs:52-55
bool core_http_json_json_u8_list_take(struct core_http_json_json_u8_list *self, uint8_t b) {
    core_http_json_json_u8_list_space(self);
    struct u8_option p = core_http_json_json_u8_list_peek(self);
    if (!p.some || p.value != b)
        return false;
    json_skip(self);
    return true;
}

// json.rs:56-58
bool core_http_json_json_u8_list_expect(struct core_http_json_json_u8_list *self, uint8_t b,
                                        struct core_fault *error) {
    if (core_http_json_json_u8_list_take(self, b))
        return true;
    return json_bad(error);
}

// json.rs:59-62
bool core_http_json_json_u8_list_literal(struct core_http_json_json_u8_list *self, struct u8_list tail,
                                         struct core_fault *error) {
    for (uint32_t i = 0; i < tail.count; i++) {
        uint8_t got;
        TRY(core_http_json_json_u8_list_next(self, &got, error));
        if (got != tail.at[i])
            return json_bad(error);
    }
    return true;
}

// json.rs:63-66
static bool core_http_json_json_u8_list_token_byte(struct core_http_json_json_u8_list *self, size_t *left,
                                                   uint8_t *out, struct core_fault *error) {
    if (!*left) {
        *error = (struct core_fault){.kind = CORE_FAULT_BUDGET_EXCEEDED};
        return false;
    }
    *left -= 1;
    return core_http_json_json_u8_list_next(self, out, error);
}

// json.rs:67-73
bool core_http_json_json_u8_list_hex(struct core_http_json_json_u8_list *self, size_t *left, uint16_t *out,
                                     struct core_fault *error) {
    uint16_t n = 0;
    for (int i = 0; i < 4; i++) {
        uint8_t b;
        TRY(core_http_json_json_u8_list_token_byte(self, left, &b, error));
        int digit = json_hex_value(b);
        if (digit < 0)
            return json_bad(error);
        n = (uint16_t)(n * 16 + digit);
    }
    *out = n;
    return true;
}

// json.rs:74-89
static bool core_http_json_json_u8_list_unicode_escape(struct core_http_json_json_u8_list *self, size_t *left,
                                                       uint32_t *out, struct core_fault *error) {
    uint16_t high;
    TRY(core_http_json_json_u8_list_hex(self, left, &high, error));
    uint32_t cp = high;
    if (high >= 0xd800 && high < 0xdc00) {
        uint8_t slash, u;
        TRY(core_http_json_json_u8_list_token_byte(self, left, &slash, error));
        if (slash != '\\')
            return json_bad(error);
        TRY(core_http_json_json_u8_list_token_byte(self, left, &u, error));
        if (u != 'u')
            return json_bad(error);
        uint16_t low;
        TRY(core_http_json_json_u8_list_hex(self, left, &low, error));
        if (low < 0xdc00 || low >= 0xe000)
            return json_bad(error);
        cp = 0x10000 + ((uint32_t)(high - 0xd800) << 10) + (uint32_t)(low - 0xdc00);
    }
    // A lone surrogate and anything past U+10FFFF are no char.
    if ((cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff)
        return json_bad(error);
    *out = cp;
    return true;
}

// json.rs:94-158
bool core_http_json_json_u8_list_string(struct core_http_json_json_u8_list *self,
                                        bool (*emit)(void *context, struct slice, struct core_fault *error),
                                        void *context, struct core_fault *error) {
    TRY(core_http_json_json_u8_list_expect(self, '"', error));
    size_t left = self->token_limit - 1;
    struct json_run run = {.emit = emit, .context = context};
    for (;;) {
        uint8_t first;
        struct core_fault fault;
        if (!core_http_json_json_u8_list_token_byte(self, &left, &first, &fault)) {
            TRY(json_flush(&run, error));
            *error = fault;
            return false;
        }
        if (first >= 32 && first <= 127 && first != '"' && first != '\\') {
            run.bytes[run.held++] = first;
            if (run.held == sizeof run.bytes)
                TRY(json_flush(&run, error));
            continue;
        }
        TRY(json_flush(&run, error));
        if (first == '"') {
            return true;
        } else if (first == '\\') {
            uint8_t kind;
            uint32_t ch = 0;
            TRY(core_http_json_json_u8_list_token_byte(self, &left, &kind, error));
            switch (kind) {
            case '"':
            case '/':
            case '\\':
                ch = kind;
                break;
            case 'n':
                ch = '\n';
                break;
            case 't':
                ch = '\t';
                break;
            case 'r':
                ch = '\r';
                break;
            case 'b':
                ch = 0x08;
                break;
            case 'f':
                ch = 0x0c;
                break;
            case 'u':
                TRY(core_http_json_json_u8_list_unicode_escape(self, &left, &ch, error));
                break;
            default:
                return json_bad(error);
            }
            struct builder piece = {};
            put_code_point(&piece, ch);
            TRY(emit(context, built(&piece), error));
        } else if (first < 32) {
            return json_bad(error);
        } else {
            uint32_t width;
            if (first >= 0xc2 && first <= 0xdf)
                width = 2;
            else if (first >= 0xe0 && first <= 0xef)
                width = 3;
            else if (first >= 0xf0 && first <= 0xf4)
                width = 4;
            else
                return json_bad(error);
            uint8_t bytes[4] = {first};
            for (uint32_t i = 1; i < width; i++)
                TRY(core_http_json_json_u8_list_token_byte(self, &left, &bytes[i], error));
            struct slice piece = {(const char *)bytes, width};
            if (!text_is_utf8(piece))
                return json_bad(error);
            TRY(emit(context, piece, error));
        }
    }
}

// json.rs:160-189
bool core_http_json_json_u8_list_name(struct core_http_json_json_u8_list *self, struct slice_list names,
                                      size_t max, struct size_option *out, struct core_fault *error) {
    struct json_name_scan scan = {.max = max, .fits = true};
    TRY(core_http_json_json_u8_list_string(self, json_name_part, &scan, error));
    *out = (struct size_option){};
    if (!scan.fits)
        return true;
    struct slice read = built(&scan.read);
    for (uint32_t i = 0; i < names.count; i++) {
        if (slice_equal(names.at[i], read)) {
            *out = (struct size_option){true, i};
            break;
        }
    }
    return true;
}
