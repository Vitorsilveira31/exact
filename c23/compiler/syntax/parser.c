// contract/syntax/src/parser.rs
#include "syntax.h"

static void parser_place_before_body(struct syntax_error *error);

// parser.rs:85-86
static const size_t parser_max_refusals = 20;

// parser.rs:70-76
struct syntax_error syntax_error_from_lex_error(struct lex_error e) {
    return (struct syntax_error){e.id, e.message, e.span};
}

// parser.rs:89-91
bool parser_parse(struct slice src, struct ast_file *out, struct syntax_error *error) {
    return parser_parse_source(src, 0, out, error);
}

// parser.rs:94-96
bool parser_parse_source(struct slice src, uint32_t source_id, struct ast_file *out,
                         struct syntax_error *error) {
    struct syntax_error_list errors = {};
    if (parser_parse_source_all(src, source_id, out, &errors))
        return true;
    *error = errors.at[0];
    return false;
}

// parser.rs:103-105
bool parser_parse_source_all(struct slice src, uint32_t source_id, struct ast_file *out,
                             struct syntax_error_list *error) {
    struct partial partial = {};
    if (parser_parse_source_partial(src, source_id, out, &partial))
        return true;
    *error = partial.errors;
    return false;
}

// parser.rs:124-126
bool parser_parse_source_partial(struct slice src, uint32_t source_id, struct ast_file *out,
                                 struct partial *error) {
    struct ast_file_partial_result result = migration_parsed_with_edits(src, source_id).first;
    if (!result.ok) {
        *error = result.error;
        return false;
    }
    *out = result.value;
    return true;
}

// parser.rs:130-132
bool parser_parse_source_partial_raw(struct slice src, uint32_t source_id, struct ast_file *out,
                                     struct partial *error) {
    struct ast_file_partial_result result = migration_parsed_with_edits_mode(src, source_id, false).first;
    if (!result.ok) {
        *error = result.error;
        return false;
    }
    *out = result.value;
    return true;
}

// parser.rs:220-226
bool parser_duplicate(struct slice what, struct slice name, struct syntax_span span, struct syntax_span first,
                      struct syntax_error *error) {
    *error = (struct syntax_error){
        TEXT("syntax-duplicate-declaration"),
        format("{} `{}` is declared twice; first declared at {}", what, name, syntax_span_text(first)), span};
    return false;
}

// parser.rs:230-237
// The place of a task is checked after every body has parsed, so the refusal of a child's body
// also names the places where no body helps.
static void parser_place_before_body(struct syntax_error *error) {
    if (slice_is(error->id, "contract-task-body"))
        error->message = format("a component that a tab or a route shows cannot own a task: declare it in "
                                "the root. Elsewhere, {}",
                                error->message);
}

// parser.rs:240-244
bool parser_named_ident(struct parser *self, struct syntax_span owner, struct slice *out,
                        struct syntax_error *error) {
    struct slice_syntax_span_pair ident = {};
    TRY(parser_ident(self, &ident, error));
    syntax_span_syntax_span_map_put(&self->names.names, owner, ident.second);
    *out = ident.first;
    return true;
}

// parser.rs:246-250
bool parser_source_ident(struct parser *self, struct syntax_span owner, struct slice *out,
                         struct syntax_error *error) {
    struct slice_syntax_span_pair ident = {};
    TRY(parser_ident(self, &ident, error));
    syntax_span_syntax_span_map_put(&self->names.sources, owner, ident.second);
    *out = ident.first;
    return true;
}

// parser.rs:252-254
const struct lexer_token *parser_peek(const struct parser *self) {
    size_t last = self->tokens.count - 1;
    return &self->tokens.at[self->pos < last ? self->pos : last];
}

// parser.rs:256-258
const struct token_kind *parser_peek_kind(const struct parser *self) {
    return &parser_peek(self)->kind;
}

// parser.rs:260-262
const struct token_kind *parser_peek2(const struct parser *self) {
    size_t last = self->tokens.count - 1;
    size_t next = self->pos + 1;
    return &self->tokens.at[next < last ? next : last].kind;
}

