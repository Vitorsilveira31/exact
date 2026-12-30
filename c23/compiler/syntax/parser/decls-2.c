// contract/syntax/src/parser/decls.rs
#include "../syntax.h"

enum : size_t { MAX_TYPE_NESTING = 128 };

static bool parser_next_page_expr(struct parser *self, struct expr *out, struct syntax_error *error);
static struct u32_option parser_positive_literal(struct parser *self);
static bool parser_type_expr_inner(struct parser *self, struct type_expr *out, struct syntax_error *error);
static size_t decls_type_nesting(const struct type_expr *ty);

// A type and how deep it sits, for the walk of `decls_type_nesting`.
struct type_nesting_frame {
    const struct type_expr *ty;
    size_t depth;
};

struct type_nesting_frame_list {
    struct type_nesting_frame *at;
    uint32_t count, room;
};

// decls.rs:367-376
bool parser_resource_keep(struct parser *self, bool paginated, struct syntax_error *error) {
    if (paginated)
        return parser_err(
            self, TEXT("syntax-resource-pages-keep"),
            TEXT("remove `keep` from a paginated resource. Pages live only in the current session"), error);
    parser_bump(self);
    return true;
}

// decls.rs:378-383
bool parser_pages_for_error(const struct parser *self, struct syntax_error *error) {
    return parser_err(self, TEXT("syntax-resource-pages-for"),
                      TEXT("choose `pages` for sequential requests or `for` for requests over a known list"),
                      error);
}

// decls.rs:385-429
bool parser_resource_pages(struct parser *self, bool *continued, struct resource_pages *out,
                           struct syntax_error *error) {
    struct syntax_span span = parser_bump(self);
    struct slice cursor;
    TRY(parser_named_ident(self, span, &cursor, error));
    struct syntax_span colon;
    TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
    struct type_expr cursor_ty;
    TRY(parser_type_expr(self, &cursor_ty, error));
    if (!parser_clause_ahead(self, TEXT("next"), continued))
        return parser_err(self, TEXT("syntax-resource-pages-next"),
                          TEXT("supply `next page => …` or `next (page, prev) => …` after the cursor type"),
                          error);
    parser_bump(self);
    struct slice_syntax_span_pair_list params = {};
    TRY(parser_arrow_params(self, &params, error));
    struct slice page;
    struct slice_option prev = {};
    if (params.count == 1) {
        page = params.at[0].first;
    } else if (params.count == 2 && !slice_equal(params.at[0].first, params.at[1].first)) {
        page = params.at[0].first;
        prev = (struct slice_option){true, params.at[1].first};
    } else {
        return parser_err(
            self, TEXT("syntax-resource-pages-next"),
            TEXT("write `next page => …` or `next (page, prev) => …` with distinct parameter names"), error);
    }
    struct expr next;
    TRY(parser_next_page_expr(self, &next, error));
    struct slice limit = TEXT("supply a positive integer literal for the page bound, as in `limit 16`");
    if (!parser_clause_ahead(self, TEXT("limit"), continued))
        return parser_err(self, TEXT("syntax-resource-pages-limit"), limit, error);
    parser_bump(self);
    struct u32_option max_pages = parser_positive_literal(self);
    if (!max_pages.some)
        return parser_err(self, TEXT("syntax-resource-pages-limit"), limit, error);
    parser_bump(self);
    if (parser_peek_kind(self)->kind == TOKEN_KIND_PUNCT)
        return parser_err(self, TEXT("syntax-resource-pages-limit"), limit, error);
    struct syntax_span_list spans = {};
    EACH (param, params)
        PUSH(&spans, param->second);
    *out = (struct resource_pages){
        .cursor = cursor,
        .cursor_ty = cursor_ty,
        .page = page,
        .params = spans,
        .prev = prev,
        .next = next,
        .max_pages = max_pages.value,
        .span = span,
    };
    return true;
}

