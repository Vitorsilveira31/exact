// The events of a TOML document, and of a text that is one value, as toml_parser (1.1.7) gives them to the toml
// crate (1.2.3). The receivers are applied in the crate's order: RecursionGuard (80 levels) passes to
// ValidateWhitespace, which checks comments and newlines, which passes to the list. The first problem is kept,
// and the events after it are still made.
#include "toml-parts.h"

#define MAX_DEPTH 80

#define KIND(kind) (1u << (kind))
#define GAP_KINDS (KIND(TOML_WHITESPACE) | KIND(TOML_COMMENT) | KIND(TOML_NEWLINE) | KIND(TOML_EOF))

#define LIT(text) {true, {text, sizeof text - 1}}
#define DESC(text) {false, {text, sizeof text - 1}}
#define GIVEN(array) ((struct toml_expected_list){array, sizeof array / sizeof *array, true})
#define NO_EXPECTED ((struct toml_expected_list){nullptr, 0, true})
#define UNSET ((struct toml_expected_list){})

static const struct toml_expected EXPECT_KEY_ONE[] = {DESC("key")};
static const struct toml_expected EXPECT_VALUE_ONE[] = {DESC("value")};
static const struct toml_expected EXPECT_VALUE_OR_RIGHT_SQUARE[] = {DESC("value"), LIT("]")};
static const struct toml_expected EXPECT_EQUALS_SIGN[] = {LIT("=")};
static const struct toml_expected EXPECT_COMMA_ONE[] = {LIT(",")};
static const struct toml_expected EXPECT_LEFT_SQUARE[] = {LIT("[")};
static const struct toml_expected EXPECT_RIGHT_SQUARE[] = {LIT("]")};
static const struct toml_expected EXPECT_RIGHT_SQUARE_TWICE[] = {LIT("]]")};
static const struct toml_expected EXPECT_LEFT_CURLY[] = {LIT("{")};
static const struct toml_expected EXPECT_RIGHT_CURLY[] = {LIT("}")};
static const struct toml_expected EXPECT_NEWLINE_ONE[] = {LIT("\n")};
static const struct toml_expected EXPECT_NEWLINE_OR_HASH[] = {LIT("\n"), LIT("#")};

struct toml_span {
    uint32_t start, end;
};

// The parser's position in the token list, which ends with TOML_EOF, and the receivers' state.
struct doc_parser {
    const struct toml_token *tokens;
    uint32_t count, next;
    struct slice document;
    struct toml_event_list *events;
    struct toml_problems *problems;
    int64_t depth;
    uint64_t key_depth;
};

enum inline_state : uint8_t { INLINE_NEEDS_KEY, INLINE_NEEDS_EQUALS, INLINE_NEEDS_VALUE, INLINE_NEEDS_COMMA };

// ---- Spans and tokens ---------------------------------------------------------------------------------------------

static struct toml_span span_of(const struct toml_token *t) {
    return (struct toml_span){t->start, t->end};
}

static struct toml_span before(struct toml_span s) {
    return (struct toml_span){s.start, s.start};
}

static struct toml_span after(struct toml_span s) {
    return (struct toml_span){s.end, s.end};
}

static struct toml_span joined(struct toml_span a, struct toml_span b) {
    return (struct toml_span){a.start, b.end};
}

static enum toml_encoding token_encoding(enum toml_token_kind kind) {
    switch (kind) {
    case TOML_LITERAL_STRING: return TOML_LITERAL;
    case TOML_BASIC_STRING: return TOML_BASIC;
    case TOML_ML_LITERAL_STRING: return TOML_ML_LITERAL;
    case TOML_ML_BASIC_STRING: return TOML_ML_BASIC;
    default: return TOML_BARE;
    }
}

static const struct toml_token *next_token(struct doc_parser *p) {
    return p->next < p->count ? &p->tokens[p->next++] : nullptr;
}

static const struct toml_token *first_token(const struct doc_parser *p) {
    return p->next < p->count ? &p->tokens[p->next] : nullptr;
}

static const struct toml_token *token_ahead(const struct doc_parser *p, uint32_t offset) {
    return p->next + offset < p->count ? &p->tokens[p->next + offset] : nullptr;
}

static const struct toml_token *next_if(struct doc_parser *p, enum toml_token_kind kind) {
    const struct toml_token *t = first_token(p);
    if (!t || t->kind != kind) return nullptr;
    p->next++;
    return t;
}

// Moves the position back over the token just read.
static void seek_back(struct doc_parser *p) {
    p->next--;
}

