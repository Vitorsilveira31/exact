// contract/syntax/src/parser/blocks.rs
#include "../syntax.h"

static bool parser_peek_past_newlines_is(const struct parser *self, struct slice word);
static bool parser_peek_past_newlines_slashdash_word(const struct parser *self, struct slice word);
static bool parser_stmt_if_kw(struct parser *self, struct syntax_span action, struct slice kw,
                              struct stmt *out, struct syntax_error *error);

// blocks.rs:35-47
void cst_sink_record(struct cst_sink *self, uint32_t start_raw, uint32_t end_raw, enum syntax_kind kind) {
    if (end_raw <= start_raw)
        return;
    uint32_t seq = self->seq;
    self->seq++;
    PUSH(&self->events, (struct cst_event){start_raw, end_raw, kind, seq});
}

// blocks.rs:53-61
struct cst_mark_option parser_mark(const struct parser *self) {
    if (!self->cst.some)
        return (struct cst_mark_option){};
    for (size_t i = self->pos; i < self->tokens.count; i++)
        if (self->tokens.at[i].raw_idx.some)
            return (struct cst_mark_option){true, {self->tokens.at[i].raw_idx.value}};
    return (struct cst_mark_option){};
}

// blocks.rs:65-75
void parser_finish(struct parser *self, struct cst_mark_option mark, enum syntax_kind kind) {
    if (!mark.some || !self->cst.some)
        return;
    uint32_t start = mark.value.value;
    uint32_t end = start;
    for (size_t i = self->pos; i > 0; i--) {
        if (self->tokens.at[i - 1].raw_idx.some) {
            end = self->tokens.at[i - 1].raw_idx.value + 1;
            break;
        }
    }
    cst_sink_record(&self->cst.value, start, end, kind);
}

// blocks.rs:78-82
// Sequential names survive line and column shifts during formatting (LLP 1223.000).
struct slice parser_fresh_opt_var(struct parser *self) {
    uint32_t id = self->opt_seq;
    self->opt_seq++;
    return format("{}{}", EXPR_OPT_BINDER, id);
}

// blocks.rs:86-90
void parser_skip_newlines(struct parser *self) {
    while (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE)
        parser_next(self);
}

// blocks.rs:93-99
// Look past `Newline` tokens to test whether `word` immediately follows.
static bool parser_peek_past_newlines_is(const struct parser *self, struct slice word) {
    size_t i = self->pos;
    while (i < self->tokens.count && self->tokens.at[i].kind.kind == TOKEN_KIND_NEWLINE)
        i++;
    return i < self->tokens.count && self->tokens.at[i].kind.kind == TOKEN_KIND_IDENT
           && slice_equal(self->tokens.at[i].kind.ident, word);
}

// blocks.rs:102-111
// Look past `Newline` tokens to test whether `/-` followed by `word` immediately follows.
static bool parser_peek_past_newlines_slashdash_word(const struct parser *self, struct slice word) {
    size_t i = self->pos;
    while (i < self->tokens.count && self->tokens.at[i].kind.kind == TOKEN_KIND_NEWLINE)
        i++;
    return i + 1 < self->tokens.count && self->tokens.at[i].kind.kind == TOKEN_KIND_PUNCT
           && slice_is(self->tokens.at[i].kind.punct, "/-")
           && self->tokens.at[i + 1].kind.kind == TOKEN_KIND_IDENT
           && slice_equal(self->tokens.at[i + 1].kind.ident, word);
}

// The parser's side tables, which `discarding` takes out while it runs a disabled item.
struct parser_discarded {
    struct name_spans names;
    struct syntax_span_syntax_span_pair_list expression_ranges;
    struct slice_syntax_error_migrate_edit_list_bool_tuple_list free;
    struct syntax_error_list retired;
    struct migrate_edit_list edits;
    struct migrate_edit_list_option canonical_option_edits;
    struct slice_syntax_span_bool_triple_list methods;
    struct syntax_error_list recovered;
    struct hidden_list hidden;
    uint32_t opt_seq;
};

static struct parser_discarded parser_discard_begin(struct parser *self) {
    return (struct parser_discarded){
        .names = TAKE(&self->names),
        .expression_ranges = TAKE(&self->expression_ranges),
        .free = TAKE(&self->free),
        .retired = TAKE(&self->retired),
        .edits = TAKE(&self->edits),
        .canonical_option_edits = TAKE(&self->canonical_option_edits),
        .methods = TAKE(&self->methods),
        .recovered = TAKE(&self->recovered),
        .hidden = TAKE(&self->hidden),
        .opt_seq = self->opt_seq,
    };
}

