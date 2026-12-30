// js/value/src/parse.rs
#include "js-value.h"

// The bytes of a literal, as the parser's byte list.
static struct u8_list literal_bytes(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}

// The bytes as text, without a check.
static struct slice bytes_as_text(struct u8_list bytes) {
    return (struct slice){(const char *)bytes.at, bytes.count};
}

// parse.rs:46-71
struct slice code_text(enum code self) {
    switch (self) {
    case CODE_EOF_WHILE_PARSING_LIST:
        return TEXT("EOF while parsing a list");
    case CODE_EOF_WHILE_PARSING_OBJECT:
        return TEXT("EOF while parsing an object");
    case CODE_EOF_WHILE_PARSING_STRING:
        return TEXT("EOF while parsing a string");
    case CODE_EOF_WHILE_PARSING_VALUE:
        return TEXT("EOF while parsing a value");
    case CODE_EXPECTED_COLON:
        return TEXT("expected `:`");
    case CODE_EXPECTED_LIST_COMMA_OR_END:
        return TEXT("expected `,` or `]`");
    case CODE_EXPECTED_OBJECT_COMMA_OR_END:
        return TEXT("expected `,` or `}`");
    case CODE_EXPECTED_SOME_IDENT:
        return TEXT("expected ident");
    case CODE_EXPECTED_SOME_VALUE:
        return TEXT("expected value");
    case CODE_INVALID_ESCAPE:
        return TEXT("invalid escape");
    case CODE_INVALID_NUMBER:
        return TEXT("invalid number");
    case CODE_NUMBER_OUT_OF_RANGE:
        return TEXT("number out of range");
    case CODE_INVALID_UNICODE_CODE_POINT:
        return TEXT("invalid unicode code point");
    case CODE_CONTROL_CHARACTER_WHILE_PARSING_STRING:
        return TEXT("control character (\\u0000-\\u001F) found while parsing a string");
    case CODE_KEY_MUST_BE_A_STRING:
        return TEXT("key must be a string");
    case CODE_LONE_LEADING_SURROGATE_IN_HEX_ESCAPE:
        return TEXT("lone leading surrogate in hex escape");
    case CODE_TRAILING_COMMA:
        return TEXT("trailing comma");
    case CODE_TRAILING_CHARACTERS:
        return TEXT("trailing characters");
    case CODE_UNEXPECTED_END_OF_HEX_ESCAPE:
        return TEXT("unexpected end of hex escape");
    case CODE_RECURSION_LIMIT_EXCEEDED:
        return TEXT("recursion limit exceeded");
    }
    UNREACHABLE("code_text: unknown code");
}

// parse.rs:75-83
void js_value_parse_error_put(struct builder *b, const struct js_value_parse_error *self) {
    put_format(b, "{} at line {} column {}", code_text(self->code), self->line, self->column);
}

// The first token of a value: a scalar read whole, or the opening of a container.
enum parse_head_kind : uint8_t {
    PARSE_HEAD_NULL,
    PARSE_HEAD_BOOL,
    PARSE_HEAD_NUMBER,
    PARSE_HEAD_STRING,
    PARSE_HEAD_ARRAY,
    PARSE_HEAD_OBJECT,
};
struct parse_head {
    enum parse_head_kind kind;
    bool bool_;
    struct json_number number;
    struct slice string;
};

// parse.rs:99 (the trait default, used by Tree and Node)
static struct f64_option value_default_read_float(struct slice text) {
    double n = 0;
    struct parse_float_error refusal;
    if (num_parse_f64(text, &n, &refusal))
        return (struct f64_option){true, n};
    return (struct f64_option){};
}

