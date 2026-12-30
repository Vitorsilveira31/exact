// contract/syntax/src/parser.rs
#include "syntax.h"

static bool parser_use_decl(struct parser *self, struct use_decl *out, struct syntax_error *error);
static bool parser_fn_decl(struct parser *self, struct fn_decl *out, struct syntax_error *error);

static const struct slice NON_CONTRACT_SUFFIXES[] = {
    TEXT(".ts"), TEXT(".tsx"), TEXT(".js"), TEXT(".mjs"), TEXT(".cjs"), TEXT(".json"),
};

static bool token_ends_line(const struct token_kind *kind) {
    return kind->kind == TOKEN_KIND_NEWLINE || kind->kind == TOKEN_KIND_INDENT
           || kind->kind == TOKEN_KIND_EOF;
}

// parser.rs:580-610
void parser_refused(struct parser *self, size_t start, const struct ast_file *file) {
    size_t end = start;
    while (end < self->tokens.count && !token_ends_line(&self->tokens.at[end].kind))
        end++;
    if (end == start || self->tokens.at[start].kind.kind != TOKEN_KIND_IDENT)
        return;
    struct slice word = self->tokens.at[start].kind.ident;
    if (slice_is(word, "use")) {
        for (size_t i = start + 1; i < end; i++) {
            const struct token_kind *token = &self->tokens.at[i].kind;
            if (token->kind == TOKEN_KIND_IDENT && slice_is(token->ident, "from"))
                break;
            if (token->kind == TOKEN_KIND_IDENT && !slice_is(token->ident, "as"))
                PUSH(&self->hidden, ((struct hidden){.name = token->ident, .kind = word}));
        }
        return;
    }
    if (end - start < 2)
        return;
    const struct token_kind *name = &self->tokens.at[start + 1].kind;
    if (slice_is(word, "component") && file->components.count == 0)
        self->first_refused = true;
    if (name->kind == TOKEN_KIND_IDENT)
        PUSH(&self->hidden, ((struct hidden){.name = name->ident, .kind = word}));
}

// parser.rs:615-630
void parser_skip_to_declaration(struct parser *self) {
    while (parser_peek_kind(self)->kind != TOKEN_KIND_EOF) {
        bool at_line_start = self->pos > 0
                             && (self->tokens.at[self->pos - 1].kind.kind == TOKEN_KIND_NEWLINE
                                 || self->tokens.at[self->pos - 1].kind.kind == TOKEN_KIND_DEDENT);
        if (at_line_start && parser_peek(self)->span.col == 1
            && parser_peek_kind(self)->kind == TOKEN_KIND_IDENT)
            return;
        parser_bump(self);
    }
}

static bool parser_slashdash_declaration(void *context, struct parser *p, bool *out,
                                         struct syntax_error *error) {
    (void)context;
    struct ast_file dummy = {};
    return parser_declaration(p, &dummy, out, error);
}