// The last token read, skipping the kinds in `skip`, or null.
static const struct toml_token *previous_token(const struct doc_parser *p, uint32_t skip) {
    for (uint32_t i = p->next; i-- > 0;) {
        if (!(skip & KIND(p->tokens[i].kind))) return &p->tokens[i];
    }
    return nullptr;
}

// The span of the last token read, skipping the kinds in `skip`; an empty span at the start when none is left.
static struct toml_span previous_span(const struct doc_parser *p, uint32_t skip) {
    const struct toml_token *t = previous_token(p, skip);
    return t ? span_of(t) : (struct toml_span){};
}

// ---- Problems -----------------------------------------------------------------------------------------------------

static void report(struct doc_parser *p, struct slice description, struct toml_expected_list expected,
                   struct toml_span s) {
    toml_report(p->problems, (struct toml_problem){description, expected, true, s.start, s.end});
}

static void report_depth(struct doc_parser *p, struct toml_span s) {
    report(p, TEXT("cannot recurse further; max recursion depth met"), UNSET, s);
}

static struct toml_raw raw_at(const struct doc_parser *p, struct toml_span s) {
    return (struct toml_raw){{p->document.at + s.start, s.end - s.start}, TOML_BARE, s.start};
}

// ---- Receivers: RecursionGuard, ValidateWhitespace and the list ----------------------------------------------------

static void push_event(struct doc_parser *p, enum toml_event_kind kind, enum toml_encoding enc,
                       struct toml_span s) {
    PUSH(p->events, ((struct toml_event){kind, enc, s.start, s.end}));
}

static void ev_std_table_open(struct doc_parser *p, struct toml_span s) {
    push_event(p, TOML_STD_TABLE_OPEN, TOML_BARE, s);
}

static void ev_std_table_close(struct doc_parser *p, struct toml_span s) {
    p->key_depth = 0;
    push_event(p, TOML_STD_TABLE_CLOSE, TOML_BARE, s);
}

static void ev_array_table_open(struct doc_parser *p, struct toml_span s) {
    push_event(p, TOML_ARRAY_TABLE_OPEN, TOML_BARE, s);
}

static void ev_array_table_close(struct doc_parser *p, struct toml_span s) {
    p->key_depth = 0;
    push_event(p, TOML_ARRAY_TABLE_CLOSE, TOML_BARE, s);
}

// Pushes an opening and counts its level; a level past the limit is reported and refused.
static bool open_nested(struct doc_parser *p, enum toml_event_kind kind, struct toml_span s) {
    push_event(p, kind, TOML_BARE, s);
    p->depth++;
    bool within = p->depth <= MAX_DEPTH;
    if (!within) report_depth(p, s);
    return within;
}

static void close_nested(struct doc_parser *p, enum toml_event_kind kind, struct toml_span s) {
    p->depth--;
    push_event(p, kind, TOML_BARE, s);
}

static bool ev_inline_table_open(struct doc_parser *p, struct toml_span s) {
    return open_nested(p, TOML_INLINE_TABLE_OPEN, s);
}

static void ev_inline_table_close(struct doc_parser *p, struct toml_span s) {
    close_nested(p, TOML_INLINE_TABLE_CLOSE, s);
}

static bool ev_array_open(struct doc_parser *p, struct toml_span s) {
    return open_nested(p, TOML_ARRAY_OPEN, s);
}

static void ev_array_close(struct doc_parser *p, struct toml_span s) {
    close_nested(p, TOML_ARRAY_CLOSE, s);
}

static void ev_simple_key(struct doc_parser *p, struct toml_span s, enum toml_encoding enc) {
    uint64_t depth = p->key_depth++;
    if (depth <= MAX_DEPTH) {
        push_event(p, TOML_SIMPLE_KEY, enc, s);
        return;
    }
    if (depth == MAX_DEPTH + 1) report_depth(p, s);
    push_event(p, TOML_ERROR_EVENT, TOML_BARE, s);
}

static void ev_key_sep(struct doc_parser *p, struct toml_span s) {
    push_event(p, p->key_depth <= MAX_DEPTH ? TOML_KEY_SEP : TOML_ERROR_EVENT, TOML_BARE, s);
}

static void ev_key_val_sep(struct doc_parser *p, struct toml_span s) {
    p->key_depth = 0;
    push_event(p, TOML_KEY_VAL_SEP, TOML_BARE, s);
}

static void ev_scalar(struct doc_parser *p, struct toml_span s, enum toml_encoding enc) {
    push_event(p, TOML_SCALAR, enc, s);
}

