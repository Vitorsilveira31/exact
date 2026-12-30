// contract/syntax/src/parser/vnext_decls.rs
#include "../syntax.h"

// The state the items of an `api` block fill in: the Rust closure's captures.
struct parser_api_block {
    struct slice base_url;
    struct slice_option setting;
    struct source_line_list shared_lines;
    // Each endpoint as a source whose lines are not merged yet; its profile is still unset.
    struct source_decl_list endpoints;
};

static bool api_line_error(struct slice message, struct syntax_span span, struct syntax_error *error) {
    *error = (struct syntax_error){TEXT("syntax-source-line"), message, span};
    return false;
}

static bool source_lines_have_key(struct source_line_list lines, struct slice key) {
    EACH (line, lines)
        if (slice_equal(line->key, key))
            return true;
    return false;
}

// The words of an `api` line, up to its end. `where` names the line in the message.
static bool api_line_words(struct parser *p, struct slice where, struct source_word_list *words,
                           struct syntax_error *error) {
    for (;;) {
        const struct token_kind *k = parser_peek_kind(p);
        if (k->kind == TOKEN_KIND_NEWLINE || k->kind == TOKEN_KIND_EOF || k->kind == TOKEN_KIND_DEDENT
            || (k->kind == TOKEN_KIND_PUNCT && (slice_is(k->punct, "}") || slice_is(k->punct, ";"))))
            return true;
        if (k->kind == TOKEN_KIND_STR)
            PUSH(words, ((struct source_word){SOURCE_WORD_QUOTED, .quoted = k->str}));
        else if (k->kind == TOKEN_KIND_IDENT)
            PUSH(words, ((struct source_word){SOURCE_WORD_BARE, .bare = k->ident}));
        else if (k->kind == TOKEN_KIND_NUMBER)
            PUSH(words, ((struct source_word){SOURCE_WORD_NUMBER,
                                              .number = parser_number_spelling(p, parser_peek(p)->span)}));
        else
            return parser_err(p, TEXT("syntax-source-line"),
                              format("unexpected {} in `api` {}", parser_describe(k), where), error);
        parser_next(p);
    }
}

// One line of an endpoint's body, pushed onto the list that `context` points to.
static bool api_endpoint_line(void *context, struct parser *q, struct syntax_error *error) {
    struct source_line_list *lines = context;
    struct slice_syntax_span_pair head;
    TRY(parser_ident(q, &head, error));
    struct slice key = head.first;
    struct syntax_span kspan = head.second;
    struct source_word_list words = {};
    if (slice_in(key, "get", "post", "patch", "put", "delete")) {
        const struct token_kind *k = parser_peek_kind(q);
        if (k->kind != TOKEN_KIND_STR)
            return parser_err(q, TEXT("syntax-source-line"), format("expected a quoted path after `{}`", key),
                              error);
        PUSH(&words, ((struct source_word){SOURCE_WORD_QUOTED, .quoted = k->str}));
        parser_next(q);
        if (parser_peek_kind(q)->kind != TOKEN_KIND_DEDENT)
            TRY(parser_item_end(q, error));
        PUSH(lines, ((struct source_line){format("__verb:{}", key), words, kspan}));
        return true;
    }
    TRY(api_line_words(q, TEXT("source"), &words, error));
    if (parser_peek_kind(q)->kind != TOKEN_KIND_DEDENT)
        TRY(parser_item_end(q, error));
    PUSH(lines, ((struct source_line){key, words, kspan}));
    return true;
}