// parser.rs:633-778
bool parser_declaration(struct parser *self, struct ast_file *file, bool *out, struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_EOF) {
        *out = false;
        return true;
    }
    if (kind->kind == TOKEN_KIND_NEWLINE || parser_at_punct(self, TEXT(";"))) {
        parser_bump(self);
    } else if (parser_at_punct(self, TEXT("/-"))) {
        struct cst_mark_option mark = parser_mark(self);
        parser_bump(self);
        bool ignored = false;
        TRY(parser_discarding_bool(self, parser_slashdash_declaration, nullptr, &ignored, error));
        parser_finish(self, mark, SYNTAX_KIND_SLASHDASH_ITEM);
    } else if (parser_at_ident(self, TEXT("font"))) {
        struct font_decl font = {};
        TRY(parser_font_decl(self, &font, error));
        PUSH(&file->fonts, font);
    } else if (parser_at_ident(self, TEXT("sound"))) {
        struct sound_decl sound = {};
        TRY(parser_sound_decl(self, &sound, error));
        PUSH(&file->sounds, sound);
    } else if (parser_at_ident(self, TEXT("routes"))) {
        if (file->routes.some)
            return parser_err(self, TEXT("route-duplicate"),
                              TEXT("an app declares exactly one `routes` table"), error);
        struct routes_decl routes = {};
        TRY(parser_routes_decl(self, &routes, error));
        file->routes = (struct routes_decl_option){true, routes};
    } else if (parser_at_ident(self, TEXT("shape"))) {
        return parser_err(
            self, TEXT("syntax-legacy-shape"),
            TEXT("`shape Name` was retired in Contract Slate v1: write `type Name = { field: Type, ... }`"),
            error);
    } else if (parser_at_ident(self, TEXT("type"))) {
        struct ast_shape_decl shape = {};
        TRY(parser_slate_type_decl(self, &shape, error));
        PUSH(&file->shapes, shape);
    } else if (parser_at_ident(self, TEXT("collection"))) {
        TRY(parser_collection(self, ORDER_DIRECTIONS, error));
    } else if (parser_at_ident(self, TEXT("enum"))) {
        const struct lexer_token *third =
            self->pos + 2 < self->tokens.count ? &self->tokens.at[self->pos + 2] : nullptr;
        if (!third || third->kind.kind != TOKEN_KIND_PUNCT || !slice_is(third->kind.punct, "="))
            return parser_err(self, TEXT("syntax-legacy-enum"),
                              TEXT("legacy block `enum Name` was retired in Contract Slate v1: write "
                                   "`enum Name = Variant | Variant(field: Type)`"),
                              error);
        if (parser_is_slate_enum_eq_ahead(self)) {
            struct ast_enum_decl decl = {};
            TRY(parser_slate_enum_eq_decl(self, &decl, error));
            PUSH(&file->enums, decl);
        } else {
            struct syntax_span span = {};
            TRY(parser_expect_word(self, TEXT("enum"), &span, error));
            struct slice name = {};
            TRY(parser_named_ident(self, span, &name, error));
            TRY(parser_parse_enum_vocab(self, name, span, error));
        }
    } else if (parser_at_ident(self, TEXT("style"))) {
        TRY(parser_parse_style_vnext(self, file, error));
    } else if (parser_at_ident(self, TEXT("api"))) {
        TRY(parser_parse_api_decl(self, file, error));
    } else if (parser_at_ident(self, TEXT("assert"))) {
        TRY(parser_parse_assert_decl(self, error));
    } else if (parser_at_ident(self, TEXT("preview"))) {
        TRY(parser_parse_preview_decl(self, error));
    } else if (parser_at_ident(self, TEXT("app"))) {
        TRY(parser_parse_app_decl(self, error));
    } else if (parser_at_ident(self, TEXT("data"))) {
        TRY(parser_parse_data_decl(self, error));
    } else if (parser_at_ident(self, TEXT("decoration"))) {
        struct style_decl decoration = {};
        TRY(parser_decoration(self, &decoration, error));
        PUSH(&file->decorations, decoration);
    } else if (parser_at_ident(self, TEXT("atom"))) {
        struct style_decl atom = {};
        TRY(parser_atom(self, &atom, error));
        PUSH(&file->atoms, atom);
    } else if (parser_at_ident(self, TEXT("keyframes"))) {
        struct keyframes_decl decl = {};
        TRY(parser_keyframes_decl(self, &decl, error));
        EACH (first, file->keyframes)
            if (slice_equal(first->name, decl.name))
                return parser_duplicate(TEXT("keyframes"), decl.name, decl.span, first->span, error);
        PUSH(&file->keyframes, decl);
    } else if (parser_at_ident(self, TEXT("timeline"))) {
        struct syntax_span span = {};
        TRY(parser_expect_word(self, TEXT("timeline"), &span, error));
        struct slice name = {};
        TRY(parser_named_ident(self, span, &name, error));
        TRY(parser_newline(self, error));
        EACH (first, file->timelines)
            if (slice_equal(first->name, name))
                return parser_duplicate(TEXT("timeline"), name, span, first->span, error);
        PUSH(&file->timelines, ((struct timeline_decl){.name = name, .span = span}));
    } else if (parser_at_ident(self, TEXT("color-profile"))) {
        TRY(parser_color_profile(self, file, error));
    } else if (parser_at_ident(self, TEXT("theme"))) {
        TRY(parser_theme(self, file, error));
    } else if (parser_at_ident(self, TEXT("fn"))) {
        struct fn_decl decl = {};
        TRY(parser_fn_decl(self, &decl, error));
        PUSH(&file->fns, decl);
    } else if (parser_at_ident(self, TEXT("source"))) {
        struct source_decl decl = {};
        TRY(parser_source_decl(self, &decl, error));
        EACH (first, file->sources)
            if (slice_equal(first->name, decl.name))
                return parser_duplicate(TEXT("source"), decl.name, decl.span, first->span, error);
        PUSH(&file->sources, decl);
    } else if (parser_at_ident(self, TEXT("test"))) {
        struct test_decl test = {};
        TRY(parser_test_decl(self, &test, error));
        PUSH(&file->tests, test);
    } else if (parser_at_ident(self, TEXT("always")) || parser_at_ident(self, TEXT("after"))
               || parser_at_ident(self, TEXT("never"))) {
        struct property_decl property = {};
        TRY(parser_property_decl(self, &property, error));
        PUSH(&file->properties, property);
    } else if (kind->kind == TOKEN_KIND_IDENT && slice_list_has(STEPS_LAUNCH, kind->ident)) {
        struct test_steps_step line = {};
        TRY(parser_step(self, &line, error));
        if (!steps_is_launch(&line))
            return parser_err(
                self, TEXT("syntax-expected-declaration"),
                TEXT("only media preferences may lead a test file; MIDI preferences belong inside a test"),
                error);
        EACH (first, file->launch)
            if (steps_same_launch(first, &line))
                return parser_duplicate(TEXT("launch line"), steps_launch_word(&line),
                                        test_steps_step_span(&line), test_steps_step_span(first), error);
        PUSH(&file->launch, line);
    } else if (parser_at_ident(self, TEXT("component"))) {
        struct ast_component component = {};
        TRY(parser_component(self, &component, error));
        EACH (first, file->components)
            if (slice_equal(first->name, component.name))
                return parser_duplicate(TEXT("component"), component.name, component.span, first->span,
                                        error);
        PUSH(&file->components, component);
    } else if (parser_at_ident(self, TEXT("members"))) {
        struct ast_component block = {};
        TRY(parser_members_block(self, &block, error));
        if (file->members.some)
            return parser_duplicate(TEXT("members block"), block.name, block.span, file->members.value.span,
                                    error);
        file->members = (struct ast_component_option){true, block};
    } else if (parser_at_ident(self, TEXT("use"))) {
        struct use_decl decl = {};
        TRY(parser_use_decl(self, &decl, error));
        PUSH(&file->uses, decl);
    } else {
        struct bool_syntax_error_result_option continued =
            parser_continued_expression_bool(self, TEXT("syntax-expected-declaration"));
        if (continued.some) {
            if (!continued.value.ok) {
                *error = continued.value.error;
                return false;
            }
            *out = continued.value.value;
            return true;
        }
        return parser_err(
            self, TEXT("syntax-expected-declaration"),
            format("expected `routes`, `font`, `sound`, `type`, `enum`, `data`, `style`, "
                   "`decoration`, `atom`, `keyframes`, `timeline`, `color-profile`, `theme`, `fn`, "
                   "`source`, `use`, `component`, or `members`, found {}",
                   parser_describe(kind)),
            error);
    }
    *out = true;
    return true;
}

