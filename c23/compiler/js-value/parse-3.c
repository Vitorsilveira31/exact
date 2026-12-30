// js/value/src/parse.rs
#include "js-value.h"

static bool parse_parser_hex4(struct parse_parser *self, uint16_t *out, struct js_value_parse_error *error);
static bool parse_parser_unicode_escape(struct parse_parser *self, uint32_t *out,
                                        struct js_value_parse_error *error);
static bool parse_members_next_key_quote(struct parse_members *self, bool *out,
                                         struct js_value_parse_error *error);

// The value of each hex digit, 0xFF for any other byte.
static const uint8_t HEX_LUT_1[256] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};
static const struct u8_list HEX_LUT = {(void *)HEX_LUT_1, 256, 256};

// Order of members by key, for sorting a small object.
static int parse_member_order(const void *a, const void *b) {
    const struct slice_js_value_json_json_pair *x = a, *y = b;
    return slice_order(&x->first, &y->first);
}

// parse.rs:785-800
bool parse_parser_escape(struct parse_parser *self, uint32_t *out, struct js_value_parse_error *error) {
    struct u8_option next = parse_parser_next(self);
    if (!next.some) {
        *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_STRING);
        return false;
    }
    switch (next.value) {
    case 'u':
        return parse_parser_unicode_escape(self, out, error);
    case 'b':
        *out = 0x08;
        break;
    case 'f':
        *out = 0x0C;
        break;
    case 'n':
        *out = '\n';
        break;
    case 'r':
        *out = '\r';
        break;
    case 't':
        *out = '\t';
        break;
    case '"':
    case '\\':
    case '/':
        *out = next.value;
        break;
    default:
        *error = parse_parser_error(self, CODE_INVALID_ESCAPE);
        return false;
    }
    return true;
}

// parse.rs:802-816
static bool parse_parser_hex4(struct parse_parser *self, uint16_t *out, struct js_value_parse_error *error) {
    if (self->at + 4 > self->bytes.count) {
        self->at = self->bytes.count;
        *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_STRING);
        return false;
    }
    const uint8_t *four = self->bytes.at + self->at;
    self->at += 4;
    uint8_t d0 = HEX_LUT.at[four[0]];
    uint8_t d1 = HEX_LUT.at[four[1]];
    uint8_t d2 = HEX_LUT.at[four[2]];
    uint8_t d3 = HEX_LUT.at[four[3]];
    if ((d0 | d1 | d2 | d3) & 0x80) {
        *error = parse_parser_error(self, CODE_INVALID_ESCAPE);
        return false;
    }
    *out = (uint16_t)((d0 << 12) | (d1 << 8) | (d2 << 4) | d3);
    return true;
}

// parse.rs:818-844
static bool parse_parser_unicode_escape(struct parse_parser *self, uint32_t *out,
                                        struct js_value_parse_error *error) {
    uint16_t n;
    if (!parse_parser_hex4(self, &n, error))
        return false;
    if (n >= 0xDC00 && n <= 0xDFFF) {
        *error = parse_parser_error(self, CODE_LONE_LEADING_SURROGATE_IN_HEX_ESCAPE);
        return false;
    }
    if (n < 0xD800 || n > 0xDBFF) {
        *out = n;
        return true;
    }
    // A leading surrogate must be followed by `\u` and a trailing surrogate.
    const uint8_t expected[] = {'\\', 'u'};
    for (size_t i = 0; i < 2; i++) {
        struct u8_option byte = parse_parser_peek(self);
        if (!byte.some) {
            *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_STRING);
            return false;
        }
        self->at += 1;
        if (byte.value != expected[i]) {
            *error = parse_parser_error(self, CODE_UNEXPECTED_END_OF_HEX_ESCAPE);
            return false;
        }
    }
    uint16_t low;
    if (!parse_parser_hex4(self, &low, error))
        return false;
    if (low < 0xDC00 || low > 0xDFFF) {
        *error = parse_parser_error(self, CODE_LONE_LEADING_SURROGATE_IN_HEX_ESCAPE);
        return false;
    }
    *out = 0x10000 + (((uint32_t)(n - 0xD800) << 10) | (uint32_t)(low - 0xDC00));
    return true;
}

// parse.rs:870-872
size_t parse_items_value_scratch_len(const struct parse_items *self) {
    return self->parser->value_scratch.count;
}

// parse.rs:875-877
void parse_items_push_value(struct parse_items *self, struct plan_value value) {
    PUSH(&self->parser->value_scratch, value);
}

