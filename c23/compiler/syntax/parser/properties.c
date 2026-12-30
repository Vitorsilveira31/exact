// contract/syntax/src/parser/properties.rs
#include "../syntax.h"

static bool parser_property_line(struct parser *self, const struct property_kind *kind,
                                 struct property_line *out, struct syntax_error *error);
static bool parser_property_line_end(const struct parser *self);
static struct syntax_span_option properties_find_old_call(const struct expr *expr);

struct property_lines {
    const struct property_kind *kind;
    struct property_line_list lines;
};

static bool property_line_item(void *context, struct parser *p, struct syntax_error *error) {
    struct property_lines *block = context;
    struct property_line line;
    TRY(parser_property_line(p, block->kind, &line, error));
    PUSH(&block->lines, line);
    return true;
}

// properties.rs:6-37
bool parser_property_decl(struct parser *self, struct property_decl *out, struct syntax_error *error) {
    struct lexer_token token = parser_next(self);
    if (token.kind.kind != TOKEN_KIND_IDENT)
        UNREACHABLE("entered unreachable code");
    struct slice word = token.kind.ident;
    struct property_kind kind;
    if (slice_is(word, "always")) {
        kind = (struct property_kind){.kind = PROPERTY_KIND_ALWAYS};
    } else if (slice_is(word, "after") && parser_at_ident(self, TEXT("clock"))) {
        parser_next(self);
        kind = (struct property_kind){.kind = PROPERTY_KIND_CLOCK};
    } else if (slice_is(word, "after")) {
        struct slice action;
        TRY(parser_str_lit(self, TEXT("the action's name"), &action, error));
        kind = (struct property_kind){.kind = PROPERTY_KIND_AFTER, .after = action};
    } else if (slice_is(word, "never")) {
        struct syntax_span refuses;
        TRY(parser_expect_word(self, TEXT("refuses"), &refuses, error));
        kind = (struct property_kind){.kind = PROPERTY_KIND_NEVER_REFUSES};
    } else {
        UNREACHABLE("entered unreachable code");
    }
    struct slice name;
    TRY(parser_str_lit(self, TEXT("the property's name"), &name, error));
    TRY(parser_eat_block_colon_newline(self, error));
    struct property_lines block = {&kind, {}};
    if (kind.kind != PROPERTY_KIND_NEVER_REFUSES)
        TRY(parser_block(self, property_line_item, &block, error));
    *out = (struct property_decl){token.span, kind, name, block.lines};
    return true;
}