// parser.rs:784-860
// `use A, B as C from "./file.contract"` (LLP 1017 P8, LLP 1091 D2). Only a `.contract` file may
// be used: no TypeScript, no behaviours — data comes from the app's data source and formatting
// from the roster or a `fn` (LLP 1004 D4).
static bool parser_use_decl(struct parser *self, struct use_decl *out, struct syntax_error *error) {
    struct syntax_span span = {};
    TRY(parser_expect_word(self, TEXT("use"), &span, error));
    struct use_name_list names = {};
    if (parser_at_punct(self, TEXT("{"))) {
        TRY(parser_parse_grouped_use_names(self, span, &names, error));
    } else {
        for (;;) {
            struct slice_syntax_span_pair ident = {};
            TRY(parser_ident(self, &ident, error));
            if (names.count == 0)
                syntax_span_syntax_span_map_put(&self->names.names, span, ident.second);
            struct slice_option alias = {};
            if (parser_at_ident(self, TEXT("as"))) {
                parser_bump(self);
                struct slice_syntax_span_pair alias_ident = {};
                TRY(parser_ident(self, &alias_ident, error));
                alias = (struct slice_option){true, alias_ident.first};
            }
            PUSH(&names, ((struct use_name){.name = ident.first, .alias = alias, .span = ident.second}));
            if (!parser_eat_punct(self, TEXT(",")))
                break;
        }
    }
    struct syntax_span from = {};
    TRY(parser_expect_word(self, TEXT("from"), &from, error));
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind != TOKEN_KIND_STR)
        return parser_err(self, TEXT("syntax-expected-path"),
                          format("expected a file path in quotes, found {}", parser_describe(token)), error);
    struct slice path = token->str;
    parser_bump(self);
    // A relative path names a `.contract` file; `exact:name` and a
    // package name are resolved by the driver (LLP 1091 D8/D9). Any other
    // file — TypeScript, JavaScript, JSON — is never Contract's to load.
    bool relative = slice_starts(path, TEXT("./")) || slice_starts(path, TEXT("../"));
    bool other = false;
    EACH (suffix, LIST_AT(struct slice_list, NON_CONTRACT_SUFFIXES))
        other |= slice_ends(path, *suffix);
    if ((relative && !slice_ends(path, TEXT(".contract"))) || other) {
        *error = (struct syntax_error){
            TEXT("contract-no-imports"),
            format(
                "`use … from \"{}\"` is not admitted: only a `.contract` file may be used — data comes from "
                "the app's Rust data source and formatting from the stdlib roster",
                path),
            span};
        return false;
    }
    bool by_platform = parser_at_ident(self, TEXT("by"));
    if (by_platform) {
        parser_bump(self);
        struct syntax_span platform = {};
        TRY(parser_expect_word(self, TEXT("platform"), &platform, error));
        if (!relative) {
            *error = (struct syntax_error){
                TEXT("contract-use-path"),
                format(
                    "`by platform` chooses between files beside each other: name a `./` or `../` `.contract` "
                    "file, not `{}`",
                    path),
                span};
            return false;
        }
    }
    TRY(parser_newline(self, error));
    *out = (struct use_decl){.names = names, .path = path, .by_platform = by_platform, .span = span};
    return true;
}

