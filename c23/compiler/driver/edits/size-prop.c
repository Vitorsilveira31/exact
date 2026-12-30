// contract/cli/src/edits/size_prop.rs
#include "../driver.h"

// The text that a token is read from, and the word that ends a run of tokens.
struct size_prop_word {
    struct slice text;
    struct slice word;
};

static bool size_prop_ends_at_newline(void *context, struct raw_token token) {
    (void)context;
    return token.kind == RAW_KIND_NEWLINE;
}

static bool size_prop_ends_at_word(void *context, struct raw_token token) {
    const struct size_prop_word *w = context;
    return slice_equal(raw_token_text(token, w->text), w->word);
}

static bool size_prop_ends_at_newline_or_word(void *context, struct raw_token token) {
    const struct size_prop_word *w = context;
    return token.kind == RAW_KIND_NEWLINE || slice_equal(raw_token_text(token, w->text), w->word);
}

static int size_prop_by_start(const void *a, const void *b) {
    const struct text_replacement *x = a, *y = b;
    return (x->start > y->start) - (x->start < y->start);
}

// Whether the call at `span` is a `use` of `name`: its own span or one of its arguments' is `span`.
static bool size_prop_calls_here(const struct ast_node *node, struct slice name, struct syntax_span span) {
    if (node->kind != AST_NODE_USE || !slice_equal(node->use.name, name))
        return false;
    if (syntax_span_equal(node->use.span, span))
        return true;
    EACH (arg, node->use.args)
        if (syntax_span_equal(arg->span, span))
            return true;
    return false;
}

static bool size_prop_expr_mentions_style(const struct expr *value) {
    EACH (e, expr_walk(value))
        if ((*e)->kind == EXPR_IDENT && slice_equal((*e)->ident.name, TEXT("style")))
            return true;
    return false;
}