// parser.rs:264-269
bool parser_is_content(const struct lexer_token *token) {
    enum token_kind_kind kind = token->kind.kind;
    return !(kind == TOKEN_KIND_NEWLINE || kind == TOKEN_KIND_INDENT || kind == TOKEN_KIND_DEDENT
             || kind == TOKEN_KIND_EOF);
}

// parser.rs:271-277
void parser_refresh_last_content(struct parser *self) {
    self->last_content_span = (struct syntax_span_option){};
    for (size_t i = self->pos; i > 0; i--) {
        const struct lexer_token *token = &self->tokens.at[i - 1];
        if (parser_is_content(token)) {
            self->last_content_span = (struct syntax_span_option){true, token->span};
            break;
        }
    }
}

// parser.rs:280-290
struct syntax_span parser_bump(struct parser *self) {
    const struct lexer_token *token = parser_peek(self);
    struct syntax_span span = token->span;
    if (parser_is_content(token))
        self->last_content_span = (struct syntax_span_option){true, span};
    if (self->pos < self->tokens.count - 1)
        self->pos++;
    return span;
}

// parser.rs:292-296
struct lexer_token parser_next(struct parser *self) {
    struct lexer_token token = lexer_token_clone(parser_peek(self));
    parser_bump(self);
    return token;
}

// parser.rs:298-300
bool parser_at_ident(const struct parser *self, struct slice word) {
    const struct token_kind *kind = parser_peek_kind(self);
    return kind->kind == TOKEN_KIND_IDENT && slice_equal(kind->ident, word);
}

// parser.rs:302-304
bool parser_at_punct(const struct parser *self, struct slice p) {
    const struct token_kind *kind = parser_peek_kind(self);
    return kind->kind == TOKEN_KIND_PUNCT && slice_equal(kind->punct, p);
}

// parser.rs:306-313
bool parser_eat_punct(struct parser *self, struct slice p) {
    if (!parser_at_punct(self, p))
        return false;
    parser_bump(self);
    return true;
}

// parser.rs:315-321
bool parser_err(const struct parser *self, struct slice id, struct slice message,
                struct syntax_error *error) {
    *error = (struct syntax_error){id, message, parser_peek(self)->span};
    return false;
}