static void ev_value_sep(struct doc_parser *p, struct toml_span s) {
    push_event(p, TOML_VALUE_SEP, TOML_BARE, s);
}

static void ev_whitespace(struct doc_parser *p, struct toml_span s) {
    push_event(p, TOML_WHITESPACE_EVENT, TOML_BARE, s);
}

static void ev_comment(struct doc_parser *p, struct toml_span s) {
    toml_check_comment(raw_at(p, s), p->problems);
    push_event(p, TOML_COMMENT_EVENT, TOML_BARE, s);
}

static void ev_newline(struct doc_parser *p, struct toml_span s) {
    toml_check_newline(raw_at(p, s), p->problems);
    push_event(p, TOML_NEWLINE_EVENT, TOML_BARE, s);
}

static void ev_error(struct doc_parser *p, struct toml_span s) {
    push_event(p, TOML_ERROR_EVENT, TOML_BARE, s);
}

// ---- Document -----------------------------------------------------------------------------------------------------

static void doc_comment(struct doc_parser *p, const struct toml_token *comment);
static void doc_ignore_to_newline(struct doc_parser *p);
static bool doc_ignore_to_close(struct doc_parser *p, enum toml_token_kind closing, struct toml_span *out);
static void doc_array(struct doc_parser *p, const struct toml_token *open);
static void doc_inline_table(struct doc_parser *p, const struct toml_token *open);
static void doc_value(struct doc_parser *p);
static void doc_key_val_sep(struct doc_parser *p, const struct toml_token *eq);
static bool doc_dot_keys(struct doc_parser *p);

static void doc_whitespace(struct doc_parser *p) {
    const struct toml_token *t = next_if(p, TOML_WHITESPACE);
    if (t) ev_whitespace(p, span_of(t));
}

// Reads the comment, the newline or the end that closes a line, and reports what else is there.
static void doc_ws_comment_newline(struct doc_parser *p) {
    const struct toml_token *t;
    while ((t = next_token(p))) {
        switch (t->kind) {
        case TOML_WHITESPACE: ev_whitespace(p, span_of(t)); continue;
        case TOML_COMMENT: doc_comment(p, t); return;
        case TOML_NEWLINE: ev_newline(p, span_of(t)); return;
        case TOML_EOF: return;
        default:
            report(p, TEXT("unexpected key or value"), GIVEN(EXPECT_NEWLINE_OR_HASH), before(span_of(t)));
            ev_error(p, span_of(t));
            doc_ignore_to_newline(p);
            return;
        }
    }
}

static void doc_comment(struct doc_parser *p, const struct toml_token *comment) {
    ev_comment(p, span_of(comment));
    const struct toml_token *t = next_token(p);
    if (!t) return;
    switch (t->kind) {
    case TOML_NEWLINE: ev_newline(p, span_of(t)); return;
    case TOML_EOF: return;
    default:
        report(p, TEXT("unexpected content between comment and newline"), GIVEN(EXPECT_NEWLINE_ONE),
               before(span_of(t)));
        ev_error(p, span_of(t));
        doc_ignore_to_newline(p);
        return;
    }
}

static void doc_ignore_to_newline(struct doc_parser *p) {
    const struct toml_token *t;
    while ((t = next_token(p))) {
        switch (t->kind) {
        case TOML_COMMENT: doc_comment(p, t); return;
        case TOML_WHITESPACE: ev_whitespace(p, span_of(t)); break;
        case TOML_NEWLINE: ev_newline(p, span_of(t)); return;
        case TOML_EOF: return;
        default: ev_error(p, span_of(t)); break;
        }
    }
}

// Skips to the closing token of a value, counting the nested brackets; true with its span when it is found.
static bool doc_ignore_to_close(struct doc_parser *p, enum toml_token_kind closing, struct toml_span *out) {
    uint32_t arrays = 0, tables = 0;
    const struct toml_token *t;
    while ((t = next_token(p))) {
        struct toml_span s = span_of(t);
        switch (t->kind) {
        case TOML_COMMENT: doc_comment(p, t); break;
        case TOML_WHITESPACE: ev_whitespace(p, s); break;
        case TOML_NEWLINE: ev_newline(p, s); break;
        case TOML_EOF: return false;
        case TOML_LEFT_SQUARE:
            ev_error(p, s);
            arrays++;
            break;
        case TOML_RIGHT_SQUARE:
            if (arrays == 0 && closing == TOML_RIGHT_SQUARE) {
                *out = s;
                return true;
            }
            ev_error(p, s);
            if (arrays) arrays--;
            break;
        case TOML_LEFT_CURLY:
            ev_error(p, s);
            tables++;
            break;
        case TOML_RIGHT_CURLY:
            if (tables == 0 && closing == TOML_RIGHT_CURLY) {
                *out = s;
                return true;
            }
            ev_error(p, s);
            if (tables) tables--;
            break;
        default: ev_error(p, s); break;
        }
    }
    return false;
}

