// contract/syntax/src/parser/names.rs
#include "../syntax.h"

static const struct slice PLATFORM_KEYS_1[] = {TEXT("apple"), TEXT("android"), TEXT("windows"), TEXT("linux"),
                                               TEXT("web")};
const struct slice_list PLATFORM_KEYS = {(void *)PLATFORM_KEYS_1, 5, 0};
static const struct slice NAMES_RESERVED_1[] = {
    TEXT("when"), TEXT("if"),    TEXT("else"), TEXT("for"),  TEXT("in"), TEXT("match"),
    TEXT("case"), TEXT("as"),    TEXT("fn"),   TEXT("and"),  TEXT("or"), TEXT("not"),
    TEXT("true"), TEXT("false"), TEXT("none"), TEXT("some"),
};
const struct slice_list NAMES_RESERVED = {(void *)NAMES_RESERVED_1, 16, 0};

static struct slice parser_written_type(const struct parser *self);

// The section words a mistaken section word may mean (names.rs:42-64).
static const struct section_hint_entry {
    const char *word, *section, *place;
} SECTION_HINTS[] = {
    {"prop", "props", " (any component but the first in the file declares them)"},
    {"states", "state", ""},
    {"derives", "derive", ""},
    {"resources", "resource", ""},
    {"mutations", "mutation", ""},
    {"actions", "action", ""},
    {"tasks", "task", ""},
    {"sequences", "sequence", " (only the root component declares one)"},
    {"views", "view", ""},
    {"slots", "slot", ""},
    {"provides", "provide", ""},
    {"injects", "inject", ""},
};

// names.rs:26-28
bool names_is_reserved(struct slice w) {
    return slice_list_has(NAMES_RESERVED, w);
}

// names.rs:31-38
struct slice names_reserved_message(struct slice w) {
    const char *why =
        slice_in(w, "true", "false", "none", "some") ? "it is a literal" : "it shapes an expression";
    return format("`{}` is reserved in Contract ({}); choose another name", w, why);
}

// names.rs:42-64
struct slice names_section_hint(struct slice word) {
    for (size_t i = 0; i < sizeof SECTION_HINTS / sizeof SECTION_HINTS[0]; i++)
        if (slice_is(word, SECTION_HINTS[i].word))
            return format(": did you mean `{}`{}?", SECTION_HINTS[i].section, SECTION_HINTS[i].place);
    return (struct slice){};
}

// names.rs:68-75
struct slice names_stray(struct slice word) {
    const char *goes = slice_is(word, "else")
                           ? "an `else` sits at its `if`'s indentation, on the line after the `if`'s block"
                           : "a `case` arm sits indented under its `match`";
    return format("`{}` without a matching construct: {}", word, goes);
}

// Whether an indented line starts with an operator, which continues the line above. Then the
// refusal is written to `error`.
static bool continued_expression(const struct parser *self, struct slice id, struct syntax_error *error) {
    if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
        return false;
    const struct token_kind *next = parser_peek2(self);
    bool operator_ahead = next->kind == TOKEN_KIND_PUNCT
                          && slice_in(next->punct, "?", ":", "+", "-", "*", "/", "%", "&&", "||",
                                      "==", "!=", "<", "<=", ">", ">=");
    bool word_ahead = next->kind == TOKEN_KIND_IDENT && slice_in(next->ident, "and", "or");
    if (!operator_ahead && !word_ahead)
        return false;
    parser_err(
        self, id,
        TEXT("an indented line that starts with an operator continues the line above, and "
             "a declaration is one line: if the line above is an expression, wrap the whole "
             "expression in parentheses, as in `derive label = (done\n    ? \"Done\"\n    : \"Open\")`"),
        error);
    return true;
}

// names.rs:81-112
struct ast_component_syntax_error_result_option parser_continued_expression_ast_component(
    const struct parser *self, struct slice id) {
    struct ast_component_syntax_error_result_option out = {};
    struct syntax_error error = {};
    if (continued_expression(self, id, &error)) {
        out.some = true;
        out.value.ok = false;
        out.value.error = error;
    }
    return out;
}

// names.rs:81-112
struct bool_syntax_error_result_option parser_continued_expression_bool(const struct parser *self,
                                                                        struct slice id) {
    struct bool_syntax_error_result_option out = {};
    struct syntax_error error = {};
    if (continued_expression(self, id, &error)) {
        out.some = true;
        out.value.ok = false;
        out.value.error = error;
    }
    return out;
}

// names.rs:117-119
bool parser_after_else(struct parser *self, struct slice _choice, struct syntax_error *error) {
    (void)_choice;
    return parser_newline(self, error);
}