// The words that give an endpoint's URL: the absolute path as it is, or the build setting
// followed by the path, or the base joined to the path.
static struct source_word_list api_url_words(const struct parser_api_block *block, struct slice_option path) {
    struct source_word_list words = {};
    if (path.some
        && (slice_starts(path.value, TEXT("http://")) || slice_starts(path.value, TEXT("https://")))) {
        PUSH(&words, ((struct source_word){SOURCE_WORD_QUOTED, .quoted = path.value}));
    } else if (block->setting.some) {
        PUSH(&words, ((struct source_word){SOURCE_WORD_API_BASE, .api_base = block->setting.value}));
        if (path.some)
            PUSH(&words, ((struct source_word){SOURCE_WORD_QUOTED, .quoted = path.value}));
    } else {
        PUSH(&words, ((struct source_word){SOURCE_WORD_QUOTED,
                                           .quoted = source_word_api_url(block->base_url, path)}));
    }
    return words;
}

// One item of an `api` block: a `source` with its endpoint lines, or a line shared by the endpoints.
static bool parser_api_item(void *context, struct parser *p, struct syntax_error *error) {
    struct parser_api_block *block = context;
    if (parser_at_ident(p, TEXT("source"))) {
        struct syntax_span sspan = parser_next(p).span;
        struct slice ep_name;
        TRY(parser_named_ident(p, sspan, &ep_name, error));
        TRY(parser_expect_punct(p, TEXT("("), &(struct syntax_span){}, error));
        struct syntax_ast_param_list params = {};
        while (!parser_at_punct(p, TEXT(")")) && parser_peek_kind(p)->kind != TOKEN_KIND_EOF) {
            struct slice_syntax_span_pair param;
            TRY(parser_ident(p, &param, error));
            TRY(parser_expect_punct(p, TEXT(":"), &(struct syntax_span){}, error));
            struct type_expr ty = {};
            TRY(parser_type_expr(p, &ty, error));
            PUSH(&params, ((struct syntax_ast_param){param.first, {true, ty}, param.second}));
            if (!parser_eat_punct(p, TEXT(",")))
                break;
        }
        TRY(parser_expect_punct(p, TEXT(")"), &(struct syntax_span){}, error));
        struct type_expr shape = {};
        if (parser_eat_punct(p, TEXT("->"))) {
            TRY(parser_type_expr(p, &shape, error));
        } else {
            TRY(parser_expect_word(p, TEXT("as"), &(struct syntax_span){}, error));
            TRY(parser_expect_word(p, TEXT("shape"), &(struct syntax_span){}, error));
            TRY(parser_type_expr(p, &shape, error));
        }
        // Endpoints inside an `api` supplying `url` may omit a body or write `{}` (`LLP 1223.000` D2).
        struct source_line_list ep_lines = {};
        if (parser_at_punct(p, TEXT("{"))) {
            TRY(parser_block_or_brace(p, api_endpoint_line, &ep_lines, error));
        } else {
            parser_eat_block_colon(p);
            TRY(parser_item_end(p, error));
            if (parser_peek_kind(p)->kind == TOKEN_KIND_INDENT)
                TRY(parser_block(p, api_endpoint_line, &ep_lines, error));
            else if (!block->base_url.length) {
                *error = (struct syntax_error){
                    TEXT("syntax-empty-block"),
                    TEXT("`source` needs a body (or inherit `url` from enclosing `api`)"), sspan};
                return false;
            }
        }
        PUSH(&block->endpoints,
             ((struct source_decl){
                 .name = ep_name, .params = params, .shape = shape, .lines = ep_lines, .span = sspan}));
        return true;
    }
    struct slice_syntax_span_pair head;
    TRY(parser_ident(p, &head, error));
    struct slice key = head.first;
    struct syntax_span kspan = head.second;
    struct source_word_list words = {};
    TRY(api_line_words(p, TEXT("header"), &words, error));
    if (parser_peek_kind(p)->kind != TOKEN_KIND_DEDENT)
        TRY(parser_item_end(p, error));
    if (slice_is(key, "url")) {
        if (words.count && words.at[0].kind == SOURCE_WORD_QUOTED) {
            struct slice u = words.at[0].quoted;
            if (slice_contains(u, TEXT("{env:"))) {
                struct slice rest = {};
                struct slice name = {};
                bool named = slice_strip_prefix(u, TEXT("{env:"), &rest)
                             && slice_strip_suffix(rest, TEXT("}"), &name) && words.count == 1
                             && slice_find(name, TEXT("{"), 0) == NONE
                             && slice_find(name, TEXT("}"), 0) == NONE;
                if (!named)
                    return api_line_error(
                        format("use `{{env:NAME}}` as the entire API base URL in place of `{}`", u), kspan,
                        error);
                struct v_next_syntax *vnext = name_spans_vnext_mut(&p->names);
                PUSH(&vnext->api_settings, ((struct slice_syntax_span_pair){name, kspan}));
                block->setting = (struct slice_option){true, name};
            } else {
                block->setting = (struct slice_option){};
            }
            uint32_t end = u.length;
            while (end && u.at[end - 1] == '/')
                end--;
            block->base_url = slice_to(u, end);
        }
        return true;
    }
    struct source_line line = {key, words, kspan};
    bool refusal = slice_equal(key, source_form_word(SOURCE_FORM_REFUSAL));
    if (refusal || slice_equal(key, source_form_word(SOURCE_FORM_TIMEOUT))) {
        if (source_lines_have_key(block->shared_lines, key))
            return api_line_error(format("Keep only one `{}` default on an `api`.", key), kspan, error);
        struct slice message = {};
        if (refusal) {
            struct slice_option ignored = {};
            if (!source_line_refusal_field(&line, true, &ignored, &message))
                return api_line_error(message, kspan, error);
        } else {
            struct u32_option ignored = {};
            if (!source_line_timeout_ms(&line, true, &ignored, &message))
                return api_line_error(message, kspan, error);
        }
    }
    if (slice_equal(key, source_form_word(SOURCE_FORM_LIVE)))
        return api_line_error(
            TEXT("Move `live` from the `api` to each source whose answer must stay up to date."), kspan,
            error);
    PUSH(&block->shared_lines, line);
    return true;
}

