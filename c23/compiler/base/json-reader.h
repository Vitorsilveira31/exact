// The reader of JSON text that json.c and the typed reader share. A function leaves the reader after what it
// read, or writes the refusal, with its line and column, to `*r->error`.
#ifndef COMPILER_JSON_READER_H
#define COMPILER_JSON_READER_H
#include "common.h"

struct json_reader {
    struct slice text;
    uint32_t at;
    uint32_t depth; // how many more levels may open
    bool bytes;     // the text may not be UTF-8, so each string is checked
    bool plain;     // the string read last has no escapes
    struct slice *error;
};
#define JSON_DEPTH 128

static inline int json_peek(const struct json_reader *r) {
    return r->at < r->text.length ? (unsigned char)r->text.at[r->at] : -1;
}
static inline int json_skip(struct json_reader *r) {
    for (int c; (c = json_peek(r)) == ' ' || c == '\n' || c == '\t' || c == '\r';)
        r->at++;
    return json_peek(r);
}

// These are always false. The first is about the byte just read, the second about the next one.
bool json_refuse(struct json_reader *r, const char *what);
bool json_refuse_next(struct json_reader *r, const char *what);
bool json_refuse_at(struct json_reader *r, struct slice what, uint32_t at);

bool json_read_word(struct json_reader *r, const char *rest);
bool json_read_hex(struct json_reader *r, uint32_t *unit);
bool json_read_string(struct json_reader *r, struct slice *out); // after the opening quote
bool json_read_value(struct json_reader *r, struct json *out);
// Moves past one value and checks only its form: a number may be out of range, an escape may be half of a
// pair, and nesting has no limit.
bool json_skip_value(struct json_reader *r);

// The writer's parts.
void json_put_string(struct builder *b, struct slice text);
void json_put_number(struct builder *b, double n, bool wide); // the shortest digits of a double, or of a float
#endif