// decls.rs:432-465
// LLP 1262 allows the two arms of `next` to occupy an indented pair of lines.
static bool parser_next_page_expr(struct parser *self, struct expr *out, struct syntax_error *error) {
    size_t start = self->pos;
    struct cst_mark_option mark = parser_mark(self);
    struct expr condition;
    TRY(parser_expr(self, &condition, error));
    size_t question = self->pos + 2;
    bool ternary = question < self->tokens.count && self->tokens.at[question].kind.kind == TOKEN_KIND_PUNCT
                   && slice_is(self->tokens.at[question].kind.punct, "?");
    if (parser_peek_kind(self)->kind != TOKEN_KIND_NEWLINE || parser_peek2(self)->kind != TOKEN_KIND_INDENT
        || !ternary) {
        *out = condition;
        return true;
    }
    parser_bump(self);
    parser_bump(self);
    parser_bump(self);
    size_t depth = self->last;
    struct expr yes;
    TRY(parser_expr(self, &yes, error));
    depth = depth > self->last ? depth : self->last;
    TRY(parser_newline(self, error));
    struct syntax_span colon;
    TRY(parser_expect_punct(self, TEXT(":"), &colon, error));
    struct expr no;
    TRY(parser_expr(self, &no, error));
    struct syntax_span span = expr_span(&condition);
    size_t below = depth > self->last ? depth : self->last;
    TRY(parser_built(self, below, span, error));
    struct expr next = {EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), span}};
    parser_record_expression(self, start, &next);
    parser_finish(self, mark, SYNTAX_KIND_TERNARY_EXPR);
    TRY(parser_newline(self, error));
    if (parser_peek_kind(self)->kind != TOKEN_KIND_DEDENT)
        return parser_err(self, TEXT("syntax-expected"), TEXT("dedent `limit` to align with `next`"), error);
    parser_bump(self);
    *out = next;
    return true;
}

// The token `n` places ahead, or the last token (the end of the file) when there are fewer.
static const struct token_kind *clause_token(const struct parser *self, size_t n) {
    size_t last = self->tokens.count - 1;
    size_t at = self->pos + n < last ? self->pos + n : last;
    return &self->tokens.at[at].kind;
}

static bool clause_is_word(const struct token_kind *kind, struct slice word) {
    return kind->kind == TOKEN_KIND_IDENT && slice_equal(kind->ident, word);
}

// decls.rs:470-489
bool parser_clause_ahead(struct parser *self, struct slice word, bool *continued) {
    if (parser_at_ident(self, word))
        return true;
    bool opens = !*continued && clause_token(self, 0)->kind == TOKEN_KIND_NEWLINE
                 && clause_token(self, 1)->kind == TOKEN_KIND_INDENT
                 && clause_is_word(clause_token(self, 2), word);
    bool goes_on = *continued && clause_token(self, 0)->kind == TOKEN_KIND_NEWLINE
                   && clause_is_word(clause_token(self, 1), word);
    if (opens) {
        parser_bump(self);
        parser_bump(self);
        *continued = true;
    } else if (goes_on) {
        parser_bump(self);
    }
    return opens || goes_on;
}

// What the entries of a task block leave: its span, the one timer and the named options.
struct task_body {
    struct syntax_span span;
    bool has_timer;
    enum task_kind kind;
    struct expr_slice_syntax_span_triple timer;
    struct slice_expr_syntax_span_triple_list options;
};

// One line of a task block: `every(ms, action)`, `after(…)`, `change(action)`, then `name=expr` options.
static bool task_entry(void *context, struct parser *p, struct syntax_error *error) {
    struct task_body *body = context;
    struct slice_syntax_span_pair word;
    TRY(parser_ident(p, &word, error));
    struct slice f = word.first;
    struct syntax_span fspan = word.second;
    enum task_kind kind;
    if (slice_is(f, "every"))
        kind = TASK_KIND_EVERY;
    else if (slice_is(f, "after"))
        kind = TASK_KIND_AFTER;
    else if (slice_is(f, "change"))
        kind = TASK_KIND_CHANGE;
    else
        return parser_err(
            p, TEXT("contract-task-body"),
            TEXT("a task body is `every(ms, action)`, `every(frame, action)`, `after(ms, action)` or "
                 "`change(action)` with `key=`"),
            error);
    struct syntax_span ignored;
    TRY(parser_expect_punct(p, TEXT("("), &ignored, error));
    // `every(frame, a)`: `frame` there is a word, not an expression (LLP 1073 D1).
    bool frame = parser_at_ident(p, TEXT("frame")) && parser_peek2(p)->kind == TOKEN_KIND_PUNCT
                 && slice_is(parser_peek2(p)->punct, ",");
    struct expr ms;
    if (kind == TASK_KIND_CHANGE) {
        ms = (struct expr){EXPR_NUMBER, .number = {0.0, fspan}};
    } else if (frame) {
        if (kind == TASK_KIND_AFTER)
            return parser_err(p, TEXT("contract-task-body"),
                              TEXT("`after` takes milliseconds; `every(frame, action)` fires each frame"),
                              error);
        kind = TASK_KIND_FRAME;
        struct syntax_span at = parser_bump(p);
        ms = (struct expr){EXPR_NUMBER, .number = {0.0, at}};
    } else {
        TRY(parser_parse_duration_expr(p, &ms, error));
    }
    if (kind != TASK_KIND_CHANGE)
        TRY(parser_expect_punct(p, TEXT(","), &ignored, error));
    struct slice action;
    TRY(parser_named_ident(p, fspan, &action, error));
    while (parser_eat_punct(p, TEXT(","))) {
        struct slice_syntax_span_pair option;
        TRY(parser_ident(p, &option, error));
        TRY(parser_expect_punct(p, TEXT("="), &ignored, error));
        struct expr value;
        TRY(parser_expr(p, &value, error));
        PUSH(&body->options, {option.first, value, option.second});
    }
    TRY(parser_expect_punct(p, TEXT(")"), &ignored, error));
    TRY(parser_item_end(p, error));
    if (body->has_timer)
        return parser_duplicate(TEXT("task entry"), f, fspan, body->span, error);
    body->has_timer = true;
    body->kind = kind;
    body->timer = (struct expr_slice_syntax_span_triple){ms, action, fspan};
    return true;
}