// A key read at the start of a line or table header; false when the key is missing.
static bool doc_key(struct doc_parser *p) {
    const struct toml_token *t;
    while ((t = next_token(p))) {
        enum toml_encoding enc = TOML_BARE;
        struct toml_span s = span_of(t);
        switch (t->kind) {
        case TOML_RIGHT_SQUARE:
        case TOML_COMMENT:
        case TOML_EQUALS:
        case TOML_COMMA:
        case TOML_LEFT_SQUARE:
        case TOML_LEFT_CURLY:
        case TOML_RIGHT_CURLY:
        case TOML_NEWLINE:
        case TOML_EOF:
            ev_simple_key(p, before(s), TOML_BARE);
            seek_back(p);
            return false;
        case TOML_WHITESPACE: ev_whitespace(p, s); continue;
        case TOML_DOT:
            ev_simple_key(p, before(s), TOML_BARE);
            ev_key_sep(p, s);
            continue;
        case TOML_LITERAL_STRING:
        case TOML_BASIC_STRING:
        case TOML_ML_BASIC_STRING:
        case TOML_ML_LITERAL_STRING: enc = token_encoding(t->kind); break;
        case TOML_ATOM: enc = TOML_BARE; break;
        }
        ev_simple_key(p, s, enc);
        return doc_dot_keys(p);
    }
    struct toml_span prev = previous_span(p, GAP_KINDS);
    report(p, TEXT("invalid table"), GIVEN(EXPECT_KEY_ONE), after(prev));
    return false;
}

// One key after a dot. False when the keys end at a token that is not a key.
static bool dotted_key_part(struct doc_parser *p, const struct toml_token *dot) {
    const struct toml_token *t;
    while ((t = next_token(p))) {
        struct toml_span s = span_of(t);
        switch (t->kind) {
        case TOML_EQUALS:
        case TOML_COMMA:
        case TOML_LEFT_SQUARE:
        case TOML_RIGHT_SQUARE:
        case TOML_LEFT_CURLY:
        case TOML_RIGHT_CURLY:
        case TOML_COMMENT:
        case TOML_NEWLINE:
        case TOML_EOF:
            ev_simple_key(p, before(s), TOML_BARE);
            seek_back(p);
            return false;
        case TOML_WHITESPACE: ev_whitespace(p, s); continue;
        case TOML_DOT:
            ev_simple_key(p, before(s), TOML_BARE);
            ev_key_sep(p, s);
            continue;
        default:
            ev_simple_key(p, s, token_encoding(t->kind));
            doc_whitespace(p);
            return true;
        }
    }
    ev_simple_key(p, after(span_of(dot)), TOML_BARE);
    return true;
}

// The dotted parts of a key, each after its separator.
static bool doc_dot_keys(struct doc_parser *p) {
    doc_whitespace(p);
    const struct toml_token *dot;
    while ((dot = next_if(p, TOML_DOT))) {
        ev_key_sep(p, span_of(dot));
        if (!dotted_key_part(p, dot)) return false;
    }
    return true;
}

// A key-value pair or a table header that begins with a key token.
static void doc_expression_key(struct doc_parser *p, const struct toml_token *key, enum toml_encoding enc) {
    ev_simple_key(p, span_of(key), enc);
    doc_dot_keys(p);
    doc_whitespace(p);
    const struct toml_token *eq = next_if(p, TOML_EQUALS);
    if (!eq) {
        const struct toml_token *peek = first_token(p);
        if (peek) report(p, TEXT("key with no value"), GIVEN(EXPECT_EQUALS_SIGN), before(span_of(peek)));
        doc_ignore_to_newline(p);
        return;
    }
    doc_key_val_sep(p, eq);
}

// A key that begins with a dot.
static void doc_expression_dot(struct doc_parser *p, const struct toml_token *dot) {
    ev_simple_key(p, before(span_of(dot)), TOML_BARE);
    seek_back(p);
    doc_dot_keys(p);
    doc_whitespace(p);
    const struct toml_token *eq = next_if(p, TOML_EQUALS);
    if (!eq) {
        const struct toml_token *peek = first_token(p);
        if (peek) report(p, TEXT("missing value for key"), GIVEN(EXPECT_EQUALS_SIGN), before(span_of(peek)));
        doc_ignore_to_newline(p);
        return;
    }
    doc_key_val_sep(p, eq);
}