// parse.rs:880-882
void parse_items_truncate_values(struct parse_items *self, size_t base) {
    if (base < self->parser->value_scratch.count)
        self->parser->value_scratch.count = base;
}

// parse.rs:885-887
struct plan_value_list parse_items_finish_value_array(struct parse_items *self, size_t base) {
    return parse_take_tail_plan_value(&self->parser->value_scratch, base);
}

// parse.rs:890-896
struct plan_value_list parse_items_finish_value_items(struct parse_items *self, size_t base) {
    return parse_take_tail_plan_value(&self->parser->value_scratch, base);
}

// parse.rs:899-905
bool parse_items_skip_next(struct parse_items *self, struct f64_option (*read_float)(struct slice), bool *out,
                           struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = false;
        return true;
    }
    if (!parse_parser_skip_value(self->parser, read_float, error))
        return false;
    *out = true;
    return true;
}

// parse.rs:908-914
bool parse_items_skip_remaining(struct parse_items *self, struct f64_option (*read_float)(struct slice),
                                struct js_value_parse_error *error) {
    for (;;) {
        bool more;
        if (!parse_items_skip_next(self, read_float, &more, error))
            return false;
        if (!more)
            return true;
    }
}

// parse.rs:917-922
bool parse_items_next_gql_first_error(struct parse_items *self, struct gql_first_error visit,
                                      struct slice_slice_pair_option *out,
                                      struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = (struct slice_slice_pair_option){};
        return true;
    }
    struct slice_slice_pair value;
    if (!parse_parser_value_gql_first_error(self->parser, visit, &value, error))
        return false;
    *out = (struct slice_slice_pair_option){true, value};
    return true;
}

// parse.rs:917-922
bool parse_items_next_js_value_decode_node(struct parse_items *self, struct js_value_decode_node visit,
                                           struct plan_value_slice_result_option *out,
                                           struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = (struct plan_value_slice_result_option){};
        return true;
    }
    struct plan_value_slice_result value;
    if (!parse_parser_value_js_value_decode_node(self->parser, visit, &value, error))
        return false;
    *out = (struct plan_value_slice_result_option){true, value};
    return true;
}

// parse.rs:917-922
bool parse_items_next_parse_tree(struct parse_items *self, struct parse_tree visit,
                                 struct js_value_json_json_option *out, struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = (struct js_value_json_json_option){};
        return true;
    }
    struct js_value_json_json value;
    if (!parse_parser_value_parse_tree(self->parser, visit, &value, error))
        return false;
    *out = (struct js_value_json_json_option){true, value};
    return true;
}

// parse.rs:917-922
bool parse_items_next_plan_project(struct parse_items *self, struct plan_project visit,
                                   struct plan_value_slice_result_option *out,
                                   struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = (struct plan_value_slice_result_option){};
        return true;
    }
    struct plan_value_slice_result value;
    if (!parse_parser_value_plan_project(self->parser, visit, &value, error))
        return false;
    *out = (struct plan_value_slice_result_option){true, value};
    return true;
}

// parse.rs:917-922
bool parse_items_next_pointer_step(struct parse_items *self, struct pointer_step visit,
                                   struct plan_value_slice_result_option_option *out,
                                   struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    if (!more) {
        *out = (struct plan_value_slice_result_option_option){};
        return true;
    }
    struct plan_value_slice_result_option value;
    if (!parse_parser_value_pointer_step(self->parser, visit, &value, error))
        return false;
    *out = (struct plan_value_slice_result_option_option){true, value};
    return true;
}

// parse.rs:927-929
bool parse_items_next_start(struct parse_items *self, struct size_option *out,
                            struct js_value_parse_error *error) {
    bool more;
    if (!parse_items_separator(self, &more, error))
        return false;
    *out = more ? (struct size_option){true, self->parser->at} : (struct size_option){};
    return true;
}

// parse.rs:932-934
struct u8_list parse_items_rest(const struct parse_items *self, size_t start) {
    return SUBLIST(self->parser->bytes, start, self->parser->bytes.count);
}

// parse.rs:937-939
size_t parse_items_at(const struct parse_items *self) {
    return self->parser->at;
}

// parse.rs:942-944
void parse_items_skip_to(struct parse_items *self, size_t end) {
    self->parser->at = end;
}

