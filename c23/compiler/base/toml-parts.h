// What the parts of the TOML reader share: its tokens, its errors and the tree with source positions.
#ifndef TOML_PARTS_H
#define TOML_PARTS_H
#include "base.h"
#include "library.h"
#include "outside.h"

// ---- Errors -------------------------------------------------------------------------------------------------------

struct toml_expected {
    bool literal; // the message quotes a literal; a description is written as it is
    struct slice text;
};
// A list that was not given adds nothing to the message; an empty one says "expected nothing".
struct toml_expected_list {
    const struct toml_expected *at;
    uint32_t count;
    bool given;
};
struct toml_problem {
    struct slice description;
    struct toml_expected_list expected;
    bool has_span;
    uint32_t start, end;
};
// Only the first problem of a document is reported.
struct toml_problems {
    bool any;
    struct toml_problem first;
};
void toml_report(struct toml_problems *problems, struct toml_problem problem);
// The description followed by what was expected.
struct slice toml_problem_message(const struct toml_problem *problem);
// The text of an error about `start` to `end` of the document: its place, the quoted line with carets, the message.
struct slice toml_error_text(struct slice document, bool has_span, uint32_t start, uint32_t end, struct slice message);

// ---- Tokens ------------------------------------------------------------------------------------------------------

enum toml_token_kind : uint8_t {
    TOML_DOT,
    TOML_EQUALS,
    TOML_COMMA,
    TOML_LEFT_SQUARE,
    TOML_RIGHT_SQUARE,
    TOML_LEFT_CURLY,
    TOML_RIGHT_CURLY,
    TOML_WHITESPACE,
    TOML_COMMENT,
    TOML_NEWLINE,
    TOML_LITERAL_STRING,
    TOML_BASIC_STRING,
    TOML_ML_LITERAL_STRING,
    TOML_ML_BASIC_STRING,
    TOML_ATOM,
    TOML_EOF,
};
struct toml_token {
    enum toml_token_kind kind;
    uint32_t start, end; // bytes of the document
};
LIST(toml_token_list, struct toml_token);
// Always ends with a TOML_EOF token.
struct toml_token_list toml_lex(struct slice document);

enum toml_encoding : uint8_t { TOML_BARE, TOML_LITERAL, TOML_BASIC, TOML_ML_LITERAL, TOML_ML_BASIC };
// The text of a key or a value as it stands in the document, and where it starts there.
struct toml_raw {
    struct slice text;
    enum toml_encoding encoding;
    uint32_t start;
};
enum toml_scalar_kind : uint8_t { TOML_STRING, TOML_BOOLEAN, TOML_DATETIME, TOML_FLOAT, TOML_INTEGER };
struct toml_scalar {
    enum toml_scalar_kind kind;
    bool boolean;
    uint32_t radix;    // of an integer
    struct slice text; // a string's content; a number's or date's digits without underscores and radix prefix
};
struct toml_scalar toml_decode_scalar(struct toml_raw raw, struct toml_problems *problems);
struct slice toml_decode_key(struct toml_raw raw, struct toml_problems *problems);
void toml_check_comment(struct toml_raw raw, struct toml_problems *problems);
void toml_check_newline(struct toml_raw raw, struct toml_problems *problems);
void toml_check_whitespace(struct toml_raw raw, struct toml_problems *problems);

// ---- Events ------------------------------------------------------------------------------------------------------

enum toml_event_kind : uint8_t {
    TOML_STD_TABLE_OPEN,
    TOML_STD_TABLE_CLOSE,
    TOML_ARRAY_TABLE_OPEN,
    TOML_ARRAY_TABLE_CLOSE,
    TOML_INLINE_TABLE_OPEN,
    TOML_INLINE_TABLE_CLOSE,
    TOML_ARRAY_OPEN,
    TOML_ARRAY_CLOSE,
    TOML_SIMPLE_KEY,
    TOML_KEY_SEP,
    TOML_KEY_VAL_SEP,
    TOML_SCALAR,
    TOML_VALUE_SEP,
    TOML_WHITESPACE_EVENT,
    TOML_COMMENT_EVENT,
    TOML_NEWLINE_EVENT,
    TOML_ERROR_EVENT,
};
struct toml_event {
    enum toml_event_kind kind;
    enum toml_encoding encoding; // of a key or a scalar; a bare one has none in the crate
    uint32_t start, end;
};
LIST(toml_event_list, struct toml_event);
// What a document, or a text that is one value, consists of, with white space checked and at most 80 levels of nesting.
struct toml_event_list toml_document_events(struct slice document, struct toml_problems *problems);
struct toml_event_list toml_value_events(struct slice text, struct toml_problems *problems);

// ---- Dates -------------------------------------------------------------------------------------------------------

struct toml_date {
    bool has_date, has_time, has_offset, has_seconds, has_nanoseconds;
    uint16_t year;
    uint8_t month, day, hour, minute, second;
    uint32_t nanosecond;
    bool zulu;              // the offset is `Z`
    int16_t offset_minutes; // unless it is
};
// False with the text of the crate's `DatetimeParseError`.
bool toml_date_read(struct slice text, struct toml_date *out, struct slice *error);
void toml_date_put(struct builder *b, const struct toml_date *date);

// ---- The tree ----------------------------------------------------------------------------------------------------

// A value with its place in the document. Tables keep the order of the document here.
struct toml_node;
struct toml_member;
struct toml_node {
    struct json value; // a scalar or a date, unless it is a table or an array
    uint32_t start, end;
    bool is_table, is_array;
    struct toml_node *items; // of an array
    struct toml_member *members;
    uint32_t count, room;
};
struct toml_member {
    struct slice key;
    uint32_t key_start, key_end;
    struct toml_node value;
};
bool toml_read(struct slice document, struct toml_node *out, struct slice *error);
#endif