static void doc_key_val_sep(struct doc_parser *p, const struct toml_token *eq) {
    ev_key_val_sep(p, span_of(eq));
    doc_whitespace(p);
    doc_value(p);
    doc_ws_comment_newline(p);
}

// Reads one bare word of a scalar (a dot or an atom, or a space and an atom) into `s`; false when there is none.
static bool take_bare_part(struct doc_parser *p, struct toml_span *s) {
    const struct toml_token *next = first_token(p);
    if (!next) return false;
    switch (next->kind) {
    case TOML_DOT:
    case TOML_ATOM:
        *s = joined(*s, span_of(next));
        p->next++;
        return true;
    case TOML_WHITESPACE: {
        const struct toml_token *second = token_ahead(p, 1);
        if (!second || second->kind != TOML_ATOM) return false;
        *s = joined(*s, span_of(second));
        p->next += 2;
        return true;
    }
    default: return false;
    }
}

static void doc_scalar(struct doc_parser *p, const struct toml_token *t) {
    struct toml_span s = span_of(t);
    enum toml_encoding enc = token_encoding(t->kind);
    if (t->kind == TOML_DOT || t->kind == TOML_ATOM) {
        while (take_bare_part(p, &s)) {
        }
    }
    ev_scalar(p, s, enc);
}

// A value after `=`, skipping extra `=` signs.
static void doc_value(struct doc_parser *p) {
    const struct toml_token *t;
    for (;;) {
        t = next_token(p);
        if (!t) {
            struct toml_span prev = previous_span(p, GAP_KINDS);
            report(p, TEXT("missing value"), GIVEN(EXPECT_VALUE_ONE), after(prev));
            return;
        }
        if (t->kind != TOML_EQUALS) break;
        report(p, TEXT("extra `=`"), NO_EXPECTED, span_of(t));
        ev_error(p, span_of(t));
    }
    struct toml_span s = span_of(t);
    switch (t->kind) {
    case TOML_COMMENT:
    case TOML_COMMA:
    case TOML_NEWLINE:
    case TOML_EOF:
    case TOML_WHITESPACE:
        ev_scalar(p, before(s), TOML_BARE);
        seek_back(p);
        return;
    case TOML_LEFT_CURLY: doc_inline_table(p, t); return;
    case TOML_RIGHT_CURLY:
        report(p, TEXT("missing inline table opening"), GIVEN(EXPECT_LEFT_CURLY), before(s));
        ev_inline_table_open(p, before(s));
        ev_inline_table_close(p, s);
        return;
    case TOML_LEFT_SQUARE: doc_array(p, t); return;
    case TOML_RIGHT_SQUARE:
        report(p, TEXT("missing array opening"), GIVEN(EXPECT_LEFT_SQUARE), before(s));
        ev_array_open(p, before(s));
        ev_array_close(p, s);
        return;
    default: doc_scalar(p, t); return;
    }
}

// Missing commas between array elements are reported before the element that follows them.
static void doc_missing_comma(struct doc_parser *p, const struct toml_token *t, bool needs_comma) {
    if (!needs_comma) return;
    report(p, TEXT("missing comma between array elements"), GIVEN(EXPECT_COMMA_ONE), before(span_of(t)));
    ev_value_sep(p, before(span_of(t)));
}

// One token of an array. True when it closes the array.
static bool doc_array_item(struct doc_parser *p, const struct toml_token *t, bool *needs_comma) {
    struct toml_span s = span_of(t);
    switch (t->kind) {
    case TOML_COMMENT: doc_comment(p, t); return false;
    case TOML_WHITESPACE: ev_whitespace(p, s); return false;
    case TOML_NEWLINE: ev_newline(p, s); return false;
    case TOML_EOF: return false;
    case TOML_COMMA:
        if (*needs_comma) {
            ev_value_sep(p, s);
            *needs_comma = false;
        } else {
            report(p, TEXT("extra comma in array"), GIVEN(EXPECT_VALUE_ONE), s);
            ev_error(p, s);
        }
        return false;
    case TOML_EQUALS:
        report(p, TEXT("unexpected `=` in array"), GIVEN(EXPECT_VALUE_OR_RIGHT_SQUARE), s);
        ev_error(p, s);
        return false;
    case TOML_LEFT_CURLY:
        doc_missing_comma(p, t, *needs_comma);
        doc_inline_table(p, t);
        *needs_comma = true;
        return false;
    case TOML_RIGHT_CURLY:
        doc_missing_comma(p, t, *needs_comma);
        report(p, TEXT("missing inline table opening"), GIVEN(EXPECT_LEFT_CURLY), before(s));
        ev_inline_table_open(p, before(s));
        ev_inline_table_close(p, s);
        *needs_comma = true;
        return false;
    case TOML_LEFT_SQUARE:
        doc_missing_comma(p, t, *needs_comma);
        doc_array(p, t);
        *needs_comma = true;
        return false;
    case TOML_RIGHT_SQUARE: ev_array_close(p, s); return true;
    default:
        doc_missing_comma(p, t, *needs_comma);
        doc_scalar(p, t);
        *needs_comma = true;
        return false;
    }
}