// decls.rs:491-568
bool parser_task(struct parser *self, struct task *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("task"), &span, error));
    struct slice name;
    TRY(parser_named_ident(self, span, &name, error));
    struct expr_option_expr_option_pair_option gate;
    TRY(parser_gate(self, &gate, error));
    if (!gate.some)
        return parser_err(self, TEXT("syntax-task-start"),
                          format("`task {}` starts at `mount`, or while a condition holds: `when cond`, "
                                 "`when cond key=expr` or `key=expr`",
                                 name),
                          error);
    struct task_body body = {.span = span};
    TRY(parser_block_or_brace(self, task_entry, &body, error));
    if (!body.has_timer) {
        *error = (struct syntax_error){
            TEXT("contract-task-body"),
            TEXT("a task needs `every(ms, action)`, `every(frame, action)` or `after(ms, action)`"),
            span,
        };
        return false;
    }
    *out = (struct task){
        .name = name,
        .kind = body.kind,
        .gate = gate.value.first,
        .key = gate.value.second,
        .timer = body.timer,
        .options = body.options,
        .span = span,
    };
    return true;
}

// decls.rs:570-575
static struct u32_option parser_positive_literal(struct parser *self) {
    if (parser_peek_kind(self)->kind != TOKEN_KIND_NUMBER)
        return (struct u32_option){};
    uint32_t value;
    if (!slice_u32(parser_number_spelling(self, parser_peek(self)->span), &value) || value == 0)
        return (struct u32_option){};
    return (struct u32_option){true, value};
}

// decls.rs:579-587
bool parser_type_expr(struct parser *self, struct type_expr *out, struct syntax_error *error) {
    if (self->type_depth > MAX_TYPE_NESTING) {
        *error = decls_too_deep(parser_peek(self)->span);
        return false;
    }
    self->type_depth += 1;
    bool ok = parser_type_expr_inner(self, out, error);
    self->type_depth -= 1;
    return ok;
}

