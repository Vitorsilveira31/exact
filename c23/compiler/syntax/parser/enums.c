// contract/syntax/src/parser/enums.rs
#include "../syntax.h"

static bool parser_id_type_args(struct parser *self, struct slice_id_carrier_pair *out,
                                struct syntax_error *error);
static bool parser_parse_match_pattern(struct parser *self, struct syntax_span arm_span,
                                       struct syntax_span owner, struct match_pattern *out,
                                       struct syntax_error *error);
static bool parser_braced_match_pattern(struct parser *self, struct syntax_span owner,
                                        struct match_pattern_syntax_span_pair *out,
                                        struct syntax_error *error);
static struct match_pattern enums_option_pattern(struct slice variant, struct slice_list bindings);
static struct slice enums_expected_case(struct slice found);

// enums.rs:9-12
bool parser_id_type(struct parser *self, struct syntax_span span, struct type_expr *out,
                    struct syntax_error *error) {
    struct slice_id_carrier_pair args;
    TRY(parser_id_type_args(self, &args, error));
    *out = (struct type_expr){.kind = TYPE_EXPR_ID, .id = {args.first, args.second, span}};
    return true;
}

// enums.rs:15-28
bool parser_parse_id_expr(struct parser *self, struct syntax_span span, struct expr *out,
                          struct syntax_error *error) {
    struct slice_id_carrier_pair args;
    TRY(parser_id_type_args(self, &args, error));
    struct syntax_span skipped;
    TRY(parser_expect_punct(self, TEXT("("), &skipped, error));
    struct expr value;
    TRY(parser_expr(self, &value, error));
    size_t below = self->last;
    TRY(parser_expect_punct(self, TEXT(")"), &skipped, error));
    TRY(parser_built(self, below, span, error));
    *out = (struct expr){.kind = EXPR_PARSE_ID, .parse_id = {args.first, args.second, BOX(value), span}};
    return true;
}

// enums.rs:31-54
// `<Entity>` or `<Entity, string|number>`.
static bool parser_id_type_args(struct parser *self, struct slice_id_carrier_pair *out,
                                struct syntax_error *error) {
    struct syntax_span skipped;
    TRY(parser_expect_punct(self, TEXT("<"), &skipped, error));
    struct slice_syntax_span_pair entity;
    TRY(parser_ident(self, &entity, error));
    enum id_carrier carrier = ID_CARRIER_STRING;
    if (parser_eat_punct(self, TEXT(","))) {
        struct slice_syntax_span_pair word;
        TRY(parser_ident(self, &word, error));
        if (slice_is(word.first, "number")) {
            carrier = ID_CARRIER_NUMBER;
        } else if (!slice_is(word.first, "string")) {
            *error = (struct syntax_error){
                TEXT("syntax-id-carrier"),
                format("`Id` carrier must be `string` or `number`, found `{}`", word.first),
                word.second,
            };
            return false;
        }
    }
    TRY(parser_expect_punct(self, TEXT(">"), &skipped, error));
    *out = (struct slice_id_carrier_pair){entity.first, carrier};
    return true;
}

// enums.rs:57-63
// One case of an indented `match`: `[case] pattern`, and where it starts.
bool parser_match_case(struct parser *self, struct syntax_span owner,
                       struct match_pattern_syntax_span_pair *out, struct syntax_error *error) {
    struct syntax_span span = parser_peek(self)->span;
    if (parser_at_ident(self, TEXT("case")))
        parser_next(self);
    struct match_pattern pattern;
    TRY(parser_parse_match_pattern(self, span, owner, &pattern, error));
    *out = (struct match_pattern_syntax_span_pair){pattern, span};
    return true;
}