static void doc_array(struct doc_parser *p, const struct toml_token *open) {
    if (!ev_array_open(p, span_of(open))) {
        struct toml_span close;
        if (doc_ignore_to_close(p, TOML_RIGHT_SQUARE, &close)) ev_array_close(p, close);
        return;
    }
    bool needs_comma = false;
    const struct toml_token *t;
    while ((t = next_token(p)) && t->kind != TOML_EOF) {
        if (doc_array_item(p, t, &needs_comma)) return;
    }
    struct toml_span prev = previous_span(p, GAP_KINDS);
    report(p, TEXT("unclosed array"), GIVEN(EXPECT_RIGHT_SQUARE), after(prev));
    ev_array_close(p, after(prev));
}

static struct toml_expected_list inline_expected(enum inline_state state) {
    switch (state) {
    case INLINE_NEEDS_KEY: return GIVEN(EXPECT_KEY_ONE);
    case INLINE_NEEDS_EQUALS: return GIVEN(EXPECT_EQUALS_SIGN);
    case INLINE_NEEDS_VALUE: return GIVEN(EXPECT_VALUE_ONE);
    case INLINE_NEEDS_COMMA: return GIVEN(EXPECT_COMMA_ONE);
    }
    return UNSET;
}

// A key of an inline table, with its dotted parts.
static void inline_key(struct doc_parser *p, const struct toml_token *t) {
    if (t->kind == TOML_DOT) {
        ev_simple_key(p, before(span_of(t)), TOML_BARE);
        seek_back(p);
    } else {
        ev_simple_key(p, span_of(t), token_encoding(t->kind));
    }
    doc_dot_keys(p);
}

// A token that follows a key where `=` is expected.
static void inline_misplaced_key(struct doc_parser *p, const struct toml_token *t) {
    report(p, TEXT("missing assignment between key-value pairs"), GIVEN(EXPECT_EQUALS_SIGN),
           before(span_of(t)));
}