// names.rs:122-133
bool parser_on_its_line(const struct parser *self, struct slice what, struct syntax_error *error) {
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind == TOKEN_KIND_NEWLINE || k->kind == TOKEN_KIND_INDENT)
        return parser_err(self, TEXT("syntax-expected-expression"),
                          format("a {}'s expression starts on its `=` line; a long one is wrapped in "
                                 "parentheses opened there, "
                                 "`= (…`, with the rest of it on the lines under it",
                                 what),
                          error);
    return true;
}

// names.rs:139-169
bool parser_type_annotation(const struct parser *self, struct slice w, struct slice name, struct slice form,
                            struct syntax_error *error) {
    bool state = slice_is(w, "state");
    // A state's `: T` is its declared type (LLP 1116.015 D2); a derive's is its expression's.
    if (slice_is(form, ":") && parser_at_punct(self, TEXT(":")))
        return parser_err(
            self, TEXT("syntax-expected"),
            format("drop `: {}`; a derive's type is its expression's", parser_written_type(self)), error);
    if (slice_starts(form, TEXT("as")) && parser_at_ident(self, TEXT("as"))) {
        struct slice from = TEXT("its expression");
        if (state && slice_is(form, "as none"))
            from =
                format("its initializer and the writes to it (a `none` takes its type from a write such as "
                       "`{} = some(…)`)",
                       name);
        else if (state)
            from = TEXT("its initializer and the writes to it");
        return parser_err(
            self, TEXT("syntax-expected-newline"),
            format("drop `as {}`; a {}'s type is inferred from {}", parser_written_type(self), w, from),
            error);
    }
    return true;
}

// names.rs:173-187
// The type written after the `:` or `as` the parser stands at, as the author wrote it: its tokens
// up to the `=`, a `persist` or the end of the line.
static struct slice parser_written_type(const struct parser *self) {
    struct builder text = {};
    size_t start = self->pos + 1;
    if (start > self->tokens.count)
        start = self->tokens.count;
    for (size_t i = start; i < self->tokens.count; i++) {
        const struct token_kind *k = &self->tokens.at[i].kind;
        if (k->kind == TOKEN_KIND_IDENT) {
            if (slice_is(k->ident, "persist"))
                break;
            put(&text, k->ident);
        } else if (k->kind == TOKEN_KIND_PUNCT) {
            if (slice_is(k->punct, "="))
                break;
            if (slice_is(k->punct, ","))
                put(&text, TEXT(", "));
            else
                put(&text, k->punct);
        } else if (k->kind == TOKEN_KIND_NUMBER) {
            put_format(&text, "{}", k->number);
        } else {
            break;
        }
    }
    return built(&text);
}

// names.rs:191-205
bool parser_persist_word(struct parser *self, struct slice w, struct slice name,
                         struct syntax_span_option *out, struct syntax_error *error) {
    *out = (struct syntax_span_option){};
    if (!parser_at_ident(self, TEXT("persist")))
        return true;
    if (!slice_is(w, "state"))
        return parser_err(
            self, TEXT("syntax-persist-derive"),
            format("a derive is recomputed from what it reads, so `derive {}` has nothing to keep: "
                   "write `persist` on the `state` it reads",
                   name),
            error);
    out->some = true;
    out->value = parser_next(self).span;
    return true;
}

// names.rs:209-221
bool parser_ident(struct parser *self, struct slice_syntax_span_pair *out, struct syntax_error *error) {
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind == TOKEN_KIND_IDENT && !names_is_reserved(k->ident)) {
        struct slice w = k->ident;
        struct lexer_token t = parser_next(self);
        *out = (struct slice_syntax_span_pair){w, t.span};
        return true;
    }
    if (k->kind == TOKEN_KIND_IDENT)
        return parser_err(self, TEXT("syntax-expected-name"), names_reserved_message(k->ident), error);
    return parser_err(self, TEXT("syntax-expected-name"),
                      format("expected a name, found {}", parser_describe(k)), error);
}

// The token `i` places past the current one, or the last token when there are fewer.
static const struct token_kind *token_kind_ahead(const struct parser *self, size_t i) {
    size_t at = self->pos + i;
    size_t last = self->tokens.count - 1;
    if (at > last)
        at = last;
    return &self->tokens.at[at].kind;
}

// names.rs:227-241
struct size_option parser_dotted_name_ahead(const struct parser *self) {
    size_t words = 0;
    for (;;) {
        if (token_kind_ahead(self, words * 2)->kind != TOKEN_KIND_IDENT)
            return (struct size_option){};
        words++;
        const struct token_kind *k = token_kind_ahead(self, words * 2 - 1);
        if (k->kind != TOKEN_KIND_PUNCT)
            return (struct size_option){};
        if (slice_is(k->punct, "=") && words > 1)
            return (struct size_option){true, words};
        if (!slice_is(k->punct, "."))
            return (struct size_option){};
    }
}