// enums.rs:68-146
// Parse a single multi-arm match pattern after `case` has been consumed: `_`, `some(x)`, `none`,
// `"a" | "b"`, or `[Enum.]Variant[(a, b)]`. `owner` is the `match`, which holds the place of the
// name `some(x)` binds.
static bool parser_parse_match_pattern(struct parser *self, struct syntax_span arm_span,
                                       struct syntax_span owner, struct match_pattern *out,
                                       struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("_"))) {
        parser_next(self);
        *out = (struct match_pattern){.kind = MATCH_PATTERN_WILDCARD};
        return true;
    }
    if (parser_peek_kind(self)->kind == TOKEN_KIND_STR) {
        struct slice_list lits = {};
        for (;;) {
            struct lexer_token tok = parser_next(self);
            if (tok.kind.kind != TOKEN_KIND_STR) {
                struct slice found = parser_describe(&tok.kind);
                return parser_err(self, TEXT("syntax-enum-match"),
                                  format("expected a string literal pattern, found {}", found), error);
            }
            struct slice s = tok.kind.str;
            if (slice_list_has(lits, s))
                return parser_duplicate(TEXT("match pattern"), s, tok.span, arm_span, error);
            PUSH(&lits, s);
            if (!parser_eat_punct(self, TEXT("|")))
                break;
        }
        *out = (struct match_pattern){.kind = MATCH_PATTERN_STR_LITS, .str_lits = lits};
        return true;
    }
    if (parser_at_ident(self, TEXT("some"))) {
        parser_next(self);
        struct syntax_span skipped;
        TRY(parser_expect_punct(self, TEXT("("), &skipped, error));
        struct slice var;
        TRY(parser_named_ident(self, owner, &var, error));
        TRY(parser_expect_punct(self, TEXT(")"), &skipped, error));
        *out = enums_option_pattern(TEXT("some"), LIST_OF(struct slice_list, var));
        return true;
    }
    if (parser_at_ident(self, TEXT("none"))) {
        parser_next(self);
        *out = enums_option_pattern(TEXT("none"), (struct slice_list){});
        return true;
    }
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind != TOKEN_KIND_IDENT || names_is_reserved(kind->ident))
        return parser_err(self, TEXT("syntax-expected"), enums_expected_case(parser_describe(kind)), error);
    struct slice_syntax_span_pair first;
    TRY(parser_ident(self, &first, error));
    struct slice_option qualifier = {};
    struct slice variant = first.first;
    if (parser_eat_punct(self, TEXT("."))) {
        struct slice_syntax_span_pair second;
        TRY(parser_ident(self, &second, error));
        qualifier = (struct slice_option){true, first.first};
        variant = second.first;
    }
    if (!variant.length || !is_ascii_upper((unsigned char)variant.at[0])) {
        *error = (struct syntax_error){
            TEXT("syntax-enum-match"),
            enums_expected_case(format("`{}`", variant)),
            first.second,
        };
        return false;
    }
    struct slice_list bindings = {};
    if (parser_eat_punct(self, TEXT("("))) {
        while (!parser_at_punct(self, TEXT(")"))) {
            struct slice_syntax_span_pair binding;
            TRY(parser_ident(self, &binding, error));
            if (!slice_is(binding.first, "_") && slice_list_has(bindings, binding.first))
                return parser_duplicate(TEXT("match binding"), binding.first, binding.second, arm_span,
                                        error);
            PUSH(&bindings, binding.first);
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
        struct syntax_span skipped;
        TRY(parser_expect_punct(self, TEXT(")"), &skipped, error));
    }
    *out = (struct match_pattern){
        .kind = MATCH_PATTERN_VARIANT,
        .variant = {qualifier, variant, bindings},
    };
    return true;
}

// enums.rs:148-162
static bool parser_braced_match_pattern(struct parser *self, struct syntax_span owner,
                                        struct match_pattern_syntax_span_pair *out,
                                        struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("else"))) {
        struct syntax_span span = parser_next(self).span;
        PUSH(&self->retired,
             {TEXT("syntax-match-default"), TEXT("write `case _ =>` for the default match arm"), span});
        PUSH(&self->edits, migrate_edit_new(span, span, TEXT("case _")));
        *out = (struct match_pattern_syntax_span_pair){{.kind = MATCH_PATTERN_WILDCARD}, span};
        return true;
    }
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("case"), &span, error));
    struct match_pattern pattern;
    TRY(parser_parse_match_pattern(self, span, owner, &pattern, error));
    *out = (struct match_pattern_syntax_span_pair){pattern, span};
    return true;
}