// parser.rs:323-332
bool parser_expect_punct(struct parser *self, struct slice p, struct syntax_span *out,
                         struct syntax_error *error) {
    if (parser_at_punct(self, p)) {
        *out = parser_bump(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected"),
                      format("expected `{}`, found {}", p, parser_describe(parser_peek_kind(self))), error);
}

// parser.rs:334-343
bool parser_expect_word(struct parser *self, struct slice w, struct syntax_span *out,
                        struct syntax_error *error) {
    if (parser_at_ident(self, w)) {
        *out = parser_bump(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected"),
                      format("expected `{}`, found {}", w, parser_describe(parser_peek_kind(self))), error);
}

// parser.rs:345-372
bool parser_newline(struct parser *self, struct syntax_error *error) {
    const struct token_kind *other = parser_peek_kind(self);
    if (other->kind == TOKEN_KIND_NEWLINE) {
        parser_bump(self);
        return true;
    }
    if (other->kind == TOKEN_KIND_EOF)
        return true;
    // `if filter = "all"`: a comparison was meant. `x = a if c else b`:
    // Python's conditional. `save: action(string)`: a typed action prop.
    const struct token_kind *before = self->pos ? &self->tokens.at[self->pos - 1].kind : nullptr;
    struct slice hint = {};
    if (other->kind == TOKEN_KIND_PUNCT && slice_is(other->punct, "="))
        hint = TEXT("; `==` compares, and only a statement assigns");
    else if (other->kind == TOKEN_KIND_IDENT && slice_is(other->ident, "if"))
        hint = TEXT("; a value chosen by a condition is `cond ? a : b`");
    else if (other->kind == TOKEN_KIND_PUNCT && slice_is(other->punct, "(") && before
             && before->kind == TOKEN_KIND_IDENT && slice_is(before->ident, "action"))
        hint = TEXT("; an action prop is declared `action`, and what it is called with is inferred");
    return parser_err(self, TEXT("syntax-expected-newline"),
                      format("expected end of line, found {}{}", parser_describe(other), hint), error);
}

// parser.rs:375-381
bool parser_block(struct parser *self,
                  bool (*item)(void *context, struct parser *, struct syntax_error *error), void *context,
                  struct syntax_error *error) {
    if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
        return true;
    parser_bump(self);
    return parser_block_rest(self, item, context, error);
}

// parser.rs:383-389
bool parser_block_rest(struct parser *self,
                       bool (*item)(void *context, struct parser *, struct syntax_error *error),
                       void *context, struct syntax_error *error) {
    // Only the block that holds a disabled item drops its result.
    bool ok = true, outer = self->disabled;
    self->disabled = false;
    while (ok && parser_block_more(self))
        ok = item(context, self, error);
    self->disabled = outer;
    return ok;
}

// parser.rs:391-405
bool parser_block_more(struct parser *self) {
    for (;;) {
        enum token_kind_kind kind = parser_peek_kind(self)->kind;
        if (kind == TOKEN_KIND_DEDENT) {
            parser_bump(self);
            return false;
        }
        if (kind == TOKEN_KIND_EOF)
            return false;
        if (kind != TOKEN_KIND_NEWLINE)
            return true;
        parser_bump(self);
    }
}

// Counts the items a block gives, to tell an empty block from one that has items.
struct required_items {
    bool (*item)(void *context, struct parser *, struct syntax_error *error);
    void *context;
    uint32_t count;
};

static bool required_item(void *context, struct parser *self, struct syntax_error *error) {
    struct required_items *items = context;
    items->count++;
    return items->item(items->context, self, error);
}

// parser.rs:407-422
bool parser_required_block(struct parser *self, struct syntax_span span, struct slice construct,
                           bool (*item)(void *context, struct parser *, struct syntax_error *error),
                           void *context, struct syntax_error *error) {
    struct required_items items = {item, context, 0};
    TRY(parser_block(self, required_item, &items, error));
    if (items.count)
        return true;
    *error = (struct syntax_error){TEXT("syntax-empty-block"),
                                   format("`{}` needs a non-empty indented body", construct), span};
    return false;
}

// parser.rs:432-434
bool parser_file_all(struct parser *self, struct ast_file *out, struct partial *error) {
    return parser_declarations(self, true, true, out, error);
}

// parser.rs:436-438
bool parser_file_all_raw(struct parser *self, struct ast_file *out, struct partial *error) {
    return parser_declarations(self, true, false, out, error);
}

// Whether a declaration of the file, a function, a shape or an action, is named `name`.
static bool file_declares(const struct ast_file *file, struct slice name) {
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    EACH (s, file->shapes)
        if (slice_equal(s->name, name))
            return true;
    EACH (c, file->components)
        EACH (a, c->actions)
            if (slice_equal(a->name, name))
                return true;
    return false;
}

// Whether a refused declaration or member of the parser names `name`.
static bool hidden_has(const struct parser *self, struct slice name) {
    EACH (h, self->hidden)
        if (slice_equal(h->name, name))
            return true;
    return false;
}

// Orders refusals by their place in the file.
static int syntax_error_by_place(const void *a, const void *b) {
    const struct syntax_error *x = a, *y = b;
    if (x->span.line != y->span.line)
        return x->span.line < y->span.line ? -1 : 1;
    return (x->span.col > y->span.col) - (x->span.col < y->span.col);
}

// parser.rs:443-568
bool parser_declarations(struct parser *self, bool recover, bool normalize, struct ast_file *out,
                         struct partial *error) {
    self->recover = recover;
    struct ast_file file = {};
    struct syntax_error_list errors = {};
    for (;;) {
        size_t start = self->pos;
        self->in_block = false;
        // The root is the first component of the app's own file.
        bool child = file.components.count || self->tokens.at[0].span.source_id != 0;
        bool declared = false;
        struct syntax_error declared_error = {};
        bool ok = parser_declaration(self, &file, &declared, &declared_error);
        if (child) {
            EACH (refused, self->recovered)
                parser_place_before_body(refused);
            if (!ok)
                parser_place_before_body(&declared_error);
        }
        struct syntax_error_list recovered = TAKE(&self->recovered);
        EXTEND(&errors, recovered);
        if (!ok) {
            PUSH(&errors, declared_error);
            if (!recover) {
                *error = parser_partial(self, (struct ast_file_option){}, errors);
                return false;
            }
            parser_refused(self, start, &file);
            // A declaration refused where it began is stepped past.
            if (self->pos == start)
                parser_bump(self);
            parser_skip_to_declaration(self);
            continue;
        }
        if (declared)
            continue;

        // At the end of the file. Whether a method's name is an action is the whole
        // component's to decide where another file may declare it (LLP 1091.002): in a members
        // block, and anywhere in a file whose components list members files.
        bool host = false;
        EACH (c, file.components)
            host |= c->members.lines.count > 0;
        struct deferred_list deferred = {};
        // A free call of a refused declaration's or member's name may be a call of it, as of one
        // that parsed.
        struct slice_syntax_error_migrate_edit_list_bool_tuple_list frees = TAKE(&self->free);
        EACH (f, frees) {
            if (file_declares(&file, f->first) || hidden_has(self, f->first))
                continue;
            if (f->fourth || host) {
                struct deferred d = {
                    .name = f->first, .if_action = false, .in_block = f->fourth, .error = f->second};
                PUSH(&deferred, d);
            } else {
                PUSH(&errors, f->second);
                EXTEND(&self->edits, f->third);
            }
        }
        struct syntax_error_list retired = TAKE(&self->retired);
        EXTEND(&errors, retired);
        struct slice_syntax_span_bool_triple_list methods = TAKE(&self->methods);
        EACH (m, methods) {
            struct slice n = m->first;
            struct slice call = slice_is(n, "length") ? TEXT(".length") : format(".{}(…)", n);
            struct syntax_error shadowed = {
                TEXT("syntax-method-shadowed"),
                format("rename this file's `{}`: `{}` is the built-in method, as in TypeScript, where a "
                       "function named `{}` never replaces it",
                       n, call, n),
                m->second};
            if (file_declares(&file, n)) {
                PUSH(&errors, shadowed);
            } else if (m->third || host) {
                shadowed.message = format(
                    "rename the action `{}`, which another of this component's files declares: `{}` is the "
                    "built-in method, as in TypeScript, where a function named `{}` never replaces it",
                    n, call, n);
                struct deferred d = {.name = n, .if_action = true, .in_block = m->third, .error = shadowed};
                PUSH(&deferred, d);
            }
        }
        if (file.components.count)
            EACH (p, file.properties) {
                struct syntax_error property = {TEXT("syntax-property-component"),
                                                TEXT("a property lives in the test file beside the app"),
                                                p->span};
                PUSH(&errors, property);
            }
        file.deferred = deferred;
        u32_syntax_span_syntax_span_pair_list_map_put(&self->names.expressions.value,
                                                      self->tokens.at[0].span.source_id,
                                                      TAKE(&self->expression_ranges));
        file.names = TAKE(&self->names);
        normalize_vnext_mark_noops(&file);
        if (!errors.count) {
            if (!normalize) {
                *out = file;
                return true;
            }
            struct syntax_error e = {};
            if (normalize_vnext_normalize_merged(&file, &e)) {
                *out = file;
                return true;
            }
            PUSH(&errors, e);
            *error = parser_partial(self, (struct ast_file_option){}, errors);
            return false;
        }
        SORT(&errors, syntax_error_by_place);
        bool checked = !self->first_refused && errors.count < parser_max_refusals;
        *error = parser_partial(self, (struct ast_file_option){checked, file}, errors);
        return false;
    }
}

// parser.rs:570-576
struct partial parser_partial(struct parser *self, struct ast_file_option file,
                              struct syntax_error_list errors) {
    struct partial partial = {};
    if (file.some)
        partial.file = BOX(file.value);
    partial.errors = errors;
    partial.hidden = TAKE(&self->hidden);
    return partial;
}