// vnext_decls.rs:674-713
bool parser_media_rows(struct parser *self, struct slice owner, bool allow_expr,
                       struct bin_op_f64_pair_option width, struct syntax_span span,
                       struct ast_attr_list *out, struct syntax_error *error) {
    struct ast_attr_list_ast_attr_list_pair parsed = {};
    TRY(parser_parse_indented_style_rows(self, format("{} @media", owner), allow_expr, false, &parsed,
                                         error));
    EACH (row, parsed.first) {
        struct slice_slice_pair_option state = state_of(row->name);
        if (state.some
            && (slice_is(state.value.first, "hover") || slice_is(state.value.first, "focus-visible"))) {
            *error =
                (struct syntax_error){TEXT("lower-media-state-literal"),
                                      format("move `:{}` outside the media query in {} so the host can apply "
                                             "its static values",
                                             state.value.first, owner),
                                      row->span};
            return false;
        }
        struct slice field;
        enum bin_op op;
        struct expr bound;
        if (width.some) {
            row->name = format("{}{}", WIDTH_PREFIX, row->name);
            field = TEXT("width");
            op = width.value.first;
            bound = (struct expr){EXPR_NUMBER, .number = {width.value.second, span}};
        } else {
            field = TEXT("prefersReducedMotion");
            op = BIN_OP_EQ;
            bound = (struct expr){EXPR_BOOL, .bool_ = {true, span}};
        }
        struct expr viewport = {EXPR_IDENT, .ident = {EXACT_RM_RESOURCE, span}};
        struct expr read_value = {EXPR_MEMBER, .member = {BOX(viewport), field, span}};
        struct expr condition = {EXPR_BINARY, .binary = {op, BOX(read_value), BOX(bound), span}};
        row->value = (struct expr){EXPR_TERNARY,
                                   .ternary = {BOX(condition), BOX(row->value),
                                               BOX((struct expr){EXPR_NONE, .none = row->span}), row->span}};
        PUSH(out, *row);
    }
    return true;
}