// Skip the layout tokens between the cases of a braced `match`.
static void enums_skip_layout(struct parser *self) {
    while (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE
           || parser_peek_kind(self)->kind == TOKEN_KIND_INDENT
           || parser_peek_kind(self)->kind == TOKEN_KIND_DEDENT)
        parser_next(self);
}

// The body of a case with a `/-` slashdash: read and parsed, then dropped. `context` is the `match`
// span.
static bool enums_skip_braced_arm(void *context, struct parser *p, struct syntax_error *error) {
    struct syntax_span owner = *(struct syntax_span *)context;
    struct match_pattern_syntax_span_pair pattern;
    TRY(parser_braced_match_pattern(p, owner, &pattern, error));
    struct syntax_span skipped;
    TRY(parser_expect_punct(p, TEXT("=>"), &skipped, error));
    parser_skip_newlines(p);
    struct expr body;
    TRY(parser_expr(p, &body, error));
    parser_skip_newlines(p);
    parser_eat_punct(p, TEXT(","));
    return true;
}

// enums.rs:165-228
// Parse `{ case <pattern> => expr, … }` after `{` has been consumed.
bool parser_braced_match_expr(struct parser *self, struct expr subject, size_t below, struct syntax_span span,
                              struct expr *out, struct syntax_error *error) {
    struct match_pattern_expr_syntax_span_triple_list arms = {};
    for (;;) {
        enums_skip_layout(self);
        if (parser_eat_punct(self, TEXT("}")))
            break;
        if (parser_at_slashdash(self)) {
            struct cst_mark_option mark = parser_mark(self);
            parser_next(self);
            TRY(parser_discarding_unit(self, enums_skip_braced_arm, &span, error));
            parser_finish(self, mark, SYNTAX_KIND_SLASHDASH_ITEM);
            continue;
        }
        struct match_pattern_syntax_span_pair written;
        TRY(parser_braced_match_pattern(self, span, &written, error));
        struct syntax_span skipped;
        TRY(parser_expect_punct(self, TEXT("=>"), &skipped, error));
        parser_skip_newlines(self);
        struct expr body;
        TRY(parser_expr(self, &body, error));
        if (self->last > below)
            below = self->last;
        PUSH(&arms, {written.first, body, written.second});
        parser_skip_newlines(self);
        bool comma = parser_eat_punct(self, TEXT(","));
        enums_skip_layout(self);
        if (!comma && !parser_at_punct(self, TEXT("}")) && !parser_at_ident(self, TEXT("case"))
            && !parser_at_ident(self, TEXT("else")) && !parser_at_slashdash(self)) {
            struct slice found = parser_describe(parser_peek_kind(self));
            return parser_err(self, TEXT("syntax-expected"),
                              format("expected `,` or `}}` after a `match` case, found {}", found), error);
        }
    }
    TRY(parser_built(self, below, span, error));
    return parser_match_value(subject, arms, span, out, error);
}

// The cases of an option that a `match` has seen so far.
struct enums_option_state {
    // A `_` has come, so every later case is unreachable.
    bool rest;
    bool some_seen, none_seen;
    struct syntax_span some_at, none_at;
};

// enums.rs:232-314
// Whether a case names `some` or `none`, the two cases of an option.
static bool enums_is_option_pattern(const struct match_pattern *pattern) {
    struct slice_option name = match_pattern_variant_name(pattern);
    return name.some && slice_in(name.value, "some", "none");
}

static bool enums_no_cases(struct syntax_span span, struct syntax_error *error) {
    *error =
        (struct syntax_error){TEXT("syntax-enum-match"), TEXT("`match` must have at least one case"), span};
    return false;
}