// parse.rs:340-400, the head of `value`: whitespace, then the token, with a container entered.
static bool parse_head_read(struct parse_parser *self, struct parse_head *head,
                            struct f64_option (*read_float)(struct slice),
                            struct js_value_parse_error *error) {
    struct u8_option peek = parse_parser_whitespace(self);
    if (!peek.some) {
        *error = parse_parser_peek_error(self, CODE_EOF_WHILE_PARSING_VALUE);
        return false;
    }
    uint8_t b = peek.value;
    switch (b) {
    case 'n':
        self->at += 1;
        head->kind = PARSE_HEAD_NULL;
        return parse_parser_ident(self, literal_bytes(TEXT("ull")), error);
    case 't':
        self->at += 1;
        head->kind = PARSE_HEAD_BOOL;
        head->bool_ = true;
        return parse_parser_ident(self, literal_bytes(TEXT("rue")), error);
    case 'f':
        self->at += 1;
        head->kind = PARSE_HEAD_BOOL;
        head->bool_ = false;
        return parse_parser_ident(self, literal_bytes(TEXT("alse")), error);
    case '-': {
        size_t start = self->at;
        self->at += 1;
        head->kind = PARSE_HEAD_NUMBER;
        return parse_parser_number(self, start, false, read_float, &head->number, error);
    }
    case '"': {
        self->at += 1;
        struct slice_key_interner_mut_pair text;
        if (!parse_parser_string(self, &text, error))
            return false;
        head->kind = PARSE_HEAD_STRING;
        head->string = text.first;
        return true;
    }
    case '[':
        if (!parse_parser_enter(self, error))
            return false;
        self->at += 1;
        head->kind = PARSE_HEAD_ARRAY;
        return true;
    case '{':
        if (!parse_parser_enter(self, error))
            return false;
        self->at += 1;
        head->kind = PARSE_HEAD_OBJECT;
        return true;
    default:
        if (b >= '0' && b <= '9') {
            size_t start = self->at;
            head->kind = PARSE_HEAD_NUMBER;
            return parse_parser_number(self, start, true, read_float, &head->number, error);
        }
        *error = parse_parser_peek_error(self, CODE_EXPECTED_SOME_VALUE);
        return false;
    }
}

// parse.rs:340-400, the `Result<Answer, Error>` of a visitor whose answer is a value or a refusal.
static struct plan_value_slice_result answer_of(bool ok, struct plan_value value, struct slice refusal) {
    if (ok)
        return (struct plan_value_slice_result){true, {.value = value}};
    return (struct plan_value_slice_result){false, {.error = refusal}};
}