// parser.rs:863-939
// `fn name(param: type, …): type = expr` (LLP 1017 P5).
static bool parser_fn_decl(struct parser *self, struct fn_decl *out, struct syntax_error *error) {
    struct syntax_span span = {};
    TRY(parser_expect_word(self, TEXT("fn"), &span, error));
    struct slice name = {};
    TRY(parser_named_ident(self, span, &name, error));
    struct syntax_span at = {};
    TRY(parser_expect_punct(self, TEXT("("), &at, error));
    struct syntax_ast_param_list params = {};
    while (!parser_at_punct(self, TEXT(")"))) {
        struct slice_syntax_span_pair ident = {};
        TRY(parser_ident(self, &ident, error));
        EACH (param, params)
            if (slice_equal(param->name, ident.first))
                return parser_duplicate(TEXT("function parameter"), ident.first, ident.second, param->span,
                                        error);
        TRY(parser_expect_punct(self, TEXT(":"), &at, error));
        struct type_expr ty = {};
        TRY(parser_type_expr(self, &ty, error));
        struct scalar_refinement_option refinement = {};
        TRY(parser_parse_optional_refinement(
            self,
            (struct refinement_target){.kind = REFINEMENT_TARGET_FN_PARAM,
                                       .fn_param = {.func = name, .param = ident.first}},
            &refinement, error));
        PUSH(&params,
             ((struct syntax_ast_param){.name = ident.first, .ty = {true, ty}, .span = ident.second}));
        if (!parser_eat_punct(self, TEXT(",")))
            break;
    }
    TRY(parser_expect_punct(self, TEXT(")"), &at, error));
    if (parser_at_punct(self, TEXT(":")))
        return parser_err(self, TEXT("syntax-legacy-fn-return"),
                          TEXT("legacy `: ReturnType` on `fn` was retired in Contract Slate v1: write "
                               "`fn name(...) -> ReturnType`"),
                          error);
    TRY(parser_expect_punct(self, TEXT("->"), &at, error));
    struct type_expr ret = {};
    TRY(parser_type_expr(self, &ret, error));
    struct scalar_refinement_option ret_refinement = {};
    TRY(parser_parse_optional_refinement(
        self, (struct refinement_target){.kind = REFINEMENT_TARGET_FN_RET, .fn_ret = {.func = name}},
        &ret_refinement, error));
    if (parser_at_punct(self, TEXT("{")))
        return parser_err(
            self, TEXT("syntax-legacy-brace-block"),
            TEXT("braced `{ ... }` `fn` bodies were retired in Contract Slate v1: write "
                 "`fn name(...) -> Ret = expr` or `fn name(...) -> Ret:` with an indented body"),
            error);
    struct expr body = {};
    if (parser_eat_block_colon(self)) {
        TRY(parser_newline(self, error));
        if (parser_peek_kind(self)->kind != TOKEN_KIND_INDENT)
            return parser_err(self, TEXT("syntax-empty-block"),
                              TEXT("`fn` body after `:` needs an indented block"), error);
        parser_bump(self);
        TRY(parser_parse_indented_fn_body(self, &body, error));
    } else {
        TRY(parser_expect_punct(self, TEXT("="), &at, error));
        // LLP 1116.017 D2: the body may start on the next line, indented: one
        // expression, as after `= (`.
        if (parser_peek_kind(self)->kind == TOKEN_KIND_NEWLINE
            && parser_peek2(self)->kind == TOKEN_KIND_INDENT) {
            parser_bump(self);
            parser_bump(self);
            TRY(parser_parse_indented_fn_body(self, &body, error));
        } else {
            TRY(parser_on_its_line(self, TEXT("fn"), error));
            TRY(parser_expr(self, &body, error));
            TRY(parser_newline(self, error));
        }
    }
    *out = (struct fn_decl){.name = name, .params = params, .ret = ret, .body = body, .span = span};
    return true;
}