// Classify one case of a `match` on an option. `is_some` tells whether it fills the `some` case,
// and `var` names the bound value of that case.
static bool enums_option_arm(const struct match_pattern *pattern, struct syntax_span at,
                             struct enums_option_state *state, bool *is_some, struct slice *var,
                             struct syntax_error *error) {
    if (state->rest) {
        *error = (struct syntax_error){TEXT("type-match-unreachable"),
                                       TEXT("match arm is unreachable after wildcard `_`"), at};
        return false;
    }
    struct slice_option name = match_pattern_variant_name(pattern);
    if (name.some && slice_is(name.value, "some")) {
        if (state->some_seen)
            return parser_duplicate(TEXT("match arm"), TEXT("some"), at, state->some_at, error);
        state->some_seen = true;
        state->some_at = at;
        *is_some = true;
        struct slice *bound = LAST(pattern->variant.bindings);
        if (!bound)
            UNREACHABLE("some(x) binds one name");
        *var = *bound;
        return true;
    }
    if (name.some && slice_is(name.value, "none")) {
        if (state->none_seen)
            return parser_duplicate(TEXT("match arm"), TEXT("none"), at, state->none_at, error);
        state->none_seen = true;
        state->none_at = at;
        *is_some = false;
        return true;
    }
    if (pattern->kind != MATCH_PATTERN_WILDCARD) {
        *error = (struct syntax_error){
            TEXT("syntax-expected"),
            format("this `match` reads an option, whose cases are `some(x)`, `none` and `_`, found `{}`",
                   match_pattern_text(pattern)),
            at,
        };
        return false;
    }
    state->rest = true;
    if (!state->some_seen) {
        state->some_seen = true;
        *is_some = true;
        *var = TEXT("@_"); // Keeps this name out of source scope, so a following `?.` reads the whole match.
        return true;
    }
    if (!state->none_seen) {
        state->none_seen = true;
        *is_some = false;
        return true;
    }
    *error = (struct syntax_error){
        TEXT("type-match-unreachable"),
        TEXT("`some(x)` and `none` are every case of an option, so `_` never runs"),
        at,
    };
    return false;
}

static bool enums_missing_case(struct slice which, struct syntax_span span, struct syntax_error *error) {
    *error = (struct syntax_error){
        TEXT("contract-match-arms"),
        format("`match` on an option needs `case {}`, or `case _` for the rest", which),
        span,
    };
    return false;
}

// Whether the cases of an option are all written, or `none` comes from `without_none`.
static bool enums_option_complete(const struct enums_option_state *state, bool has_none,
                                  struct syntax_span span, struct syntax_error *error) {
    if (!state->some_seen)
        return enums_missing_case(TEXT("some(x)"), span, error);
    if (!state->none_seen && !has_none)
        return enums_missing_case(TEXT("none"), span, error);
    return true;
}

// enums.rs:232-314
bool parser_match_cases_ast_node_list(struct match_pattern_ast_node_list_syntax_span_triple_list written,
                                      struct ast_node_list_option without_none, struct syntax_span span,
                                      struct cases_ast_node_list *out, struct syntax_error *error) {
    if (!written.count)
        return enums_no_cases(span, error);
    bool option = false;
    EACH (e, written)
        option |= enums_is_option_pattern(&e->first);
    if (!option) {
        *out = (struct cases_ast_node_list){.kind = CASES_AST_NODE_LIST_LISTED, .listed = written};
        return true;
    }
    struct enums_option_state state = {};
    struct slice_ast_node_list_pair some = {};
    struct ast_node_list none = {};
    EACH (e, written) {
        bool is_some;
        struct slice var;
        TRY(enums_option_arm(&e->first, e->third, &state, &is_some, &var, error));
        if (is_some)
            some = (struct slice_ast_node_list_pair){var, e->second};
        else
            none = e->second;
    }
    TRY(enums_option_complete(&state, without_none.some, span, error));
    if (!state.none_seen)
        none = without_none.value;
    *out = (struct cases_ast_node_list){.kind = CASES_AST_NODE_LIST_OPTION, .option = {some, none}};
    return true;
}