static void parser_discard_end(struct parser *self, struct parser_discarded saved) {
    self->names = saved.names;
    self->expression_ranges = saved.expression_ranges;
    self->free = saved.free;
    self->retired = saved.retired;
    self->edits = saved.edits;
    self->canonical_option_edits = saved.canonical_option_edits;
    self->methods = saved.methods;
    self->recovered = saved.recovered;
    self->hidden = saved.hidden;
    self->opt_seq = saved.opt_seq;
}

// blocks.rs:117-142
// Execute `f` while isolating every AST side-table mutation, keeping `self.cst` active so disabled
// slashdash items format losslessly (`LLP 1223.000` D3).
bool parser_discarding_assert_step(struct parser *self,
                                   bool (*f)(void *context, struct parser *, struct assert_step *out,
                                             struct syntax_error *error),
                                   void *context, struct assert_step *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_ast_attr_list(struct parser *self,
                                     bool (*f)(void *context, struct parser *, struct ast_attr_list *out,
                                               struct syntax_error *error),
                                     void *context, struct ast_attr_list *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_ast_binding(struct parser *self,
                                   bool (*f)(void *context, struct parser *, struct ast_binding *out,
                                             struct syntax_error *error),
                                   void *context, struct ast_binding *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_ast_node_list(struct parser *self,
                                     bool (*f)(void *context, struct parser *, struct ast_node_list *out,
                                               struct syntax_error *error),
                                     void *context, struct ast_node_list *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_bool(struct parser *self,
                            bool (*f)(void *context, struct parser *, bool *out, struct syntax_error *error),
                            void *context, bool *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_expr(struct parser *self,
                            bool (*f)(void *context, struct parser *, struct expr *out,
                                      struct syntax_error *error),
                            void *context, struct expr *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_match_pattern_expr_syntax_span_triple(
    struct parser *self,
    bool (*f)(void *context, struct parser *, struct match_pattern_expr_syntax_span_triple *out,
              struct syntax_error *error),
    void *context, struct match_pattern_expr_syntax_span_triple *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_match_pattern_stmt_list_syntax_span_triple(
    struct parser *self,
    bool (*f)(void *context, struct parser *, struct match_pattern_stmt_list_syntax_span_triple *out,
              struct syntax_error *error),
    void *context, struct match_pattern_stmt_list_syntax_span_triple *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_routes_line(struct parser *self,
                                   bool (*f)(void *context, struct parser *, struct routes_line *out,
                                             struct syntax_error *error),
                                   void *context, struct routes_line *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_source_line(struct parser *self,
                                   bool (*f)(void *context, struct parser *, struct source_line *out,
                                             struct syntax_error *error),
                                   void *context, struct source_line *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_stmt(struct parser *self,
                            bool (*f)(void *context, struct parser *, struct stmt *out,
                                      struct syntax_error *error),
                            void *context, struct stmt *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_syntax_ast_param(struct parser *self,
                                        bool (*f)(void *context, struct parser *,
                                                  struct syntax_ast_param *out, struct syntax_error *error),
                                        void *context, struct syntax_ast_param *out,
                                        struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_unit(struct parser *self,
                            bool (*f)(void *context, struct parser *, struct syntax_error *error),
                            void *context, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, error);
    parser_discard_end(self, saved);
    return ok;
}

// blocks.rs:117-142
bool parser_discarding_variant_decl(struct parser *self,
                                    bool (*f)(void *context, struct parser *, struct variant_decl *out,
                                              struct syntax_error *error),
                                    void *context, struct variant_decl *out, struct syntax_error *error) {
    struct parser_discarded saved = parser_discard_begin(self);
    bool ok = f(context, self, out, error);
    parser_discard_end(self, saved);
    return ok;
}

// The item callback of a block, and how many items it has read that were not disabled.
struct brace_items {
    bool (*item)(void *context, struct parser *, struct syntax_error *error);
    void *context;
    uint32_t count;
};

static bool brace_item_line(void *context, struct parser *p, struct syntax_error *error) {
    struct brace_items *items = context;
    bool ok, outer = p->disabled;
    p->disabled = parser_at_slashdash(p);
    if (p->disabled) {
        struct cst_mark_option sm = parser_mark(p);
        parser_next(p); // `/-`
        ok = parser_discarding_unit(p, items->item, items->context, error);
        if (ok)
            parser_finish(p, sm, SYNTAX_KIND_SLASHDASH_ITEM);
    } else {
        items->count++;
        ok = items->item(items->context, p, error);
    }
    p->disabled = outer;
    return ok;
}

static bool block_or_brace_items(struct parser *self, struct brace_items *items, struct syntax_error *error) {
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` blocks were retired in Contract Slate v1: use a trailing `:` and an "
                 "indented block"),
            error);
    parser_eat_block_colon(self);
    TRY(parser_newline(self, error));
    struct cst_mark_option m = parser_mark(self);
    TRY(parser_block(self, brace_item_line, items, error));
    parser_finish(self, m, SYNTAX_KIND_INDENT_BLOCK);
    return true;
}

// blocks.rs:146-173
// Parse an indented Slate block (`:` followed by newline + indented items), refusing retired Option B
// `{ ... }` block delimiters (`LLP 1248` D1, `P17`, `W5`).
bool parser_block_or_brace(struct parser *self,
                           bool (*item)(void *context, struct parser *, struct syntax_error *error),
                           void *context, struct syntax_error *error) {
    struct brace_items items = {item, context, 0};
    return block_or_brace_items(self, &items, error);
}

// blocks.rs:176-191
bool parser_required_block_or_brace(struct parser *self, struct syntax_span span, struct slice construct,
                                    bool (*item)(void *context, struct parser *, struct syntax_error *error),
                                    void *context, struct syntax_error *error) {
    struct brace_items items = {item, context, 0};
    TRY(block_or_brace_items(self, &items, error));
    if (!items.count) {
        *error = (struct syntax_error){TEXT("syntax-empty-block"),
                                       format("`{}` needs a non-empty body", construct), span};
        return false;
    }
    return true;
}

// blocks.rs:195-203
bool parser_item_end(struct parser *self, struct syntax_error *error) {
    if (parser_at_punct(self, TEXT("}")) || parser_peek_kind(self)->kind == TOKEN_KIND_EOF)
        return true;
    if (parser_eat_punct(self, TEXT(";")))
        return true;
    return parser_newline(self, error);
}

// Collects the statements of a block into `list`.
struct stmt_items {
    struct syntax_span action;
    struct stmt_list *list;
};

static bool block_stmt_item(void *context, struct parser *p, struct syntax_error *error) {
    const struct stmt_items *items = context;
    struct stmt value;
    TRY(parser_stmt(p, items->action, &value, error));
    if (!p->disabled)
        PUSH(items->list, value);
    return true;
}

// The branch of an `if` whose `else` is disabled with `/-`.
struct else_branch {
    struct syntax_span action;
    struct syntax_span span;
};

// The disabled `else` of an `if`: its statements are read and dropped.
static bool discarded_else_body(void *context, struct parser *p, struct syntax_error *error) {
    const struct else_branch *branch = context;
    parser_next(p);
    if (parser_at_ident(p, TEXT("if"))) {
        struct stmt ignored;
        return parser_stmt(p, branch->action, &ignored, error);
    }
    struct stmt_list ignored = {};
    struct stmt_items items = {branch->action, &ignored};
    return parser_required_block_or_brace(p, branch->span, TEXT("else"), block_stmt_item, &items, error);
}

// blocks.rs:206-255
bool parser_stmt_if(struct parser *self, struct syntax_span action, struct stmt *out,
                    struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("if"), &span, error));
    struct expr cond;
    TRY(parser_expr(self, &cond, error));
    struct stmt_list then_body = {};
    struct stmt_items then_items = {action, &then_body};
    TRY(parser_required_block_or_brace(self, span, TEXT("if"), block_stmt_item, &then_items, error));
    struct stmt_list otherwise = {};
    if (parser_peek_past_newlines_slashdash_word(self, TEXT("else"))) {
        parser_skip_newlines(self);
        struct cst_mark_option sm = parser_mark(self);
        parser_next(self);
        struct else_branch branch = {action, span};
        TRY(parser_discarding_unit(self, discarded_else_body, &branch, error));
        parser_finish(self, sm, SYNTAX_KIND_SLASHDASH_ITEM);
    } else if (parser_peek_past_newlines_is(self, TEXT("elif"))) {
        parser_skip_newlines(self);
        struct stmt elif;
        TRY(parser_stmt_if_kw(self, action, TEXT("elif"), &elif, error));
        PUSH(&otherwise, elif);
    } else if (parser_peek_past_newlines_is(self, TEXT("else"))) {
        parser_skip_newlines(self);
        parser_next(self);
        if (parser_at_ident(self, TEXT("if")))
            return parser_err(self, TEXT("syntax-legacy-else-if"),
                              TEXT("`else if` was retired in Contract Slate v1: write `elif <cond>:`"),
                              error);
        if (parser_at_ident(self, TEXT("when")))
            return parser_err(self, TEXT("syntax-else-keyword"), TEXT("write `elif`"), error);
        if (parser_at_punct(self, TEXT("{")))
            return parser_err(
                self, TEXT("syntax-legacy-brace-block"),
                TEXT("braced `{ ... }` blocks were retired in Contract Slate v1: write `else:` with an "
                     "indented block"),
                error);
        parser_eat_block_colon(self);
        TRY(parser_after_else(self, TEXT("if"), error));
        struct stmt_items else_items = {action, &otherwise};
        TRY(parser_required_block(self, span, TEXT("else"), block_stmt_item, &else_items, error));
    }
    *out = (struct stmt){STMT_IF, .if_ = {cond, then_body, otherwise, span}};
    return true;
}

// The body of an `if` or `elif` branch, after its depth is counted.
static bool stmt_if_branch(struct parser *self, struct syntax_span action, struct slice kw, struct stmt *out,
                           struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, kw, &span, error));
    struct expr cond;
    TRY(parser_expr(self, &cond, error));
    struct stmt_list then_body = {};
    struct stmt_items then_items = {action, &then_body};
    TRY(parser_required_block_or_brace(self, span, kw, block_stmt_item, &then_items, error));
    struct stmt_list otherwise = {};
    if (parser_peek_past_newlines_is(self, TEXT("elif"))) {
        parser_skip_newlines(self);
        struct stmt elif;
        TRY(parser_stmt_if_kw(self, action, TEXT("elif"), &elif, error));
        PUSH(&otherwise, elif);
    } else if (parser_peek_past_newlines_is(self, TEXT("else"))) {
        parser_skip_newlines(self);
        parser_next(self);
        if (parser_at_ident(self, TEXT("if")))
            return parser_err(self, TEXT("syntax-legacy-else-if"),
                              TEXT("`else if` was retired in Contract Slate v1: write `elif <cond>:`"),
                              error);
        if (parser_at_punct(self, TEXT("{")))
            return parser_err(
                self, TEXT("syntax-legacy-brace-block"),
                TEXT("braced `{ ... }` blocks were retired in Contract Slate v1: write `else:` with an "
                     "indented block"),
                error);
        parser_eat_block_colon(self);
        TRY(parser_after_else(self, TEXT("if"), error));
        struct stmt_items else_items = {action, &otherwise};
        TRY(parser_required_block(self, span, TEXT("else"), block_stmt_item, &else_items, error));
    }
    *out = (struct stmt){STMT_IF, .if_ = {cond, then_body, otherwise, span}};
    return true;
}

// blocks.rs:257-302
static bool parser_stmt_if_kw(struct parser *self, struct syntax_span action, struct slice kw,
                              struct stmt *out, struct syntax_error *error) {
    const size_t max_depth = 64;
    if (self->stmt_depth >= max_depth)
        return parser_err(self, TEXT("syntax-statement-depth"),
                          format("statements nest more than {} levels deep", max_depth), error);
    self->stmt_depth++;
    bool ok = stmt_if_branch(self, action, kw, out, error);
    self->stmt_depth--;
    return ok;
}

// The item of an action `match`: one case, its statements, and where the case starts.
struct stmt_arms {
    struct syntax_span action;
    struct syntax_span span;
    struct match_pattern_stmt_list_syntax_span_triple_list arms;
};

static bool stmt_match_arm_item(void *context, struct parser *p, struct syntax_error *error) {
    struct stmt_arms *arms = context;
    struct match_pattern_syntax_span_pair arm;
    TRY(parser_match_case(p, arms->span, &arm, error));
    TRY(parser_case_end(p, &arm.first, TEXT("statements"), error));
    struct stmt_list body = {};
    struct stmt_items body_items = {arms->action, &body};
    TRY(parser_block(p, block_stmt_item, &body_items, error));
    if (!p->disabled)
        PUSH(&arms->arms, (struct match_pattern_stmt_list_syntax_span_triple){arm.first, body, arm.second});
    return true;
}

// blocks.rs:306-335
// Parse action `match`: an option's cases to `Stmt::Match`, any others to `Stmt::MatchArms`
// (`LLP 1223.001` D1/D6).
bool parser_stmt_match(struct parser *self, struct syntax_span action, struct stmt *out,
                       struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("match"), &span, error));
    struct expr subject;
    TRY(parser_expr(self, &subject, error));
    struct stmt_arms cases_items = {action, span, {}};
    TRY(parser_block_or_brace(self, stmt_match_arm_item, &cases_items, error));
    struct cases_stmt_list cases;
    TRY(parser_match_cases_stmt_list(cases_items.arms, (struct stmt_list_option){}, span, &cases, error));
    if (cases.kind == CASES_STMT_LIST_OPTION) {
        *out = (struct stmt){STMT_MATCH, .match = {subject, cases.option.some, cases.option.none, span}};
        return true;
    }
    struct stmt_match_arm_list arms = {};
    EACH (c, cases.listed)
        PUSH(&arms, (struct stmt_match_arm){c->first, c->second, c->third});
    *out = (struct stmt){STMT_MATCH_ARMS, .match_arms = {subject, nullptr, arms, span}};
    return true;
}
