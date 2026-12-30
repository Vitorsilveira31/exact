// contract/syntax/src/parser/view.rs
#include "../syntax.h"

static bool parser_element_head(struct parser *self, struct slice word, struct syntax_span span,
                                struct element_head *out, struct syntax_error *error);

// view.rs:270-281
bool parser_node_match_head(struct parser *self, struct expr *out, struct syntax_error *error) {
    parser_bump(self);
    TRY(parser_expr(self, out, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `match ... { ... }` view blocks were retired in Contract Slate v1: write "
                 "`match expr:` with indented arms"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    return true;
}

// view.rs:285-290
bool parser_node_match_case(struct parser *self, struct syntax_span span,
                            struct match_pattern_ast_node_list_syntax_span_triple_list *cases,
                            struct syntax_error *error) {
    struct match_pattern_syntax_span_pair read = {};
    TRY(parser_match_case(self, span, &read, error));
    TRY(parser_case_end(self, &read.first, TEXT("elements"), error));
    PUSH(cases, {read.first, {}, read.second});
    return true;
}

// The body of a disabled `case`, read and dropped.
static bool discard_case_body(void *context, struct parser *p, struct ast_node_list *out,
                              struct syntax_error *error) {
    const struct syntax_span *span = context;
    struct match_pattern_ast_node_list_syntax_span_triple_list cases = {};
    TRY(parser_node_match_case(p, *span, &cases, error));
    return parser_view_block(p, out, error);
}

// view.rs:293-302
bool parser_skip_slashdash_case(struct parser *self, struct syntax_span span, struct syntax_error *error) {
    struct cst_mark_option sm = parser_mark(self);
    parser_next(self); // `/-`
    struct ast_node_list discarded = {};
    TRY(parser_discarding_ast_node_list(self, discard_case_body, &span, &discarded, error));
    parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
    return true;
}

// view.rs:305-339
bool parser_finish_node_match(struct parser *self, struct expr_option *subject,
                              struct match_pattern_ast_node_list_syntax_span_triple_list cases,
                              struct syntax_span span, struct ast_node_list *out,
                              struct syntax_error *error) {
    struct cases_ast_node_list written = {};
    TRY(parser_match_cases_ast_node_list(cases, (struct ast_node_list_option){true, {}}, span, &written,
                                         error));
    struct expr_option taken = TAKE(subject);
    if (!taken.some)
        UNREACHABLE("match subject");
    parser_record_extent(self, span);
    struct ast_node node = {};
    if (written.kind == CASES_AST_NODE_LIST_OPTION) {
        node = (struct ast_node){.kind = AST_NODE_MATCH,
                                 .match = {.tag = 0,
                                           .subject = taken.value,
                                           .some = written.option.some,
                                           .none = written.option.none,
                                           .span = span}};
    } else {
        struct view_match_arm_list arms = {};
        EACH (c, written.listed)
            PUSH(&arms, {c->first, c->second, c->third});
        node = (struct ast_node){
            .kind = AST_NODE_MATCH_ARMS,
            .match_arms = {.tag = 0, .subject = taken.value, .outcome = nullptr, .arms = arms, .span = span}};
    }
    PUSH(out, node);
    return true;
}

// view.rs:344-367
bool parser_case_end(struct parser *self, const struct match_pattern *pattern, struct slice what,
                     struct syntax_error *error) {
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` match arms were retired in Contract Slate v1: write `Pattern:` "
                 "with an indented body"),
            error);
    parser_eat_block_colon(self);
    if (!parser_at_punct(self, TEXT("=>")))
        return parser_newline(self, error);
    struct slice inline_form = slice_is(what, "statements")
                                   ? TEXT("`x = match subject { case some(v) => v, case none => 0 }`")
                                   : TEXT("`text (match subject { case some(v) => v, case none => \"\" })`");
    return parser_err(
        self, TEXT("syntax-case-arrow"),
        format("a block `match` takes no `=>`: end the line at `case {}` and write its {} on the "
               "indented lines under it; `=>` is the inline `match`'s, which is a value: {}",
               match_pattern_text(pattern), what, inline_form),
        error);
}

// view.rs:369-402
bool parser_node_use(struct parser *self, struct slice word, struct syntax_span span,
                     struct ast_node_list *out, struct syntax_error *error) {
    parser_bump(self);
    struct syntax_span paren = {};
    TRY(parser_expect_punct(self, TEXT("("), &paren, error));
    struct ast_attr_list args = {};
    TRY(parser_parse_component_call_args(self, &args, error));
    struct expr_option key = {};
    TRY(parser_view_key(self, &key, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(self, TEXT("syntax-legacy-brace-block"),
                          TEXT("braced `{ ... }` component children were retired in Contract Slate v1: use a "
                               "trailing `:` and indented children"),
                          error);
    TRY(parser_eat_block_colon_newline(self, error));
    struct ast_node_list children = {};
    TRY(parser_view_block(self, &children, error));
    parser_record_extent(self, span);
    struct ast_node call = {.kind = AST_NODE_USE,
                            .use = {.name = word, .args = args, .children = children, .span = span}};
    if (!key.some) {
        PUSH(out, call);
        return true;
    }
    struct expr_list items = {};
    PUSH(&items, ((struct expr){.kind = EXPR_BOOL, .bool_ = {.value = true, .span = span}}));
    struct ast_node_list body = {};
    PUSH(&body, call);
    struct ast_node each = {.kind = AST_NODE_EACH,
                            .each = {.tag = 0,
                                     .var = AST_NODE_USE_BINDER,
                                     .index = {},
                                     .list = {.kind = EXPR_LIST, .list = {.items = items, .span = span}},
                                     .key = key.value,
                                     .body = body,
                                     .span = span}};
    PUSH(out, each);
    return true;
}

// view.rs:405-461
static bool parser_element_head(struct parser *self, struct slice word, struct syntax_span span,
                                struct element_head *out, struct syntax_error *error) {
    parser_bump(self);
    struct expr_list positional = {};
    struct ast_attr_list attrs = {};
    struct syntax_span head_span = {};
    TRY(parser_eat_tag_hash_id(self, span, &attrs, &head_span, error));
    bool paren_touching = parser_at_punct(self, TEXT("(")) && parser_peek(self)->span.line == head_span.line
                          && parser_peek(self)->span.col == head_span.end_col;
    if (paren_touching)
        TRY(parser_parse_paren_element_args(self, word, &positional, &attrs, error));
    else if (!parser_at_punct(self, TEXT(":")))
        TRY(parser_attr_line(self, &positional, &attrs, false,
                             (struct slice_syntax_span_pair_option){true, {word, span}}, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` element bodies were retired in Contract Slate v1: use a trailing "
                 "`:` and indented children"),
            error);
    TRY(parser_eat_block_colon_newline(self, error));
    bool indented = parser_peek_kind(self)->kind == TOKEN_KIND_INDENT;
    if (indented) {
        parser_bump(self);
        while (parser_at_continuation(self) || parser_at_part(self) || parser_at_state(self)
               || parser_at_media(self)) {
            if (parser_at_media(self)) {
                name_spans_vnext_mut(&self->names)->element_media = true;
                TRY(parser_parse_media_style_block(self, format("`{}`", word), true, true, &attrs, error));
                if (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE)
                    parser_next(self);
                continue;
            }
            if (parser_at_part(self)) {
                TRY(parser_part(self, format("`{}`", word), false, &attrs, error));
                continue;
            }
            if (parser_at_state(self)) {
                TRY(parser_state_part(self, format("`{}`", word), false, &attrs, error));
                continue;
            }
            TRY(parser_attr_line(self, &positional, &attrs, true,
                                 (struct slice_syntax_span_pair_option){true, {word, span}}, error));
            if (parser_at_punct(self, TEXT(":")))
                return parser_err(self, TEXT("syntax-expected-newline"),
                                  format("expected end of line, found `:`; {}", ATTRIBUTE_LINES), error);
            TRY(parser_newline(self, error));
        }
    }
    *out = (struct element_head){positional, attrs, paren_touching, indented};
    return true;
}

// view.rs:464-480
bool parser_node_element(struct parser *self, struct slice word, struct syntax_span span,
                         struct ast_node_list *out, struct syntax_error *error) {
    struct element_head head = {};
    TRY(parser_element_head(self, word, span, &head, error));
    struct ast_node_list children = {};
    if (head.indented)
        TRY(parser_view_rest(self, &children, error));
    return parser_finalize_element(self, word, head.paren_touching, span, head.positional, head.attrs,
                                   &children, out, error);
}

// view.rs:487-522
bool view_heading_tag(struct slice word, struct syntax_span span, struct ast_attr_list *attrs,
                      struct slice *out, struct syntax_error *error) {
    static const struct slice HEADINGS[] = {TEXT("h1"), TEXT("h2"), TEXT("h3"),
                                            TEXT("h4"), TEXT("h5"), TEXT("h6")};
    double level = 0;
    for (uint32_t i = 0; i < sizeof HEADINGS / sizeof *HEADINGS; i++)
        if (slice_equal(word, HEADINGS[i]))
            level = i + 1;
    if (level == 0) {
        *out = word;
        return true;
    }
    const struct ast_attr *found = nullptr;
    EACH (a, *attrs)
        if (slice_in(a->name, "role", "aria-level")) {
            found = a;
            break;
        }
    if (found) {
        *error = (struct syntax_error){
            TEXT("syntax-heading-level"),
            format("an `{}` is a heading of level {}: drop its `{}`, or write `text … role=\"heading\" "
                   "aria-level=…` for a level the app computes",
                   word, level, found->name),
            found->span};
        return false;
    }
    PUSH(attrs,
         ((struct ast_attr){.name = TEXT("role"),
                            .value = {.kind = EXPR_STR, .str = {.text = TEXT("heading"), .span = span}},
                            .span = span,
                            .written = true}));
    PUSH(attrs, ((struct ast_attr){.name = TEXT("aria-level"),
                                   .value = {.kind = EXPR_NUMBER, .number = {.value = level, .span = span}},
                                   .span = span,
                                   .written = true}));
    *out = TEXT("text");
    return true;
}