// One token of an inline table. True when it closes the table.
static bool doc_inline_item(struct doc_parser *p, const struct toml_token *t, enum inline_state *state) {
    struct toml_span s = span_of(t);
    struct toml_span at = before(s);
    switch (t->kind) {
    case TOML_COMMENT: doc_comment(p, t); return false;
    case TOML_WHITESPACE: ev_whitespace(p, s); return false;
    case TOML_NEWLINE: ev_newline(p, s); return false;
    case TOML_EOF: return false;
    case TOML_COMMA:
        if (*state != INLINE_NEEDS_COMMA) {
            report(p, TEXT("extra comma in inline table"), inline_expected(*state), at);
            ev_error(p, s);
        } else {
            ev_value_sep(p, s);
            *state = INLINE_NEEDS_KEY;
        }
        return false;
    case TOML_EQUALS:
        if (*state == INLINE_NEEDS_KEY) {
            ev_simple_key(p, at, TOML_BARE);
            ev_key_val_sep(p, s);
            *state = INLINE_NEEDS_VALUE;
        } else if (*state == INLINE_NEEDS_EQUALS) {
            ev_key_val_sep(p, s);
            *state = INLINE_NEEDS_VALUE;
        } else {
            report(p, TEXT("extra assignment between key-value pairs"), inline_expected(*state), at);
            ev_error(p, s);
        }
        return false;
    case TOML_LEFT_CURLY:
        if (*state == INLINE_NEEDS_KEY || *state == INLINE_NEEDS_COMMA) {
            report(p, TEXT("missing key for inline table element"), inline_expected(*state), at);
            ev_error(p, s);
            struct toml_span close;
            if (doc_ignore_to_close(p, TOML_RIGHT_CURLY, &close)) ev_error(p, close);
        } else {
            if (*state == INLINE_NEEDS_EQUALS) inline_misplaced_key(p, t);
            doc_inline_table(p, t);
            *state = INLINE_NEEDS_COMMA;
        }
        return false;
    case TOML_RIGHT_CURLY:
        if (*state == INLINE_NEEDS_EQUALS) {
            ev_key_val_sep(p, at);
            ev_scalar(p, at, TOML_LITERAL);
        } else if (*state == INLINE_NEEDS_VALUE) {
            ev_scalar(p, at, TOML_LITERAL);
        }
        ev_inline_table_close(p, s);
        return true;
    case TOML_LEFT_SQUARE:
        if (*state == INLINE_NEEDS_KEY || *state == INLINE_NEEDS_COMMA) {
            report(p, TEXT("missing key for inline table element"), inline_expected(*state), at);
            ev_error(p, s);
            struct toml_span close;
            if (doc_ignore_to_close(p, TOML_RIGHT_SQUARE, &close)) ev_error(p, close);
        } else {
            if (*state == INLINE_NEEDS_EQUALS) inline_misplaced_key(p, t);
            doc_array(p, t);
            *state = INLINE_NEEDS_COMMA;
        }
        return false;
    case TOML_RIGHT_SQUARE:
        if (*state == INLINE_NEEDS_VALUE) {
            report(p, TEXT("missing array opening"), GIVEN(EXPECT_LEFT_SQUARE), at);
            ev_array_open(p, at);
            ev_array_close(p, s);
            *state = INLINE_NEEDS_COMMA;
        } else {
            report(p, TEXT("invalid inline table element"), inline_expected(*state), at);
            ev_error(p, s);
        }
        return false;
    default:
        if (*state == INLINE_NEEDS_KEY) {
            inline_key(p, t);
            *state = INLINE_NEEDS_EQUALS;
        } else if (*state == INLINE_NEEDS_EQUALS) {
            inline_misplaced_key(p, t);
            doc_scalar(p, t);
            *state = INLINE_NEEDS_COMMA;
        } else if (*state == INLINE_NEEDS_VALUE) {
            doc_scalar(p, t);
            *state = INLINE_NEEDS_COMMA;
        } else {
            report(p, TEXT("missing comma between key-value pairs"), GIVEN(EXPECT_COMMA_ONE), at);
            inline_key(p, t);
            *state = INLINE_NEEDS_EQUALS;
        }
        return false;
    }
}

static void doc_inline_table(struct doc_parser *p, const struct toml_token *open) {
    if (!ev_inline_table_open(p, span_of(open))) {
        struct toml_span close;
        if (doc_ignore_to_close(p, TOML_RIGHT_CURLY, &close)) ev_inline_table_close(p, close);
        return;
    }
    enum inline_state state = INLINE_NEEDS_KEY;
    const struct toml_token *t;
    while ((t = next_token(p)) && t->kind != TOML_EOF) {
        if (doc_inline_item(p, t, &state)) return;
    }
    struct toml_span prev = previous_span(p, GAP_KINDS);
    switch (state) {
    case INLINE_NEEDS_KEY:
    case INLINE_NEEDS_COMMA: break;
    case INLINE_NEEDS_EQUALS:
        ev_key_val_sep(p, after(prev));
        ev_scalar(p, after(prev), TOML_LITERAL);
        break;
    case INLINE_NEEDS_VALUE: ev_scalar(p, after(prev), TOML_LITERAL); break;
    }
    report(p, TEXT("unclosed inline table"), GIVEN(EXPECT_RIGHT_CURLY), after(prev));
    ev_inline_table_close(p, after(prev));
}

static void doc_missing_expression_key(struct doc_parser *p, const struct toml_token *t) {
    report(p, TEXT("invalid key-value pair"), GIVEN(EXPECT_KEY_ONE), before(span_of(t)));
    ev_error(p, span_of(t));
    doc_ignore_to_newline(p);
}

static void doc_missing_std_table(struct doc_parser *p, const struct toml_token *t) {
    report(p, TEXT("missing table open"), GIVEN(EXPECT_LEFT_SQUARE), before(span_of(t)));
    ev_error(p, span_of(t));
    doc_ignore_to_newline(p);
}