static bool size_prop_has_prop(const struct ast_component *component, struct slice name) {
    EACH (p, component->props)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

// size_prop.rs:15-65
struct diagnostic_fix_option size_prop_fix(const struct compile_error *error, struct slice file_display,
                                           struct slice text, struct file_fix_cache *cache) {
    struct slice_option name_option =
        rewrite_extract_backticked_after(error->message, TEXT("declare `style: sizing?` in `"));
    if (!name_option.some)
        return (struct diagnostic_fix_option){};
    struct slice name = name_option.value;
    struct ast_file file = {};
    struct partial partial_error = {};
    if (!parser_parse_source_partial_raw(text, error->span.source_id, &file, &partial_error))
        return (struct diagnostic_fix_option){};
    // The message names the declaration. A call by another name means another file's.
    bool called = false;
    EACH (c, file.components)
        EACH (node, ast_node_walk(c->view))
            if (!called && size_prop_calls_here(*node, name, error->span))
                called = true;
    if (!called)
        return (struct diagnostic_fix_option){};
    const struct ast_component *component = size_prop_named(&file, name);
    if (!component)
        return (struct diagnostic_fix_option){};
    struct size_prop_code code = size_prop_code_new(text);
    struct text_replacement_list replacements = {};
    struct text_replacement_option declared = size_prop_code_declare(&code, component);
    if (!declared.some)
        return (struct diagnostic_fix_option){};
    PUSH(&replacements, declared.value);
    struct syntax_span_ast_attr_list_pair_option outer_pair = size_prop_outer(component->view);
    if (!outer_pair.some)
        return (struct diagnostic_fix_option){};
    struct text_replacement_option placed_at = size_prop_code_place(&code, outer_pair.value);
    if (!placed_at.some)
        return (struct diagnostic_fix_option){};
    PUSH(&replacements, placed_at.value);
    // The props can stand below the view.
    SORT(&replacements, size_prop_by_start);
    struct slice edited = text;
    (void)edits_apply_replacements(&edited, text_replacement_list_clone(replacements));
    struct ast_file edited_file = {};
    struct partial edited_partial = {};
    if (!parser_parse_source_partial_raw(edited, 0, &edited_file, &edited_partial))
        return (struct diagnostic_fix_option){};
    const struct ast_component *edited_component = size_prop_named(&edited_file, name);
    if (!edited_component)
        return (struct diagnostic_fix_option){};
    bool placed = false;
    if (size_prop_has_prop(edited_component, TEXT("style"))) {
        struct syntax_span_ast_attr_list_pair_option edited_outer = size_prop_outer(edited_component->view);
        if (!edited_outer.some)
            return (struct diagnostic_fix_option){};
        EACH (a, edited_outer.value.second)
            if (slice_equal(a->name, STYLE_LIST_ATTR) && size_prop_expr_mentions_style(&a->value))
                placed = true;
    }
    if (!placed)
        return (struct diagnostic_fix_option){};
    struct file_replacement file_edit = {file_display, file_fix_cache_revision(cache, text), replacements};
    struct file_replacement_list files = {};
    PUSH(&files, file_edit);
    return (struct diagnostic_fix_option){
        true, {format("Let calls size `{}`", name), FIX_APPLICABILITY_POSSIBLY_WRONG, files}};
}

// size_prop.rs:67-69
const struct ast_component *size_prop_named(const struct ast_file *file, struct slice name) {
    EACH (c, file->components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

// size_prop.rs:72-78
// Where a view's one outer element is, and its attributes.
struct syntax_span_ast_attr_list_pair_option size_prop_outer(struct ast_node_list view) {
    if (view.count != 1)
        return (struct syntax_span_ast_attr_list_pair_option){};
    const struct ast_node *node = &view.at[0];
    switch (node->kind) {
    case AST_NODE_LET:
        return size_prop_outer(node->let.body);
    case AST_NODE_WITH_STYLE:
        return size_prop_outer(node->with_style.body);
    case AST_NODE_ELEMENT:
        return (struct syntax_span_ast_attr_list_pair_option){true,
                                                              {node->element.span, node->element.attrs}};
    default:
        return (struct syntax_span_ast_attr_list_pair_option){};
    }
}

// size_prop.rs:87-91
// A file's tokens without spacing and comments. Line ends stay.
struct size_prop_code size_prop_code_new(struct slice text) {
    struct raw_token_list tokens = lex_raw_scan_raw(text);
    RETAIN(token, &tokens, token->kind == RAW_KIND_NEWLINE || !raw_token_is_trivia(*token));
    return (struct size_prop_code){text, tokens};
}

// size_prop.rs:93-97
bool size_prop_code_is(const struct size_prop_code *self, size_t at, struct slice word) {
    return at < self->tokens.count && slice_equal(raw_token_text(self->tokens.at[at], self->text), word);
}

// size_prop.rs:99-102
struct size_option size_prop_code_at(const struct size_prop_code *self, struct syntax_span span) {
    for (uint32_t i = 0; i < self->tokens.count; i++)
        if (self->tokens.at[i].line == span.line && self->tokens.at[i].col == span.col)
            return (struct size_option){true, i};
    return (struct size_option){};
}

// size_prop.rs:105-118
// The first of `ends` after `start` that no bracket encloses.
struct size_option size_prop_code_end(const struct size_prop_code *self, size_t start,
                                      bool (*ends)(void *context, struct raw_token), void *context) {
    size_t depth = 0;
    for (size_t at = start; at < self->tokens.count; at++) {
        struct raw_token token = self->tokens.at[at];
        if (depth == 0 && ends(context, token))
            return (struct size_option){true, at};
        struct slice text = raw_token_text(token, self->text);
        if (slice_in(text, "(", "[", "{")) {
            depth++;
        } else if (slice_in(text, ")", "]", "}")) {
            if (depth == 0)
                return (struct size_option){};
            depth--;
        }
    }
    if (depth != 0)
        return (struct size_option){};
    return (struct size_option){true, self->tokens.count};
}

// size_prop.rs:121-132
// Write `added` last in the list that opens at `open` and ends at `close`.
struct text_replacement_option size_prop_code_append(const struct size_prop_code *self, size_t open,
                                                     struct slice close, struct slice added) {
    struct size_prop_word word = {self->text, close};
    struct size_option end = size_prop_code_end(self, open + 1, size_prop_ends_at_word, &word);
    if (!end.some)
        return (struct text_replacement_option){};
    size_t last = 0;
    bool found = false;
    for (size_t at = end.value; at > open && !found; at--)
        if (self->tokens.at[at - 1].kind != RAW_KIND_NEWLINE) {
            last = at - 1;
            found = true;
        }
    if (!found)
        return (struct text_replacement_option){};
    struct slice comma = TEXT(", ");
    if (last == open)
        comma = TEXT("");
    else if (slice_is(raw_token_text(self->tokens.at[last], self->text), ","))
        comma = TEXT(" ");
    return (struct text_replacement_option){true,
                                            size_prop_code_insert(self, last, format("{}{}", comma, added))};
}

// size_prop.rs:134-141
struct text_replacement size_prop_code_insert(const struct size_prop_code *self, size_t after,
                                              struct slice text) {
    size_t end = self->tokens.at[after].end;
    return (struct text_replacement){end, end, text};
}

// size_prop.rs:143-163
struct text_replacement_option size_prop_code_declare(const struct size_prop_code *self,
                                                      const struct ast_component *component) {
    struct slice prop = TEXT("style: sizing?");
    size_t name = 0;
    bool found = false;
    for (size_t at = 1; at < self->tokens.count && !found; at++)
        if (size_prop_code_is(self, at - 1, TEXT("component"))
            && size_prop_code_is(self, at, component->name)) {
            name = at;
            found = true;
        }
    if (!found)
        return (struct text_replacement_option){};
    if (size_prop_code_is(self, name + 1, TEXT("(")))
        return size_prop_code_append(self, name + 1, TEXT(")"), prop);
    if (!component->props.count)
        return (struct text_replacement_option){true,
                                                size_prop_code_insert(self, name, format("({})", prop))};
    // A `props` block, or `in` lines: one more line like the last.
    const struct syntax_ast_param *last = &component->props.at[component->props.count - 1];
    struct size_option last_at = size_prop_code_at(self, last->span);
    if (!last_at.some)
        return (struct text_replacement_option){};
    size_t start = self->tokens.at[last_at.value].start;
    uint32_t newline = slice_rfind(slice_to(self->text, start), TEXT("\n"));
    size_t line = newline == NONE ? 0 : newline + 1;
    struct slice before = slice_range(self->text, line, start);
    if (!slice_in(slice_trim(before), "", "in"))
        return (struct text_replacement_option){};
    struct size_option end = size_prop_code_end(self, last_at.value, size_prop_ends_at_newline, nullptr);
    if (!end.some)
        return (struct text_replacement_option){};
    return (struct text_replacement_option){
        true, size_prop_code_insert(self, end.value - 1, format("\n{}{}", before, prop))};
}

// size_prop.rs:165-185
struct text_replacement_option size_prop_code_place(const struct size_prop_code *self,
                                                    struct syntax_span_ast_attr_list_pair arg1) {
    struct slice style = TEXT("style=[style]");
    const struct ast_attr *list = nullptr;
    EACH (a, arg1.second)
        if (!list && slice_equal(a->name, STYLE_LIST_ATTR))
            list = a;
    if (list) {
        struct size_option list_at = size_prop_code_at(self, list->span);
        if (!list_at.some)
            return (struct text_replacement_option){};
        size_t open = list_at.value + 2;
        if (!size_prop_code_is(self, open, TEXT("[")))
            return (struct text_replacement_option){};
        return size_prop_code_append(self, open, TEXT("]"), TEXT("style"));
    }
    struct size_option tag_at = size_prop_code_at(self, arg1.first);
    if (!tag_at.some)
        return (struct text_replacement_option){};
    size_t tag = tag_at.value;
    if (size_prop_code_is(self, tag + 1, TEXT("("))
        && self->tokens.at[tag].end == self->tokens.at[tag + 1].start)
        return size_prop_code_append(self, tag + 1, TEXT(")"), style);
    struct size_prop_word word = {self->text, TEXT("{")};
    struct size_option end_at = size_prop_code_end(self, tag + 1, size_prop_ends_at_newline_or_word, &word);
    if (!end_at.some)
        return (struct text_replacement_option){};
    size_t end = end_at.value;
    if (size_prop_code_is(self, end - 1, TEXT(":")))
        end--;
    return (struct text_replacement_option){true, size_prop_code_insert(self, end - 1, format(" {}", style))};
}