// names.rs:246-259
bool parser_dotted_arg(struct parser *self, size_t words, struct expr *out, struct syntax_error *error) {
    struct syntax_span span = parser_peek(self)->span;
    struct builder name = {};
    for (size_t i = 0; i < words * 2 - 1; i++) {
        struct lexer_token token = parser_next(self);
        if (token.kind.kind == TOKEN_KIND_IDENT)
            put(&name, token.kind.ident);
        else
            put_byte(&name, '.');
    }
    struct syntax_span equals = {};
    TRY(parser_expect_punct(self, TEXT("="), &equals, error));
    struct expr value = {};
    TRY(parser_expr(self, &value, error));
    self->last++;
    *out = (struct expr){EXPR_NAMED_ARG, .named_arg = {built(&name), BOX(value), span}};
    return true;
}

// names.rs:263-266
bool parser_platform_attr_ahead(const struct parser *self) {
    struct size_option words = parser_dotted_name_ahead(self);
    const struct token_kind *k = parser_peek_kind(self);
    return words.some && words.value == 2 && k->kind == TOKEN_KIND_IDENT
           && slice_list_has(PLATFORM_KEYS, k->ident);
}

// names.rs:269-282
struct slice_syntax_span_pair parser_platform_attr_name(struct parser *self) {
    struct syntax_span span = parser_peek(self)->span;
    struct builder name = {};
    for (int i = 0; i < 3; i++) {
        struct lexer_token token = parser_next(self);
        span.end_col = token.span.end_col;
        if (token.kind.kind == TOKEN_KIND_IDENT)
            put(&name, token.kind.ident);
        else
            put_byte(&name, '.');
    }
    parser_next(self);
    return (struct slice_syntax_span_pair){built(&name), span};
}

// names.rs:284-292
bool parser_field_name(struct parser *self, struct slice_syntax_span_pair *out, struct syntax_error *error) {
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind != TOKEN_KIND_IDENT)
        return parser_ident(self, out, error);
    struct slice w = k->ident;
    struct lexer_token t = parser_next(self);
    *out = (struct slice_syntax_span_pair){w, t.span};
    return true;
}

// Which timer key a word is: 0 for the interval, 1 for the gate, 2 for the action, -1 for none.
static int timer_slot(struct slice w) {
    if (slice_in(w, "interval", "every", "ms", "period"))
        return 0;
    if (slice_in(w, "when", "running", "active", "enabled", "while", "if"))
        return 1;
    if (slice_in(w, "then", "tick", "action", "run", "do", "call", "onTick"))
        return 2;
    return -1;
}

// The value after a timer key, as `key=value` or `key value`, and the index it ends at.
static bool timer_value(struct lexer_token_list line, size_t at, struct slice *value, size_t *end) {
    if (at < line.count && line.at[at].kind.kind == TOKEN_KIND_PUNCT && slice_is(line.at[at].kind.punct, "="))
        at++;
    if (at >= line.count)
        return false;
    const struct token_kind *k = &line.at[at].kind;
    if (k->kind == TOKEN_KIND_IDENT)
        *value = k->ident;
    else if (k->kind == TOKEN_KIND_NUMBER)
        *value = format("{}", k->number);
    else
        return false;
    *end = at;
    return true;
}

// names.rs:300-336
struct slice names_timer_hint(struct slice word, struct lexer_token_list line) {
    struct slice_option slots[3] = {};
    for (size_t i = 0; i < line.count;) {
        const struct token_kind *k = &line.at[i].kind;
        if (k->kind == TOKEN_KIND_IDENT) {
            int slot = timer_slot(k->ident);
            struct slice value = {};
            size_t end = 0;
            if (slot >= 0 && timer_value(line, i + 1, &value, &end)) {
                slots[slot] = (struct slice_option){true, value};
                i = end;
            }
        }
        i++;
    }
    struct slice ms = slots[0].some ? slots[0].value : TEXT("1000");
    struct slice gate = slots[1].some ? format(" when {}", slots[1].value) : (struct slice){};
    struct slice action = slots[2].some ? slots[2].value : TEXT("tick");
    return format(
        "a timer is a `task`: write `task {}Timer{}` with `every({}, {})` indented under it, and `{}` an "
        "action; the task runs while its `when` holds, so start and stop are a state "
        "(docs/recipes/timers.md). There is no `{}` section",
        action, gate, ms, action, action, word);
}

// names.rs:339-350
bool names_unique_attrs(struct ast_attr_list attrs, struct slice owner, struct syntax_error *error) {
    for (uint32_t index = 0; index < attrs.count; index++) {
        for (uint32_t prior = 0; prior < index; prior++) {
            if (slice_equal(attrs.at[prior].name, attrs.at[index].name)) {
                *error = (struct syntax_error){
                    TEXT("syntax-duplicate-attr"),
                    format("attribute `{}` appears twice in `{}`", attrs.at[index].name, owner),
                    attrs.at[index].span,
                };
                return false;
            }
        }
    }
    return true;
}