// properties.rs:39-156
static bool parser_property_line(struct parser *self, const struct property_kind *kind,
                                 struct property_line *out, struct syntax_error *error) {
    struct syntax_span span = parser_peek(self)->span;
    bool after = kind->kind == PROPERTY_KIND_AFTER || kind->kind == PROPERTY_KIND_CLOCK;
    struct property_form form;
    if (parser_at_ident(self, TEXT("expect"))) {
        parser_next(self);
        if (parser_at_ident(self, TEXT("state"))) {
            parser_next(self);
            struct slice_syntax_span_pair state;
            TRY(parser_ident(self, &state, error));
            if (parser_at_punct(self, TEXT(".")) || parser_at_punct(self, TEXT("[")))
                return parser_err(
                    self, TEXT("syntax-property-name"),
                    TEXT("a property names a state or a derive by its bare name; fields are stage 2"), error);
            struct property_test test;
            if (parser_eat_punct(self, TEXT("=="))) {
                if (parser_at_ident(self, TEXT("old")) || parser_at_ident(self, TEXT("not"))) {
                    if (!after)
                        return parser_err(self, TEXT("syntax-property-old"),
                                          TEXT("`old` is admitted only inside `after`"), error);
                    if (parser_at_ident(self, TEXT("not"))) {
                        parser_next(self);
                        struct syntax_span old;
                        TRY(parser_expect_word(self, TEXT("old"), &old, error));
                        test = (struct property_test){.kind = PROPERTY_TEST_NOT_OLD};
                    } else {
                        parser_next(self);
                        if (parser_eat_punct(self, TEXT("+"))) {
                            double add;
                            TRY(parser_step_number(self, TEXT("a number after `old +`"), &add, error));
                            test = (struct property_test){.kind = PROPERTY_TEST_ADD, .add = add};
                        } else if (parser_eat_punct(self, TEXT("-"))) {
                            double subtract;
                            TRY(parser_step_number(self, TEXT("a number after `old -`"), &subtract, error));
                            test =
                                (struct property_test){.kind = PROPERTY_TEST_SUBTRACT, .subtract = subtract};
                        } else {
                            test = (struct property_test){.kind = PROPERTY_TEST_OLD};
                        }
                    }
                } else {
                    struct property_value value;
                    TRY(parser_property_value(self, false, &value, error));
                    test = (struct property_test){.kind = PROPERTY_TEST_EQUAL, .equal = value};
                }
            } else if (parser_at_ident(self, TEXT("in"))) {
                parser_next(self);
                struct property_value_list values = {};
                while (!parser_property_line_end(self)) {
                    struct property_value value;
                    TRY(parser_property_value(self, true, &value, error));
                    PUSH(&values, value);
                }
                test = (struct property_test){.kind = PROPERTY_TEST_IN, .in = values};
            } else if (parser_eat_punct(self, TEXT(">="))) {
                double bound;
                TRY(parser_step_number(self, TEXT("a lower bound"), &bound, error));
                test = (struct property_test){.kind = PROPERTY_TEST_AT_LEAST, .at_least = bound};
            } else if (parser_eat_punct(self, TEXT("<="))) {
                double bound;
                TRY(parser_step_number(self, TEXT("an upper bound"), &bound, error));
                test = (struct property_test){.kind = PROPERTY_TEST_AT_MOST, .at_most = bound};
            } else if (parser_at_ident(self, TEXT("whole"))) {
                parser_next(self);
                test = (struct property_test){.kind = PROPERTY_TEST_WHOLE};
            } else if (parser_at_ident(self, TEXT("stays"))) {
                if (after)
                    return parser_err(self, TEXT("syntax-property-stays"),
                                      TEXT("`stays` is admitted only inside `always`"), error);
                parser_next(self);
                struct property_value value;
                TRY(parser_property_value(self, false, &value, error));
                test = (struct property_test){.kind = PROPERTY_TEST_STAYS, .stays = value};
            } else {
                return parser_err(self, TEXT("syntax-property-form"),
                                  TEXT("a property tests `==`, `in`, `>=`, `<=`, `whole`, or `stays`"),
                                  error);
            }
            form = (struct property_form){.kind = PROPERTY_FORM_HOLD, .hold = {state.first, test}};
        } else {
            struct expr expr;
            TRY(parser_expr(self, &expr, error));
            if (!after) {
                struct syntax_span_option old = properties_find_old_call(&expr);
                if (old.some) {
                    *error = (struct syntax_error){TEXT("syntax-property-old"),
                                                   TEXT("`old` is admitted only inside `after`"), old.value};
                    return false;
                }
            }
            form = (struct property_form){.kind = PROPERTY_FORM_EXPR, .expr = expr};
        }
    } else {
        if (!after)
            return parser_err(
                self, TEXT("syntax-property-frame"),
                TEXT("frame lines are admitted only inside `after`; `always` takes `expect state` lines"),
                error);
        struct slice_syntax_span_pair word;
        TRY(parser_ident(self, &word, error));
        if (slice_is(word.first, "only")) {
            struct syntax_span only;
            TRY(parser_expect_word(self, TEXT("writes"), &only, error));
            struct slice_list names = {};
            while (!parser_property_line_end(self)) {
                struct slice_syntax_span_pair id;
                TRY(parser_ident(self, &id, error));
                PUSH(&names, id.first);
            }
            form = (struct property_form){.kind = PROPERTY_FORM_ONLY_WRITES, .only_writes = names};
        } else if (slice_is(word.first, "writes")) {
            struct syntax_span none;
            TRY(parser_expect_word(self, TEXT("none"), &none, error));
            form = (struct property_form){.kind = PROPERTY_FORM_ONLY_WRITES};
        } else if (slice_is(word.first, "command")) {
            struct slice_syntax_span_pair command;
            TRY(parser_ident(self, &command, error));
            struct property_value_list args = {};
            while (!parser_property_line_end(self)) {
                struct property_value value;
                TRY(parser_property_value(self, false, &value, error));
                PUSH(&args, value);
            }
            form = (struct property_form){.kind = PROPERTY_FORM_COMMAND, .command = {command.first, args}};
        } else {
            *error = (struct syntax_error){
                TEXT("syntax-property-form"),
                TEXT("a property takes `expect state`, `only writes`, `writes none`, or `command`"), span};
            return false;
        }
    }
    TRY(parser_newline(self, error));
    *out = (struct property_line){span, form};
    return true;
}