// enums.rs:232-314
bool parser_match_cases_expr(struct match_pattern_expr_syntax_span_triple_list written,
                             struct expr_option without_none, struct syntax_span span, struct cases_expr *out,
                             struct syntax_error *error) {
    if (!written.count)
        return enums_no_cases(span, error);
    bool option = false;
    EACH (e, written)
        option |= enums_is_option_pattern(&e->first);
    if (!option) {
        *out = (struct cases_expr){.kind = CASES_EXPR_LISTED, .listed = written};
        return true;
    }
    struct enums_option_state state = {};
    struct slice_expr_pair some = {};
    struct expr none = {};
    EACH (e, written) {
        bool is_some;
        struct slice var;
        TRY(enums_option_arm(&e->first, e->third, &state, &is_some, &var, error));
        if (is_some)
            some = (struct slice_expr_pair){var, e->second};
        else
            none = e->second;
    }
    TRY(enums_option_complete(&state, without_none.some, span, error));
    if (!state.none_seen)
        none = without_none.value;
    *out = (struct cases_expr){.kind = CASES_EXPR_OPTION, .option = {some, none}};
    return true;
}

// enums.rs:232-314
bool parser_match_cases_stmt_list(struct match_pattern_stmt_list_syntax_span_triple_list written,
                                  struct stmt_list_option without_none, struct syntax_span span,
                                  struct cases_stmt_list *out, struct syntax_error *error) {
    if (!written.count)
        return enums_no_cases(span, error);
    bool option = false;
    EACH (e, written)
        option |= enums_is_option_pattern(&e->first);
    if (!option) {
        *out = (struct cases_stmt_list){.kind = CASES_STMT_LIST_LISTED, .listed = written};
        return true;
    }
    struct enums_option_state state = {};
    struct slice_stmt_list_pair some = {};
    struct stmt_list none = {};
    EACH (e, written) {
        bool is_some;
        struct slice var;
        TRY(enums_option_arm(&e->first, e->third, &state, &is_some, &var, error));
        if (is_some)
            some = (struct slice_stmt_list_pair){var, e->second};
        else
            none = e->second;
    }
    TRY(enums_option_complete(&state, without_none.some, span, error));
    if (!state.none_seen)
        none = without_none.value;
    *out = (struct cases_stmt_list){.kind = CASES_STMT_LIST_OPTION, .option = {some, none}};
    return true;
}

// enums.rs:317-341
// Build the same expression for braced and indented cases.
bool parser_match_value(struct expr subject, struct match_pattern_expr_syntax_span_triple_list written,
                        struct syntax_span span, struct expr *out, struct syntax_error *error) {
    struct cases_expr cases;
    TRY(parser_match_cases_expr(written, (struct expr_option){}, span, &cases, error));
    if (cases.kind == CASES_EXPR_OPTION) {
        *out = (struct expr){.kind = EXPR_MATCH,
                             .match = {.subject = BOX(subject),
                                       .var = cases.option.some.first,
                                       .some = BOX(cases.option.some.second),
                                       .none = BOX(cases.option.none),
                                       .span = span}};
        return true;
    }
    struct enum_match_arm_list arms = {};
    EACH (c, cases.listed)
        PUSH(&arms, {c->first, c->second, c->third});
    *out = (struct expr){
        .kind = EXPR_ENUM_MATCH,
        .enum_match = {.subject = BOX(subject), .outcome = nullptr, .arms = arms, .span = span}};
    return true;
}

// enums.rs:344-350
static struct match_pattern enums_option_pattern(struct slice variant, struct slice_list bindings) {
    return (struct match_pattern){
        .kind = MATCH_PATTERN_VARIANT,
        .variant = {.qualifier = {}, .variant = variant, .bindings = bindings},
    };
}

// enums.rs:352-356
static struct slice enums_expected_case(struct slice found) {
    return format("expected a `match` case, found {}: write `some(x)` or `none` for an option, a name for an "
                  "enum or a resource, a quoted string, or `_`; compare any other value with `==`",
                  found);
}