// parse.rs:947-950
bool parse_items_visit_at(struct parse_items *self, size_t start, struct js_value_decode_node visit,
                          struct plan_value_slice_result *out, struct js_value_parse_error *error) {
    self->parser->at = start;
    return parse_parser_value_js_value_decode_node(self->parser, visit, out, error);
}

// parse.rs:953-974
bool parse_items_separator(struct parse_items *self, bool *out, struct js_value_parse_error *error) {
    struct parse_parser *parser = self->parser;
    struct u8_option peek = parse_parser_whitespace(parser);
    if (!peek.some) {
        *error = parse_parser_peek_error(parser, CODE_EOF_WHILE_PARSING_LIST);
        return false;
    }
    if (peek.value == ']') {
        *out = false;
        return true;
    }
    if (self->first) {
        self->first = false;
    } else if (peek.value == ',') {
        parser->at += 1;
        struct u8_option after = parse_parser_whitespace(parser);
        if (!after.some) {
            *error = parse_parser_peek_error(parser, CODE_EOF_WHILE_PARSING_VALUE);
            return false;
        }
        if (after.value == ']') {
            *error = parse_parser_peek_error(parser, CODE_TRAILING_COMMA);
            return false;
        }
    } else {
        *error = parse_parser_peek_error(parser, CODE_EXPECTED_LIST_COMMA_OR_END);
        return false;
    }
    *out = true;
    return true;
}

// parse.rs:979-981
size_t parse_members_value_scratch_len(const struct parse_members *self) {
    return self->parser->value_scratch.count;
}

// parse.rs:984-986
void parse_members_push_value(struct parse_members *self, struct plan_value value) {
    PUSH(&self->parser->value_scratch, value);
}

// parse.rs:989-991
void parse_members_truncate_values(struct parse_members *self, size_t base) {
    if (base < self->parser->value_scratch.count)
        self->parser->value_scratch.count = base;
}

// parse.rs:994-1000
struct plan_value_list parse_members_finish_value_items(struct parse_members *self, size_t base) {
    return parse_take_tail_plan_value(&self->parser->value_scratch, base);
}

// parse.rs:1003-1006
bool parse_members_skip_value(struct parse_members *self, struct f64_option (*read_float)(struct slice),
                              struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_skip_value(self->parser, read_float, error);
}

// parse.rs:1009-1018
bool parse_members_skip_remaining(struct parse_members *self, struct f64_option (*read_float)(struct slice),
                                  struct js_value_parse_error *error) {
    for (;;) {
        bool more;
        if (!parse_members_next_key_quote(self, &more, error))
            return false;
        if (!more)
            return true;
        if (!parse_parser_skip_string(self->parser, error))
            return false;
        if (!parse_members_skip_value(self, read_float, error))
            return false;
    }
}

// parse.rs:1021-1023
size_t parse_members_member_scratch_len(const struct parse_members *self) {
    return self->parser->member_scratch.count;
}

// parse.rs:1026-1028
void parse_members_push_member(struct parse_members *self, struct slice key,
                               struct js_value_json_json value) {
    PUSH(&self->parser->member_scratch, ((struct slice_js_value_json_json_pair){key, value}));
}

// parse.rs:1030-1056
struct object parse_members_finish_object(struct parse_members *self, size_t base) {
    struct slice_js_value_json_json_pair_list *scratch = &self->parser->member_scratch;
    size_t len = scratch->count - base;
    if (len == 0)
        return object_new();
    // Deduplicate small objects before allocating their final buffer.
    if (len > 1 && len <= 16) {
        struct slice_js_value_json_json_pair *slice = scratch->at + base;
        bool sorted = true;
        for (size_t i = 1; i < len && sorted; i++)
            sorted = slice_order(&slice[i - 1].first, &slice[i].first) < 0;
        if (!sorted) {
            sort(slice, (uint32_t)len, sizeof *slice, parse_member_order);
            // The last of equal keys keeps its place; the others move behind it and are dropped.
            size_t write = 0;
            for (size_t read = 1; read < len; read++) {
                if (slice_equal(slice[read].first, slice[write].first)) {
                    SWAP(&slice[read], &slice[write]);
                } else {
                    write++;
                    if (write != read)
                        SWAP(&slice[write], &slice[read]);
                }
            }
            scratch->count = base + write + 1;
        }
    }
    return object_of(parse_take_tail_slice_js_value_json_json_pair(scratch, base));
}