// decls.rs:589-692
static bool parser_type_expr_inner(struct parser *self, struct type_expr *out, struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("action"))) {
        struct syntax_span span = parser_bump(self);
        struct type_expr ty;
        TRY(parser_parse_action_type(self, span, &ty, error));
        if (decls_type_nesting(&ty) > MAX_TYPE_NESTING) {
            *error = decls_too_deep(span);
            return false;
        }
        *out = ty;
        return true;
    }
    struct slice_syntax_span_pair word;
    TRY(parser_ident(self, &word, error));
    struct slice name = word.first;
    struct syntax_span span = word.second;
    struct type_expr ty;
    if (slice_is(name, "Id") && parser_at_punct(self, TEXT("<"))) {
        TRY(parser_id_type(self, span, &ty, error));
    } else if (slice_is(name, "enum")) {
        struct syntax_span at;
        TRY(parser_expect_punct(self, TEXT("<"), &at, error));
        struct slice_list values = {};
        for (;;) {
            struct lexer_token token = parser_next(self);
            if (token.kind.kind != TOKEN_KIND_STR)
                return parser_err(self, TEXT("syntax-enum"), TEXT("enum members are quoted strings"), error);
            struct slice value = token.kind.str;
            if (slice_list_has(values, value))
                return parser_err(self, TEXT("syntax-enum"), TEXT("enum members must be distinct"), error);
            PUSH(&values, value);
            if (parser_at_punct(self, TEXT(">")))
                break;
            TRY(parser_expect_punct(self, TEXT(","), &at, error));
        }
        TRY(parser_expect_punct(self, TEXT(">"), &at, error));
        ty = (struct type_expr){TYPE_EXPR_ENUM, .enum_ = {values, span}};
    } else if (slice_is(name, "option")) {
        struct syntax_span open;
        TRY(parser_expect_punct(self, TEXT("<"), &open, error));
        struct type_expr inner;
        TRY(parser_type_expr(self, &inner, error));
        struct syntax_span close;
        TRY(parser_expect_punct(self, TEXT(">"), &close, error));
        // A suffix cannot follow an action or another option, or precede a list bound.
        if (inner.kind != TYPE_EXPR_OPTION && inner.kind != TYPE_EXPR_ACTION
            && !parser_at_punct(self, TEXT("[")) && self->canonical_option_edits.some) {
            PUSH(&self->canonical_option_edits.value, migrate_edit_new(span, span, TEXT("")));
            PUSH(&self->canonical_option_edits.value, migrate_edit_new(open, open, TEXT("")));
            PUSH(&self->canonical_option_edits.value, migrate_edit_new(close, close, TEXT("?")));
        }
        ty = (struct type_expr){TYPE_EXPR_OPTION, .option = {BOX(inner), span}};
    } else if (slice_is(name, "list") && parser_at_punct(self, TEXT("<"))) {
        struct syntax_span open = parser_bump(self);
        struct type_expr inner;
        TRY(parser_type_expr(self, &inner, error));
        struct syntax_span close;
        TRY(parser_expect_punct(self, TEXT(">"), &close, error));
        PUSH(&self->edits, migrate_edit_new(span, span, TEXT("")));
        PUSH(&self->edits, migrate_edit_new(open, open, TEXT("")));
        PUSH(&self->edits, migrate_edit_new(close, close, TEXT("[]")));
        struct syntax_error retired = {
            TEXT("syntax-list-type"),
            format("write `{}[]`: a list type is `T[]`, as in TypeScript", type_expr_text(&inner)),
            span,
        };
        PUSH(&self->retired, retired);
        ty = (struct type_expr){TYPE_EXPR_LIST, .list = {BOX(inner), span}};
    } else {
        ty = (struct type_expr){TYPE_EXPR_NAMED, .named = {name, span}};
    }
    size_t depth = decls_type_nesting(&ty);
    while (parser_at_punct(self, TEXT("["))) {
        struct syntax_span open = parser_bump(self);
        depth += 1;
        if (depth > MAX_TYPE_NESTING) {
            *error = decls_too_deep(open);
            return false;
        }
        if (parser_eat_punct(self, TEXT("]"))) {
            ty = (struct type_expr){TYPE_EXPR_LIST, .list = {BOX(ty), span}};
            continue;
        }
        struct syntax_span at = parser_peek(self)->span;
        struct u32_option maximum = parser_positive_literal(self);
        struct syntax_error refusal = {
            TEXT("syntax-list-maximum"),
            TEXT("a list maximum is a positive integer literal up to 4294967295, as in `number[64]`"),
            at,
        };
        if (!maximum.some) {
            *error = refusal;
            return false;
        }
        parser_bump(self);
        if (!parser_eat_punct(self, TEXT("]"))) {
            *error = refusal;
            return false;
        }
        ty = (struct type_expr){TYPE_EXPR_BOUNDED_LIST, .bounded_list = {BOX(ty), maximum.value, span}};
    }
    struct type_expr applied;
    TRY(parser_apply_optional_suffix(self, ty, span, &applied, error));
    if (decls_type_nesting(&applied) > MAX_TYPE_NESTING) {
        *error = decls_too_deep(span);
        return false;
    }
    *out = applied;
    return true;
}

// decls.rs:700-706
struct syntax_error decls_too_deep(struct syntax_span span) {
    return (struct syntax_error){
        TEXT("syntax-type-depth"),
        format("types nest more than {} levels deep", MAX_TYPE_NESTING),
        span,
    };
}

// decls.rs:710-728
// How deeply `ty` nests: one for each option, list or action around a type. Iterative, so it
// takes no frame for each level.
static size_t decls_type_nesting(const struct type_expr *ty) {
    size_t deepest = 0;
    struct type_nesting_frame_list open = {};
    PUSH(&open, {ty, 0});
    struct type_nesting_frame *top;
    while ((top = POP(&open))) {
        struct type_nesting_frame frame = *top;
        deepest = frame.depth > deepest ? frame.depth : deepest;
        switch (frame.ty->kind) {
        case TYPE_EXPR_OPTION:
            PUSH(&open, {frame.ty->option.item, frame.depth + 1});
            break;
        case TYPE_EXPR_LIST:
            PUSH(&open, {frame.ty->list.item, frame.depth + 1});
            break;
        case TYPE_EXPR_BOUNDED_LIST:
            PUSH(&open, {frame.ty->bounded_list.item, frame.depth + 1});
            break;
        case TYPE_EXPR_ACTION:
            if (frame.ty->action.params.some) {
                EACH (param, frame.ty->action.params.value)
                    PUSH(&open, {param, frame.depth + 1});
            }
            break;
        default:
            break;
        }
    }
    return deepest;
}