// A table header: `[name]` or `[[name]]`, then the rest of the line.
static void doc_table(struct doc_parser *p, const struct toml_token *open) {
    const struct toml_token *second = next_if(p, TOML_LEFT_SQUARE);
    bool array = second != nullptr;
    struct toml_span open_span = array ? joined(span_of(open), span_of(second)) : span_of(open);
    if (array) {
        ev_array_table_open(p, open_span);
    } else {
        ev_std_table_open(p, open_span);
    }
    doc_whitespace(p);
    bool valid_key = doc_key(p);
    doc_whitespace(p);
    bool success = false;
    const struct toml_token *close = next_if(p, TOML_RIGHT_SQUARE);
    if (close) {
        if (!array) {
            ev_std_table_close(p, span_of(close));
            success = true;
        } else {
            const struct toml_token *second_close = next_if(p, TOML_RIGHT_SQUARE);
            if (second_close) {
                ev_array_table_close(p, joined(span_of(close), span_of(second_close)));
                success = true;
            } else {
                report(p, TEXT("unclosed array table"), GIVEN(EXPECT_RIGHT_SQUARE), after(span_of(close)));
            }
        }
    } else if (valid_key) {
        const struct toml_token *last = previous_token(p, KIND(TOML_WHITESPACE));
        struct toml_span last_span = last ? span_of(last) : span_of(open);
        if (array) {
            report(p, TEXT("unclosed array table"), GIVEN(EXPECT_RIGHT_SQUARE_TWICE), after(last_span));
        } else {
            report(p, TEXT("unclosed table"), GIVEN(EXPECT_RIGHT_SQUARE), after(last_span));
        }
    }
    if (success) {
        doc_ws_comment_newline(p);
    } else {
        doc_ignore_to_newline(p);
    }
}

// One token at the start of a line.
static void doc_line_token(struct doc_parser *p, const struct toml_token *t) {
    switch (t->kind) {
    case TOML_LEFT_SQUARE: doc_table(p, t); return;
    case TOML_RIGHT_SQUARE: doc_missing_std_table(p, t); return;
    case TOML_LITERAL_STRING: doc_expression_key(p, t, TOML_LITERAL); return;
    case TOML_BASIC_STRING: doc_expression_key(p, t, TOML_BASIC); return;
    case TOML_ML_LITERAL_STRING: doc_expression_key(p, t, TOML_ML_LITERAL); return;
    case TOML_ML_BASIC_STRING: doc_expression_key(p, t, TOML_ML_BASIC); return;
    case TOML_ATOM: doc_expression_key(p, t, TOML_BARE); return;
    case TOML_EQUALS:
        ev_simple_key(p, before(span_of(t)), TOML_BARE);
        doc_key_val_sep(p, t);
        return;
    case TOML_DOT: doc_expression_dot(p, t); return;
    case TOML_COMMA:
    case TOML_RIGHT_CURLY:
    case TOML_LEFT_CURLY: doc_missing_expression_key(p, t); return;
    case TOML_WHITESPACE: ev_whitespace(p, span_of(t)); return;
    case TOML_NEWLINE: ev_newline(p, span_of(t)); return;
    case TOML_COMMENT: doc_comment(p, t); return;
    case TOML_EOF: return;
    }
}

static void doc_document(struct doc_parser *p) {
    const struct toml_token *t;
    while ((t = next_token(p))) {
        if (t->kind == TOML_EOF) return;
        doc_line_token(p, t);
    }
}

// The rest of the input after a complete value: white space, a comment and a newline are events, anything else
// is one problem and an error event each.
static void doc_eof(struct doc_parser *p) {
    const struct toml_token *t = next_token(p);
    if (!t || t->kind == TOML_EOF) return;
    report(p, TEXT("unexpected content"), NO_EXPECTED, before(span_of(t)));
    ev_error(p, span_of(t));
    while ((t = next_token(p))) {
        if (t->kind != TOML_EOF) ev_error(p, span_of(t));
    }
}

static struct doc_parser new_parser(struct slice text, struct toml_event_list *events,
                                    struct toml_problems *problems, const struct toml_token_list *tokens) {
    return (struct doc_parser){
        .tokens = tokens->at,
        .count = tokens->count,
        .document = text,
        .events = events,
        .problems = problems,
    };
}

struct toml_event_list toml_document_events(struct slice document, struct toml_problems *problems) {
    struct toml_token_list tokens = toml_lex(document);
    struct toml_event_list events = {};
    struct doc_parser p = new_parser(document, &events, problems, &tokens);
    doc_document(&p);
    doc_eof(&p);
    return events;
}

struct toml_event_list toml_value_events(struct slice text, struct toml_problems *problems) {
    struct toml_token_list tokens = toml_lex(text);
    struct toml_event_list events = {};
    struct doc_parser p = new_parser(text, &events, problems, &tokens);
    doc_value(&p);
    doc_eof(&p);
    return events;
}