// parse.rs:1058-1068
bool parse_members_key_shared(struct parse_members *self, struct slice_option *out,
                              struct js_value_parse_error *error) {
    bool more;
    if (!parse_members_next_key_quote(self, &more, error))
        return false;
    if (!more) {
        *out = (struct slice_option){};
        return true;
    }
    if (self->parser->bytes.count >= 128) {
        struct slice key;
        if (!parse_parser_interned_key(self->parser, &key, error))
            return false;
        *out = (struct slice_option){true, key};
        return true;
    }
    struct slice_key_interner_mut_pair string;
    if (!parse_parser_string(self->parser, &string, error))
        return false;
    *out = (struct slice_option){true, slice_copy(string.first)};
    return true;
}

// parse.rs:1071-1076
bool parse_members_key(struct parse_members *self, struct slice_option *out,
                       struct js_value_parse_error *error) {
    bool more;
    if (!parse_members_next_key_quote(self, &more, error))
        return false;
    if (!more) {
        *out = (struct slice_option){};
        return true;
    }
    struct slice_key_interner_mut_pair string;
    if (!parse_parser_string(self->parser, &string, error))
        return false;
    *out = (struct slice_option){true, string.first};
    return true;
}

// parse.rs:1078-1104
static bool parse_members_next_key_quote(struct parse_members *self, bool *out,
                                         struct js_value_parse_error *error) {
    struct parse_parser *parser = self->parser;
    struct u8_option peek = parse_parser_whitespace(parser);
    if (!peek.some) {
        *error = parse_parser_peek_error(parser, CODE_EOF_WHILE_PARSING_OBJECT);
        return false;
    }
    if (peek.value == '}') {
        *out = false;
        return true;
    }
    if (self->first) {
        self->first = false;
        if (peek.value != '"') {
            *error = parse_parser_peek_error(parser, CODE_KEY_MUST_BE_A_STRING);
            return false;
        }
    } else if (peek.value == ',') {
        parser->at += 1;
        struct u8_option after = parse_parser_whitespace(parser);
        if (!after.some) {
            *error = parse_parser_peek_error(parser, CODE_EOF_WHILE_PARSING_VALUE);
            return false;
        }
        if (after.value == '}') {
            *error = parse_parser_peek_error(parser, CODE_TRAILING_COMMA);
            return false;
        }
        if (after.value != '"') {
            *error = parse_parser_peek_error(parser, CODE_KEY_MUST_BE_A_STRING);
            return false;
        }
    } else {
        *error = parse_parser_peek_error(parser, CODE_EXPECTED_OBJECT_COMMA_OR_END);
        return false;
    }
    parser->at += 1;
    *out = true;
    return true;
}

// parse.rs:1107-1110
bool parse_members_value_declared_text(struct parse_members *self, struct declared_text visit,
                                       struct slice_option *out, struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_declared_text(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_declared_text_true(struct parse_members *self, struct declared_text visit,
                                            struct slice_option *out, struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_declared_text_true(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_gql_errors(struct parse_members *self, struct gql_errors visit,
                                    struct slice_slice_pair_option *out, struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_gql_errors(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_js_value_decode_node(struct parse_members *self, struct js_value_decode_node visit,
                                              struct plan_value_slice_result *out,
                                              struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_js_value_decode_node(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_parse_tree(struct parse_members *self, struct parse_tree visit,
                                    struct js_value_json_json *out, struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_parse_tree(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_plan_project(struct parse_members *self, struct plan_project visit,
                                      struct plan_value_slice_result *out,
                                      struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_plan_project(self->parser, visit, out, error);
}

// parse.rs:1107-1110
bool parse_members_value_pointer_step(struct parse_members *self, struct pointer_step visit,
                                      struct plan_value_slice_result_option *out,
                                      struct js_value_parse_error *error) {
    if (!parse_members_colon(self, error))
        return false;
    return parse_parser_value_pointer_step(self->parser, visit, out, error);
}

// parse.rs:1112-1120
bool parse_members_colon(struct parse_members *self, struct js_value_parse_error *error) {
    struct parse_parser *parser = self->parser;
    struct u8_option peek = parse_parser_whitespace(parser);
    if (!peek.some) {
        *error = parse_parser_peek_error(parser, CODE_EOF_WHILE_PARSING_OBJECT);
        return false;
    }
    if (peek.value != ':') {
        *error = parse_parser_peek_error(parser, CODE_EXPECTED_COLON);
        return false;
    }
    parser->at += 1;
    return true;
}
