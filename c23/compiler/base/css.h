// CSS text as tokens (CSS Syntax Module Level 3), and a parser over them that a nested block or a
// delimiter can stop early. It reads what cssparser 0.37 reads.
#ifndef COMPILER_CSS_H
#define COMPILER_CSS_H
#include "base.h"

enum css_token_kind : uint8_t {
    CSS_IDENT,
    CSS_AT_KEYWORD,
    CSS_HASH, // that is not an identifier
    CSS_ID_HASH,
    CSS_QUOTED_STRING,
    CSS_UNQUOTED_URL,
    CSS_DELIM,
    CSS_NUMBER,
    CSS_PERCENTAGE,
    CSS_DIMENSION,
    CSS_WHITE_SPACE,
    CSS_COMMENT,
    CSS_COLON,
    CSS_SEMICOLON,
    CSS_COMMA,
    CSS_INCLUDE_MATCH,   // ~=
    CSS_DASH_MATCH,      // |=
    CSS_PREFIX_MATCH,    // ^=
    CSS_SUFFIX_MATCH,    // $=
    CSS_SUBSTRING_MATCH, // *=
    CSS_CDO,             // <!--
    CSS_CDC,             // -->
    CSS_FUNCTION,        // a name and its `(`
    CSS_PARENTHESIS_BLOCK,
    CSS_SQUARE_BRACKET_BLOCK,
    CSS_CURLY_BRACKET_BLOCK,
    CSS_BAD_URL,
    CSS_BAD_STRING,
    // Closing brackets that close nothing.
    CSS_CLOSE_PARENTHESIS,
    CSS_CLOSE_SQUARE_BRACKET,
    CSS_CLOSE_CURLY_BRACKET,
};

struct css_token {
    enum css_token_kind kind;
    // Of a number, a percentage and a dimension.
    bool has_sign;
    bool is_integer;   // `int_value` is `Some`, which is
    int32_t int_value; // this
    float value;       // a percentage's is divided by 100
    // The character of a delimiter.
    uint32_t delim;
    // The unescaped name, string, URL, comment or white space, or a dimension's unit.
    struct slice text;
};

enum css_error_kind : uint8_t { CSS_UNEXPECTED_TOKEN, CSS_END_OF_INPUT, CSS_CUSTOM };
struct css_error {
    enum css_error_kind kind;
    struct css_token token; // the unexpected one
    const void *custom;     // a copy of the caller's own error, of the type the caller knows
};
struct css_error css_unexpected(struct css_token token);
struct css_error css_end_of_input(void);
// css_custom(copied(fail)) for `new_custom_error(fail)`
struct css_error css_custom(const void *value);

// The brackets that hold a block.
enum css_block : uint8_t { CSS_NO_BLOCK, CSS_PARENTHESIS, CSS_SQUARE_BRACKET, CSS_CURLY_BRACKET };
// What a parser can stop before, as a set.
enum css_delimiters : uint8_t {
    CSS_BEFORE_CURLY_BRACKET_BLOCK = 1 << 1,
    CSS_BEFORE_SEMICOLON = 1 << 2,
    CSS_BEFORE_BANG = 1 << 3,
    CSS_BEFORE_COMMA = 1 << 4,
};

// `ParserInput` and `Parser` in one. A copy of a parser reads on from the same place as the original.
struct css_parser {
    struct slice text;
    size_t *position; // shared by the parsers over one text
    enum css_block at_start_of;
    uint8_t stop_before;
};
// `ParserState`: a place to return to.
struct css_state {
    size_t position;
    enum css_block at_start_of;
};

struct css_parser css_parser_new(struct slice text);

// The next token that is neither white space nor a comment. After a function or an opening bracket the
// next call skips to the end of its block, unless `css_enter` reads the block.
bool css_next(struct css_parser *p, struct css_token *out, struct css_error *error);
bool css_next_including_whitespace(struct css_parser *p, struct css_token *out, struct css_error *error);
bool css_next_including_whitespace_and_comments(struct css_parser *p, struct css_token *out,
                                                struct css_error *error);
void css_skip_whitespace(struct css_parser *p);

// `position`, `slice` and `slice_from`.
size_t css_position(const struct css_parser *p);
struct slice css_slice(const struct css_parser *p, size_t start, size_t end);
struct slice css_slice_from(const struct css_parser *p, size_t start);

// `p.try_parse(f)`: struct css_state start = css_state(p); if (!f(p, …)) css_reset(p, start);
struct css_state css_state(const struct css_parser *p);
void css_reset(struct css_parser *p, struct css_state state);

bool css_is_exhausted(struct css_parser *p);
bool css_expect_exhausted(struct css_parser *p, struct css_error *error);
// `p.parse_entirely(f)`: f(p, …, error) && css_expect_exhausted(p, error)

// `p.parse_nested_block(f)`, after a function or an opening bracket:
//     struct css_parser inner = css_enter(p);
//     bool ok = css_leave(p, &inner, f(&inner, …, error), error);
// `css_leave` skips the rest of the block. It turns `true` into a refusal when input was left in it.
struct css_parser css_enter(struct css_parser *p);
bool css_leave(struct css_parser *p, struct css_parser *inner, bool ok, struct css_error *error);

// `p.parse_until_before(delimiters, f)`:
//     struct css_parser inner = css_until(p, CSS_BEFORE_COMMA);
//     bool ok = css_end_until(p, &inner, f(&inner, …, error), error);
// `p.parse_comma_separated(f)` repeats it: css_skip_whitespace(p), the lines above, then css_next(p, …),
// whose failure is the end of the list.
struct css_parser css_until(struct css_parser *p, uint8_t delimiters);
bool css_end_until(struct css_parser *p, struct css_parser *inner, bool ok, struct css_error *error);

// `expect_ident` and the like. Names are compared without ASCII case.
bool css_expect_ident(struct css_parser *p, struct slice *out, struct css_error *error);
bool css_expect_ident_matching(struct css_parser *p, struct slice name, struct css_error *error);
bool css_expect_string(struct css_parser *p, struct slice *out, struct css_error *error);
bool css_expect_url(struct css_parser *p, struct slice *out, struct css_error *error);
bool css_expect_function_matching(struct css_parser *p, struct slice name, struct css_error *error);
bool css_expect_number(struct css_parser *p, float *out, struct css_error *error);
bool css_expect_comma(struct css_parser *p, struct css_error *error);
bool css_expect_colon(struct css_parser *p, struct css_error *error);
bool css_expect_delim(struct css_parser *p, uint32_t character, struct css_error *error);
bool css_expect_parenthesis_block(struct css_parser *p, struct css_error *error);
bool css_expect_square_bracket_block(struct css_parser *p, struct css_error *error);
bool css_expect_curly_bracket_block(struct css_parser *p, struct css_error *error);

// `to_css`, `serialize_identifier`, `serialize_name` and `serialize_string`.
void css_put_token(struct builder *b, const struct css_token *token);
void css_put_identifier(struct builder *b, struct slice name);
void css_put_name(struct builder *b, struct slice name);
void css_put_string(struct builder *b, struct slice text);

// Whether two tokens are the same, as Rust's `==`.
bool css_token_equal(struct css_token a, struct css_token b);
#endif