// properties.rs:158-163
static bool parser_property_line_end(const struct parser *self) {
    enum token_kind_kind kind = parser_peek_kind(self)->kind;
    return kind == TOKEN_KIND_NEWLINE || kind == TOKEN_KIND_DEDENT || kind == TOKEN_KIND_EOF;
}

// properties.rs:165-185
bool parser_property_value(struct parser *self, bool membership, struct property_value *out,
                           struct syntax_error *error) {
    if (parser_at_punct(self, TEXT("-")) || parser_peek_kind(self)->kind == TOKEN_KIND_NUMBER) {
        double number;
        TRY(parser_step_number(self, TEXT("a test value"), &number, error));
        *out = (struct property_value){.kind = PROPERTY_VALUE_NUMBER, .number = number};
        return true;
    }
    struct lexer_token token = parser_next(self);
    bool word = token.kind.kind == TOKEN_KIND_IDENT;
    if (token.kind.kind == TOKEN_KIND_STR) {
        *out = (struct property_value){.kind = PROPERTY_VALUE_STRING, .string = token.kind.str};
    } else if (word && slice_in(token.kind.ident, "true", "false")) {
        *out =
            (struct property_value){.kind = PROPERTY_VALUE_BOOL, .bool_ = slice_is(token.kind.ident, "true")};
    } else if (word && slice_is(token.kind.ident, "none")) {
        *out = (struct property_value){.kind = PROPERTY_VALUE_NONE};
    } else if (word && membership && slice_is(token.kind.ident, "some")) {
        *out = (struct property_value){.kind = PROPERTY_VALUE_SOME};
    } else if (token.kind.kind == TOKEN_KIND_PUNCT && slice_is(token.kind.punct, "[")) {
        struct syntax_span close;
        TRY(parser_expect_punct(self, TEXT("]"), &close, error));
        *out = (struct property_value){.kind = PROPERTY_VALUE_EMPTY_LIST};
    } else {
        *error = (struct syntax_error){
            TEXT("syntax-property-value"),
            TEXT("a property value is a number, string, bool, `none`, or `[]`; `in` also admits `some`"),
            token.span};
        return false;
    }
    return true;
}

// properties.rs:187-192
bool parser_requires_clause(struct parser *self, struct requires_clause *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("requires"), &span, error));
    struct expr expr;
    TRY(parser_expr(self, &expr, error));
    TRY(parser_newline(self, error));
    *out = (struct requires_clause){expr, span};
    return true;
}

struct action_body {
    struct syntax_span action;
    struct requires_clause_list requires;
    struct stmt_list body;
};

static bool action_body_item(void *context, struct parser *p, struct syntax_error *error) {
    struct action_body *block = context;
    bool clause = !block->body.count && parser_at_ident(p, TEXT("requires"));
    if (clause) {
        const struct token_kind *next = parser_peek2(p);
        clause = !(next->kind == TOKEN_KIND_PUNCT && slice_in(next->punct, "=", "("));
    }
    if (clause) {
        struct requires_clause requirement;
        TRY(parser_requires_clause(p, &requirement, error));
        PUSH(&block->requires, requirement);
    } else {
        struct stmt statement;
        TRY(parser_stmt(p, block->action, &statement, error));
        PUSH(&block->body, statement);
    }
    return true;
}

// properties.rs:194-209
bool parser_action_body(struct parser *self, struct syntax_span action,
                        struct requires_clause_list_stmt_list_pair *out, struct syntax_error *error) {
    struct action_body block = {action, {}, {}};
    TRY(parser_block_or_brace(self, action_body_item, &block, error));
    *out = (struct requires_clause_list_stmt_list_pair){block.requires, block.body};
    return true;
}

// properties.rs:212-219
static struct syntax_span_option properties_find_old_call(const struct expr *expr) {
    if (expr->kind == EXPR_CALL && slice_is(expr->call.name, "old"))
        return (struct syntax_span_option){true, expr->call.span};
    struct expr_ref_list operands = expr_operands(expr);
    EACH (operand, operands) {
        struct syntax_span_option found = properties_find_old_call(*operand);
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}