// parse.rs:340-400 with `Text<FALLBACK>`: the instance of `value` for the declared text visitor.
static bool parse_value_declared_text(struct parse_parser *self, struct declared_text visit, bool fallback,
                                      struct slice_option *out, struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, DECLARED_TEXT_READ_FLOAT, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL:
        *out = declared_text_null(fallback, visit);
        return true;
    case PARSE_HEAD_BOOL:
        *out = declared_text_bool(fallback, visit, head.bool_);
        return true;
    case PARSE_HEAD_NUMBER:
        *out = declared_text_number(fallback, visit, head.number);
        return true;
    case PARSE_HEAD_STRING:
        *out = declared_text_string(fallback, visit, head.string);
        return true;
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = declared_text_array(fallback, visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = declared_text_object(fallback, visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_value_declared_text: unknown head");
}

// parse.rs:115-117
struct js_value_json_json parse_tree_null(struct parse_tree self) {
    (void)self;
    return (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_NULL};
}

// parse.rs:118-120
struct js_value_json_json parse_tree_bool(struct parse_tree self, bool value) {
    (void)self;
    return (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_BOOL, .bool_ = value};
}

// parse.rs:121-123
struct js_value_json_json parse_tree_number(struct parse_tree self, struct json_number value) {
    (void)self;
    return (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_NUMBER, .number = value};
}

// parse.rs:124-126
struct js_value_json_json parse_tree_string(struct parse_tree self, struct slice value) {
    (void)self;
    return (struct js_value_json_json){.kind = JS_VALUE_JSON_JSON_STRING, .string = slice_copy(value)};
}

// parse.rs:127-133
bool parse_tree_array(struct parse_tree self, struct parse_items *items, struct js_value_json_json *out,
                      struct js_value_parse_error *error) {
    size_t base = items->parser->json_scratch.count;
    for (;;) {
        struct js_value_json_json_option item;
        if (!parse_items_next_parse_tree(items, self, &item, error))
            return false;
        if (!item.some)
            break;
        PUSH(&items->parser->json_scratch, item.value);
    }
    *out = (struct js_value_json_json){
        .kind = JS_VALUE_JSON_JSON_ARRAY,
        .array = parse_take_tail_js_value_json_json(&items->parser->json_scratch, base),
    };
    return true;
}

// parse.rs:134-141
bool parse_tree_object(struct parse_tree self, struct parse_members *members, struct js_value_json_json *out,
                       struct js_value_parse_error *error) {
    size_t base = parse_members_member_scratch_len(members);
    for (;;) {
        struct slice_option key;
        if (!parse_members_key_shared(members, &key, error))
            return false;
        if (!key.some)
            break;
        struct js_value_json_json value;
        if (!parse_members_value_parse_tree(members, self, &value, error))
            return false;
        parse_members_push_member(members, key.value, value);
    }
    *out = (struct js_value_json_json){
        .kind = JS_VALUE_JSON_JSON_OBJECT,
        .object = parse_members_finish_object(members, base),
    };
    return true;
}

// parse.rs:146-156
struct js_value_json_json_list parse_take_tail_js_value_json_json(struct js_value_json_json_list *scratch,
                                                                  size_t base) {
    if (base == scratch->count)
        return (struct js_value_json_json_list){};
    if (base == 0 && scratch->count >= 64)
        return TAKE(scratch);
    struct js_value_json_json_list out = COPY(SUBLIST(*scratch, base, scratch->count));
    scratch->count = base;
    return out;
}

// parse.rs:146-156
struct plan_value_list parse_take_tail_plan_value(struct plan_value_list *scratch, size_t base) {
    if (base == scratch->count)
        return (struct plan_value_list){};
    if (base == 0 && scratch->count >= 64)
        return TAKE(scratch);
    struct plan_value_list out = COPY(SUBLIST(*scratch, base, scratch->count));
    scratch->count = base;
    return out;
}

// parse.rs:146-156
struct slice_js_value_json_json_pair_list parse_take_tail_slice_js_value_json_json_pair(
    struct slice_js_value_json_json_pair_list *scratch, size_t base) {
    if (base == scratch->count)
        return (struct slice_js_value_json_json_pair_list){};
    if (base == 0 && scratch->count >= 64)
        return TAKE(scratch);
    struct slice_js_value_json_json_pair_list out = COPY(SUBLIST(*scratch, base, scratch->count));
    scratch->count = base;
    return out;
}

// parse.rs:167-185
bool key_interner_probe(const struct key_interner *self, struct u8_list bytes, uint64_t h, struct slice *out,
                        size_t *error) {
    size_t base = h & KEY_INTERNER_MASK;
    bool found_empty = false;
    size_t empty = base;
    for (size_t step = 0; step < 4; step++) {
        size_t idx = (base + step) & KEY_INTERNER_MASK;
        const struct u64_slice_option_pair *slot = &self->slots.at[idx];
        if (!slot->second.some) {
            found_empty = true;
            empty = idx;
            break;
        }
        if (slot->first == h && slice_equal(slot->second.value, bytes_as_text(bytes))) {
            *out = slot->second.value;
            return true;
        }
    }
    *error = found_empty ? empty : base;
    return false;
}

// parse.rs:188-192
struct slice key_interner_insert_at(struct key_interner *self, size_t idx, uint64_t h, struct slice key) {
    struct slice arc = slice_copy(key);
    self->slots.at[idx] = (struct u64_slice_option_pair){h, {true, arc}};
    return arc;
}

// parse.rs:197-205
bool key_interner_lookup_raw(struct key_interner *self, struct u8_list bytes, struct slice *out,
                             struct u64_size_pair *error) {
    if (!self->slots.count) {
        for (size_t i = 0; i < KEY_INTERNER_MASK + 1; i++)
            PUSH(&self->slots, ((struct u64_slice_option_pair){}));
        uint64_t h = parse_hash_key(bytes);
        *error = (struct u64_size_pair){h, h & KEY_INTERNER_MASK};
        return false;
    }
    uint64_t h = parse_hash_key(bytes);
    size_t idx = 0;
    if (key_interner_probe(self, bytes, h, out, &idx))
        return true;
    *error = (struct u64_size_pair){h, idx};
    return false;
}

// parse.rs:209-230
uint64_t parse_hash_key(struct u8_list bytes) {
    const uint64_t mul = 0x517cc1b727220a95;
    uint64_t h = (uint64_t)bytes.count * 0x9e3779b97f4a7c15;
    size_t i = 0;
    while (i + 8 <= bytes.count) {
        uint64_t w;
        memcpy(&w, bytes.at + i, 8);
        h = (h ^ w) * mul;
        i += 8;
    }
    if (i + 4 <= bytes.count) {
        uint32_t w;
        memcpy(&w, bytes.at + i, 4);
        h = (h ^ (uint64_t)w) * mul;
        i += 4;
    }
    if (i < bytes.count) {
        uint64_t tail = 0;
        for (uint32_t shift = 0; i < bytes.count; i++, shift++)
            tail |= (uint64_t)bytes.at[i] << (shift * 8);
        h = (h ^ tail) * mul;
    }
    return h ^ (h >> 32) ^ (h >> 16);
}

// parse.rs:257-268
struct parse_parser parse_parser_new(struct u8_list bytes) {
    return (struct parse_parser){.bytes = bytes, .at = 0, .depth = 128};
}

// parse.rs:271-285
struct js_value_parse_error parse_parser_error_at(const struct parse_parser *self, size_t at,
                                                  enum code code) {
    size_t line = 1, line_start = 0;
    for (size_t i = 0; i < at; i++) {
        if (self->bytes.at[i] == '\n') {
            line += 1;
            line_start = i + 1;
        }
    }
    return (struct js_value_parse_error){code, line, at - line_start};
}

// parse.rs:288-290
struct js_value_parse_error parse_parser_error(const struct parse_parser *self, enum code code) {
    return parse_parser_error_at(self, self->at, code);
}

// parse.rs:293-295
struct js_value_parse_error parse_parser_peek_error(const struct parse_parser *self, enum code code) {
    size_t at = self->at + 1;
    if (at > self->bytes.count)
        at = self->bytes.count;
    return parse_parser_error_at(self, at, code);
}

// parse.rs:298-300
struct u8_option parse_parser_peek(const struct parse_parser *self) {
    if (self->at < self->bytes.count)
        return (struct u8_option){true, self->bytes.at[self->at]};
    return (struct u8_option){};
}

// parse.rs:303-307
struct u8_option parse_parser_next(struct parse_parser *self) {
    struct u8_option byte = parse_parser_peek(self);
    if (byte.some)
        self->at += 1;
    return byte;
}

// parse.rs:311-330
struct u8_option parse_parser_whitespace(struct parse_parser *self) {
    size_t at = self->at;
    if (at < self->bytes.count) {
        uint8_t b = self->bytes.at[at];
        if (b > ' ')
            return (struct u8_option){true, b};
    }
    while (at < self->bytes.count) {
        uint8_t b = self->bytes.at[at];
        if (b > ' ' || !(b == ' ' || b == '\n' || b == '\t' || b == '\r')) {
            self->at = at;
            return (struct u8_option){true, b};
        }
        at += 1;
    }
    self->at = at;
    return (struct u8_option){};
}

// parse.rs:333-338
bool parse_parser_end(struct parse_parser *self, struct js_value_parse_error *error) {
    if (parse_parser_whitespace(self).some) {
        *error = parse_parser_peek_error(self, CODE_TRAILING_CHARACTERS);
        return false;
    }
    return true;
}

// parse.rs:340-400
bool parse_parser_value_declared_text(struct parse_parser *self, struct declared_text visit,
                                      struct slice_option *out, struct js_value_parse_error *error) {
    return parse_value_declared_text(self, visit, false, out, error);
}

// parse.rs:340-400
bool parse_parser_value_declared_text_true(struct parse_parser *self, struct declared_text visit,
                                           struct slice_option *out, struct js_value_parse_error *error) {
    return parse_value_declared_text(self, visit, true, out, error);
}

// parse.rs:340-400
bool parse_parser_value_gql_errors(struct parse_parser *self, struct gql_errors visit,
                                   struct slice_slice_pair_option *out, struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, GQL_ERRORS_READ_FLOAT, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL:
        *out = gql_errors_null(visit);
        return true;
    case PARSE_HEAD_BOOL:
        *out = gql_errors_bool(visit, head.bool_);
        return true;
    case PARSE_HEAD_NUMBER:
        *out = gql_errors_number(visit, head.number);
        return true;
    case PARSE_HEAD_STRING:
        *out = gql_errors_string(visit, head.string);
        return true;
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = gql_errors_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = gql_errors_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_gql_errors: unknown head");
}

// parse.rs:340-400
bool parse_parser_value_gql_first_error(struct parse_parser *self, struct gql_first_error visit,
                                        struct slice_slice_pair *out, struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, GQL_FIRST_ERROR_READ_FLOAT, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL:
        *out = gql_first_error_null(visit);
        return true;
    case PARSE_HEAD_BOOL:
        *out = gql_first_error_bool(visit, head.bool_);
        return true;
    case PARSE_HEAD_NUMBER:
        *out = gql_first_error_number(visit, head.number);
        return true;
    case PARSE_HEAD_STRING:
        *out = gql_first_error_string(visit, head.string);
        return true;
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = gql_first_error_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = gql_first_error_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_gql_first_error: unknown head");
}

// parse.rs:340-400
bool parse_parser_value_js_value_decode_node(struct parse_parser *self, struct js_value_decode_node visit,
                                             struct plan_value_slice_result *out,
                                             struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, value_default_read_float, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = js_value_decode_node_null(visit, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_BOOL: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = js_value_decode_node_bool(visit, head.bool_, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_NUMBER: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = js_value_decode_node_number(visit, head.number, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_STRING: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = js_value_decode_node_string(visit, head.string, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = js_value_decode_node_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = js_value_decode_node_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_js_value_decode_node: unknown head");
}

// parse.rs:340-400
bool parse_parser_value_parse_tree(struct parse_parser *self, struct parse_tree visit,
                                   struct js_value_json_json *out, struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, value_default_read_float, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL:
        *out = parse_tree_null(visit);
        return true;
    case PARSE_HEAD_BOOL:
        *out = parse_tree_bool(visit, head.bool_);
        return true;
    case PARSE_HEAD_NUMBER:
        *out = parse_tree_number(visit, head.number);
        return true;
    case PARSE_HEAD_STRING:
        *out = parse_tree_string(visit, head.string);
        return true;
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = parse_tree_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = parse_tree_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_parse_tree: unknown head");
}

// parse.rs:340-400
bool parse_parser_value_plan_project(struct parse_parser *self, struct plan_project visit,
                                     struct plan_value_slice_result *out,
                                     struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, PLAN_PROJECT_READ_FLOAT, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = plan_project_null(visit, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_BOOL: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = plan_project_bool(visit, head.bool_, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_NUMBER: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = plan_project_number(visit, head.number, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_STRING: {
        struct plan_value value = {};
        struct slice refusal = {};
        bool ok = plan_project_string(visit, head.string, &value, &refusal);
        *out = answer_of(ok, value, refusal);
        return true;
    }
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = plan_project_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = plan_project_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_plan_project: unknown head");
}

// parse.rs:340-400
bool parse_parser_value_pointer_step(struct parse_parser *self, struct pointer_step visit,
                                     struct plan_value_slice_result_option *out,
                                     struct js_value_parse_error *error) {
    struct parse_head head;
    if (!parse_head_read(self, &head, POINTER_STEP_READ_FLOAT, error))
        return false;
    switch (head.kind) {
    case PARSE_HEAD_NULL:
        *out = pointer_step_null(visit);
        return true;
    case PARSE_HEAD_BOOL:
        *out = pointer_step_bool(visit, head.bool_);
        return true;
    case PARSE_HEAD_NUMBER:
        *out = pointer_step_number(visit, head.number);
        return true;
    case PARSE_HEAD_STRING:
        *out = pointer_step_string(visit, head.string);
        return true;
    case PARSE_HEAD_ARRAY: {
        struct parse_items items = {.parser = self, .first = true};
        bool ok = pointer_step_array(visit, &items, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case PARSE_HEAD_OBJECT: {
        struct parse_members members = {.parser = self, .first = true};
        bool ok = pointer_step_object(visit, &members, out, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    }
    UNREACHABLE("parse_parser_value_pointer_step: unknown head");
}

// parse.rs:403-409
bool parse_parser_enter(struct parse_parser *self, struct js_value_parse_error *error) {
    self->depth -= 1;
    if (self->depth == 0) {
        *error = parse_parser_peek_error(self, CODE_RECURSION_LIMIT_EXCEEDED);
        return false;
    }
    return true;
}

// parse.rs:412-468
bool parse_parser_skip_value(struct parse_parser *self, struct f64_option (*read_float)(struct slice),
                             struct js_value_parse_error *error) {
    struct u8_option peek = parse_parser_whitespace(self);
    if (!peek.some) {
        *error = parse_parser_peek_error(self, CODE_EOF_WHILE_PARSING_VALUE);
        return false;
    }
    uint8_t b = peek.value;
    switch (b) {
    case 'n':
        self->at += 1;
        return parse_parser_ident(self, literal_bytes(TEXT("ull")), error);
    case 't':
        self->at += 1;
        return parse_parser_ident(self, literal_bytes(TEXT("rue")), error);
    case 'f':
        self->at += 1;
        return parse_parser_ident(self, literal_bytes(TEXT("alse")), error);
    case '-': {
        size_t start = self->at;
        self->at += 1;
        struct json_number number;
        return parse_parser_number(self, start, false, read_float, &number, error);
    }
    case '"':
        self->at += 1;
        return parse_parser_skip_string(self, error);
    case '[': {
        if (!parse_parser_enter(self, error))
            return false;
        self->at += 1;
        struct parse_items items = {.parser = self, .first = true};
        bool ok = parse_items_skip_remaining(&items, read_float, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_array(self, error);
    }
    case '{': {
        if (!parse_parser_enter(self, error))
            return false;
        self->at += 1;
        struct parse_members members = {.parser = self, .first = true};
        bool ok = parse_members_skip_remaining(&members, read_float, error);
        self->depth += 1;
        if (!ok)
            return false;
        return parse_parser_end_object(self, error);
    }
    default:
        if (b >= '0' && b <= '9') {
            size_t start = self->at;
            struct json_number number;
            return parse_parser_number(self, start, true, read_float, &number, error);
        }
        *error = parse_parser_peek_error(self, CODE_EXPECTED_SOME_VALUE);
        return false;
    }
}