// vnext_decls.rs:717-989
bool parser_parse_api_decl(struct parser *self, struct ast_file *file, struct syntax_error *error) {
    struct cst_mark_option am = parser_mark(self);
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("api"), &span, error));
    struct slice api_name;
    TRY(parser_named_ident(self, span, &api_name, error));
    struct parser_api_block block = {};
    TRY(parser_block_or_brace(self, parser_api_item, &block, error));
    parser_finish(self, am, SYNTAX_KIND_API_DECL);

    EACH (ep, block.endpoints) {
        struct slice lowered_name = format("{}__{}", api_name, ep->name);
        struct source_line_list merged_lines = {};
        bool has_url = false;
        bool has_method = false;
        EACH (line, ep->lines) {
            struct slice verb;
            if (slice_strip_prefix(line->key, TEXT("__verb:"), &verb)) {
                struct slice path = {};
                if (line->words.count && line->words.at[0].kind == SOURCE_WORD_QUOTED)
                    path = line->words.at[0].quoted;
                PUSH(&merged_lines,
                     ((struct source_line){
                         TEXT("url"), api_url_words(&block, (struct slice_option){true, path}), line->span}));
                has_url = true;
                struct slice upper = slice_ascii_upper(verb);
                if (!slice_is(upper, "GET")) {
                    struct source_word_list method_words = {};
                    PUSH(&method_words, ((struct source_word){SOURCE_WORD_QUOTED, .quoted = upper}));
                    PUSH(&merged_lines, ((struct source_line){TEXT("method"), method_words, line->span}));
                    has_method = true;
                }
            } else {
                if (slice_is(line->key, "url"))
                    has_url = true;
                if (slice_is(line->key, "method"))
                    has_method = true;
                PUSH(&merged_lines, *line);
            }
        }
        if (!has_url && block.base_url.length)
            INSERT(&merged_lines, 0,
                   ((struct source_line){TEXT("url"), api_url_words(&block, (struct slice_option){}),
                                         ep->span}));
        EACH (shared, block.shared_lines) {
            if (slice_is(shared->key, "method") && has_method)
                continue;
            if (!slice_is(shared->key, "header") && source_lines_have_key(merged_lines, shared->key))
                continue;
            PUSH(&merged_lines, source_line_clone(shared));
        }
        struct v_next_syntax *vnext = name_spans_vnext_mut(&self->names);
        slice_slice_pair_slice_map_put(&vnext->api_aliases, (struct slice_slice_pair){api_name, ep->name},
                                       lowered_name);
        slice_type_expr_map_put(&vnext->source_shapes, lowered_name, type_expr_clone(&ep->shape));
        PUSH(&file->sources, ((struct source_decl){.name = lowered_name,
                                                   .params = ep->params,
                                                   .profile = SOURCE_PROFILE_SHAPE,
                                                   .shape = ep->shape,
                                                   .lines = merged_lines,
                                                   .streamed = false,
                                                   .span = ep->span}));
    }
    return true;
}

// vnext_decls.rs:992-1012
bool parser_parse_source_target(struct parser *self, struct syntax_span owner, struct slice *out,
                                struct syntax_error *error) {
    struct slice first;
    TRY(parser_source_ident(self, owner, &first, error));
    if (!parser_eat_punct(self, TEXT("."))) {
        *out = first;
        return true;
    }
    struct slice_syntax_span_pair endpoint;
    TRY(parser_ident(self, &endpoint, error));
    struct slice ep = endpoint.first;
    const struct v_next_syntax *vnext = name_spans_vnext(&self->names);
    struct slice *lowered =
        vnext ? slice_slice_pair_slice_map_get(vnext->api_aliases, (struct slice_slice_pair){first, ep})
              : nullptr;
    if (lowered)
        *out = *lowered;
    else if (slice_contains(first, TEXT("-")))
        *out = format("{}.{}", first, ep);
    else
        *out = format("{}__{}", first, ep);
    return true;
}
