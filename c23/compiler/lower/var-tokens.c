// contract/lower/src/var_tokens.rs
#include "lower.h"

struct var_tokens_rows_context {
    const struct var_tokens_tokens *tokens;
    struct rewritten *out;
};

struct var_tokens_input_context {
    struct syntax_span_set published;
    const struct var_tokens_tokens *tokens;
    struct rewritten *out;
};

struct var_tokens_carry_context {
    struct file_tokens *file;
    struct syntax_span_set own;
    struct syntax_span_set said;
    struct ast_attr_list carried_rows;
    struct syntax_span_slice_pair_list fallbacks;
};

static struct syntax_span_set file_tokens_own_literals(struct file_tokens *self);
static void var_tokens_rewrite_element_attrs(struct ast_node_list *nodes,
                                             void (*write_attrs)(void *context, struct ast_attr_list *),
                                             void *context);
static bool var_tokens_is_carried_candidate(const struct ast_attr *a, struct file_tokens *file);
static struct expr_rewritten_pair_option var_tokens_carried_value(const struct ast_attr *a,
                                                                  struct file_tokens *file);
static struct slice_option var_tokens_design_text(const struct ast_file *file);
static bool var_tokens_is_foreign(void *context, struct syntax_span span);
static bool var_tokens_any_span(void *context, struct syntax_span span);
static bool var_tokens_names_var(struct slice text);
static void own_literals_view(struct ast_node_list view, struct syntax_span_set *set);
static void var_tokens_write_carried(void *context, struct ast_attr_list *attrs);
static void var_tokens_rows_attrs(void *context, struct ast_attr_list *attrs);
static bool var_tokens_row_kept(struct ast_attr *a, const struct var_tokens_tokens *tokens,
                                struct rewritten *out);
static void var_tokens_rewrite_input(void *context, struct expr *e);
static void var_tokens_rewrite_component_inputs(struct ast_component *c,
                                                struct var_tokens_input_context *ctx);
static void var_tokens_carry_attrs(void *context, struct ast_attr_list *attrs);

// var_tokens.rs:49-105
struct var_tokens_tokens var_tokens_tokens_from_parsed(bool design_present,
                                                       const struct design *parsed_design, bool design_parsed,
                                                       struct design_source_list packages,
                                                       const struct theme_decl *theme,
                                                       const struct folding *pre_folded) {
    bool designed = design_present || theme != nullptr || packages.count != 0;
    if (pre_folded) {
        struct slice_measure_kind_option_pair_list names = {};
        uint32_t count = pre_folded->design.tokens.count < pre_folded->tokens.count
                             ? pre_folded->design.tokens.count
                             : pre_folded->tokens.count;
        for (uint32_t i = 0; i < count; i++) {
            struct slice name = pre_folded->design.tokens.at[i].name.value;
            if (slice_starts(name, PARAMS_PREFIX))
                continue;
            struct slice_measure_kind_option_pair pair = {name, {true, pre_folded->tokens.at[i].kind}};
            PUSH(&names, pair);
        }
        return (struct var_tokens_tokens){.names = names, .designed = designed, .parsed = design_parsed};
    }
    struct design_option own = {};
    if (design_present) {
        if (parsed_design)
            own = (struct design_option){true, design_clone(parsed_design)};
    } else if (theme) {
        own = (struct design_option){true, theme_inline_design(theme)};
    }
    struct design_option_lower_error_list_pair merged_pair = packages_merge(own, packages);
    if (!merged_pair.first.some)
        return (struct var_tokens_tokens){.designed = designed, .parsed = design_parsed};
    struct design merged = merged_pair.first.value;
    struct slice_list texts = {};
    EACH (token, merged.tokens)
        PUSH(&texts, token->name.value);
    theme_stand_in_profiles(&merged);
    struct folding checked = {};
    struct forma_diagnostic_list errors = {};
    bool checks = forma_check_design(merged, theme_vocab_ref(), &checked, &errors)
                  && checked.tokens.count == texts.count;
    struct slice_measure_kind_option_pair_list names = {};
    for (uint32_t i = 0; i < texts.count; i++) {
        struct slice name = texts.at[i];
        if (slice_starts(name, PARAMS_PREFIX))
            continue;
        struct slice_measure_kind_option_pair pair = {name, {}};
        if (checks)
            pair.second = (struct measure_kind_option){true, checked.tokens.at[i].kind};
        PUSH(&names, pair);
    }
    return (struct var_tokens_tokens){.names = names, .designed = designed, .parsed = design_parsed};
}

// var_tokens.rs:109-129
struct var_tokens_tokens var_tokens_tokens_of(struct slice_option design, struct design_source_list packages,
                                              const struct theme_decl *theme) {
    struct design parsed_design = {};
    struct forma_diagnostic_list errors = {};
    bool parsed = true;
    if (design.some)
        parsed = syntax_parse(design.value, &parsed_design, &errors);
    return var_tokens_tokens_from_parsed(design.some, (parsed && design.some) ? &parsed_design : nullptr,
                                         parsed, packages, theme, nullptr);
}

// var_tokens.rs:169-175
struct slice_list var_tokens_tokens_matching(const struct var_tokens_tokens *self,
                                             struct measure_kind_list kinds) {
    struct slice_list out = {};
    for (uint32_t i = 0; i < self->names.count; i++) {
        const struct slice_measure_kind_option_pair *pair = &self->names.at[i];
        bool wanted = !pair->second.some;
        for (uint32_t k = 0; !wanted && k < kinds.count; k++)
            wanted = kinds.at[k] == pair->second.value;
        if (wanted)
            PUSH(&out, pair->first);
    }
    return out;
}

// var_tokens.rs:177-179
bool var_tokens_tokens_declares(const struct var_tokens_tokens *self, struct slice name) {
    if (!self->parsed)
        return true;
    for (uint32_t i = 0; i < self->names.count; i++)
        if (slice_equal(self->names.at[i].first, name))
            return true;
    return false;
}

// var_tokens.rs:206-228
struct rewritten var_tokens_rewrite_rows(struct ast_file *file, const struct var_tokens_tokens *tokens) {
    struct rewritten out = {};
    EACH (s, file->styles)
        var_tokens_rows(&s->attrs, tokens, &out);
    EACH (s, file->decorations)
        var_tokens_rows(&s->attrs, tokens, &out);
    EACH (s, file->atoms)
        var_tokens_rows(&s->attrs, tokens, &out);
    if (file->keyframes.count) {
        struct var_tokens_tokens design = *tokens;
        design.properties = (struct slice_slice_syntax_span_pair_map){};
        EACH (k, file->keyframes)
            EACH (frame, k->frames)
                var_tokens_rows(&frame->attrs, &design, &out);
    }
    bindings_rewrite(file, tokens, &out);
    struct var_tokens_rows_context ctx = {tokens, &out};
    EACH (c, file->components)
        var_tokens_rewrite_element_attrs(&c->view, var_tokens_rows_attrs, &ctx);
    if (file->members.some)
        var_tokens_rewrite_element_attrs(&file->members.value.view, var_tokens_rows_attrs, &ctx);
    return out;
}

// var_tokens.rs:232-251
struct rewritten var_tokens_rewrite_inputs(struct ast_file *file, const struct var_tokens_tokens *tokens) {
    struct syntax_span_set published = bindings_published_inputs(file);
    struct rewritten out = {};
    bindings_check_scoped_inputs(file, tokens, &out);
    struct var_tokens_input_context ctx = {published, tokens, &out};
    EACH (f, file->fns)
        var_tokens_rewrite_input(&ctx, &f->body);
    EACH (c, file->components)
        var_tokens_rewrite_component_inputs(c, &ctx);
    if (file->members.some)
        var_tokens_rewrite_component_inputs(&file->members.value, &ctx);
    return out;
}

// var_tokens.rs:264-272
void var_tokens_note(struct lower_cx *cx, const struct ast_file *file) {
    struct var_tokens_noted noted = {};
    noted.design = var_tokens_design_text(file);
    noted.packages = design_source_list_clone(file->package_designs);
    if (file->theme.some)
        noted.theme = (struct theme_decl_option){true, theme_decl_clone(&file->theme.value)};
    cx->var_design = (struct var_tokens_noted_option){true, noted};
}

// var_tokens.rs:285-294
struct file_tokens file_tokens_new(const struct ast_file *file) {
    return (struct file_tokens){.file = file};
}

// var_tokens.rs:296-298
struct ast_attr_list file_tokens_carried_rows(struct file_tokens *self) {
    return self->carried_rows;
}

// var_tokens.rs:300-310
const struct var_tokens_tokens *file_tokens_get(struct file_tokens *self) {
    if (!self->tokens.some) {
        struct var_tokens_tokens tokens =
            var_tokens_tokens_of(var_tokens_design_text(self->file), self->file->package_designs,
                                 self->file->theme.some ? &self->file->theme.value : nullptr);
        var_tokens_tokens_declare_elements(&tokens, self->file);
        self->tokens = (struct var_tokens_tokens_option){true, tokens};
    }
    return &self->tokens.value;
}

// var_tokens.rs:312-329
static struct syntax_span_set file_tokens_own_literals(struct file_tokens *self) {
    if (!self->own.some) {
        struct syntax_span_set set = {};
        EACH (c, self->file->components)
            own_literals_view(c->view, &set);
        if (self->file->members.some)
            own_literals_view(self->file->members.value.view, &set);
        self->own = (struct syntax_span_set_option){true, set};
    }
    return self->own.value;
}

// var_tokens.rs:332-341
static void var_tokens_rewrite_element_attrs(struct ast_node_list *nodes,
                                             void (*write_attrs)(void *context, struct ast_attr_list *),
                                             void *context) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT)
            write_attrs(context, &node->element.attrs);
        struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
        for (uint32_t i = 0; i < lists.count; i++)
            var_tokens_rewrite_element_attrs(lists.at[i], write_attrs, context);
    }
}

// var_tokens.rs:343-368
bool var_tokens_mentions(const struct expr *e, bool (*at)(void *context, struct syntax_span), void *context) {
    switch (e->kind) {
    case EXPR_STR:
        return var_tokens_names_var(e->str.text) && at(context, e->str.span);
    case EXPR_TEMPLATE:
        for (uint32_t i = 0; i < e->template.parts.count; i++) {
            const struct template_part *part = &e->template.parts.at[i];
            if (part->kind == TEMPLATE_PART_TEXT) {
                if (var_tokens_names_var(part->text) && at(context, e->template.span))
                    return true;
            } else if (var_tokens_mentions(&part->expr, at, context)) {
                return true;
            }
        }
        return false;
    case EXPR_TERNARY:
        return var_tokens_mentions(e->ternary.yes, at, context)
               || var_tokens_mentions(e->ternary.no, at, context);
    case EXPR_MATCH:
        return var_tokens_mentions(e->match.some, at, context)
               || var_tokens_mentions(e->match.none, at, context);
    case EXPR_LET:
        return var_tokens_mentions(e->let.value, at, context)
               || var_tokens_mentions(e->let.body, at, context);
    case EXPR_BINARY:
        return e->binary.op == BIN_OP_ADD
               && (var_tokens_mentions(e->binary.left, at, context)
                   || var_tokens_mentions(e->binary.right, at, context));
    case EXPR_ENUM_MATCH:
        for (uint32_t i = 0; i < e->enum_match.arms.count; i++)
            if (var_tokens_mentions(&e->enum_match.arms.at[i].body, at, context))
                return true;
        return false;
    case EXPR_TYPED:
        return var_tokens_mentions(e->typed.value, at, context);
    default:
        return false;
    }
}

// var_tokens.rs:371-380
// Whether `a` is a style row carrying a foreign `var()` outside a `let` value.
static bool var_tokens_is_carried_candidate(const struct ast_attr *a, struct file_tokens *file) {
    // Index the file's literals only when a style actually mentions var().
    if (!tags_style(a->name) || !var_tokens_mentions(&a->value, var_tokens_is_foreign, file))
        return false;
    struct expr_ref_list refs = expr_walk(&a->value);
    for (uint32_t i = 0; i < refs.count; i++) {
        const struct expr *e = refs.at[i];
        if (e->kind == EXPR_LET && var_tokens_mentions(e->let.value, var_tokens_is_foreign, file))
            return false;
    }
    return true;
}

// var_tokens.rs:384-392
// A fallback is dropped only when a declared token replaces its call. Refused rows keep their
// authored text for the diagnostic in `carried`.
static struct expr_rewritten_pair_option var_tokens_carried_value(const struct ast_attr *a,
                                                                  struct file_tokens *file) {
    if (!var_tokens_is_carried_candidate(a, file))
        return (struct expr_rewritten_pair_option){};
    struct expr written = expr_clone(&a->value);
    struct rewritten out = {};
    struct var_tokens_why_slice_syntax_span_triple_option refused = {};
    var_tokens_value(&written, file_tokens_get(file), VAR_TOKENS_MODE_ROW, &out, &refused);
    if (refused.some || expr_equal(&written, &a->value))
        return (struct expr_rewritten_pair_option){};
    return (struct expr_rewritten_pair_option){true, {written, out}};
}

// var_tokens.rs:396-404
void var_tokens_carry_view(struct ast_node_list *view, struct file_tokens *file) {
    var_tokens_rewrite_element_attrs(view, var_tokens_write_carried, file);
}

// var_tokens.rs:411-454
struct types_checked_option_syntax_span_slice_pair_list_pair var_tokens_carry(
    const struct types_checked *checked, struct file_tokens *file) {
    bool will_change = false;
    struct ast_node_ref_list nodes = ast_node_walk(checked->expanded.root.view);
    for (uint32_t i = 0; i < nodes.count && !will_change; i++) {
        const struct ast_node *node = nodes.at[i];
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        for (uint32_t j = 0; j < node->element.attrs.count && !will_change; j++)
            will_change = var_tokens_carried_value(&node->element.attrs.at[j], file).some;
    }
    if (!will_change)
        return (struct types_checked_option_syntax_span_slice_pair_list_pair){};
    struct types_checked next = types_checked_clone(checked);
    struct var_tokens_carry_context ctx = {.file = file, .own = file_tokens_own_literals(file)};
    var_tokens_rewrite_element_attrs(&next.expanded.root.view, var_tokens_carry_attrs, &ctx);
    file->carried_rows = ctx.carried_rows;
    return (struct types_checked_option_syntax_span_slice_pair_list_pair){{true, next}, ctx.fallbacks};
}

// var_tokens.rs:458-460
void var_tokens_write_names(struct expr *e, const struct var_tokens_tokens *tokens) {
    struct rewritten out = {};
    struct var_tokens_why_slice_syntax_span_triple_option refused = {};
    var_tokens_value(e, tokens, VAR_TOKENS_MODE_ROW, &out, &refused);
}

// var_tokens.rs:466-492
bool var_tokens_carried(struct lower_cx *cx, const struct ast_attr *a, struct lower_error *error) {
    if (!tags_style(a->name) || !var_tokens_mentions(&a->value, var_tokens_any_span, nullptr))
        return true;
    if (!cx->var_design.some)
        return true;
    struct var_tokens_noted *noted = &cx->var_design.value;
    if (!noted->tokens.some)
        noted->tokens = (struct var_tokens_tokens_option){
            true, var_tokens_tokens_of(noted->design, noted->packages,
                                       noted->theme.some ? &noted->theme.value : nullptr)};
    const struct var_tokens_tokens *tokens = &noted->tokens.value;
    struct rewritten out = {};
    struct var_tokens_why_slice_syntax_span_triple_option refused = {};
    struct expr written = expr_clone(&a->value);
    var_tokens_value(&written, tokens, VAR_TOKENS_MODE_ROW, &out, &refused);
    if (!refused.some)
        return true;
    *error = var_tokens_refusal(a, refused.value.first, refused.value.second, refused.value.third, tokens);
    return false;
}

// var_tokens.rs:495-508
struct lower_error_option var_tokens_fallback_warning(struct syntax_span_slice_pair_list fallbacks) {
    if (!fallbacks.count)
        return (struct lower_error_option){};
    struct syntax_span span = fallbacks.at[0].first;
    struct slice call = fallbacks.at[0].second;
    struct slice name = var_tokens_call_name(call);
    uint32_t more = fallbacks.count - 1;
    struct slice others = TEXT("");
    if (more == 1)
        others = TEXT("; one other `var()` in this app has a fallback, ignored likewise");
    else if (more > 1)
        others = format("; {} other `var()`s in this app have fallbacks, ignored likewise", more);
    struct slice message =
        format("`{}`: `{}` is a token of the design, so the fallback is never used and is ignored "
               "(Exact never leaves a token undefined): write `var(--{})`{}",
               call, name, name, others);
    return (struct lower_error_option){true, {TEXT("forma-var-fallback"), message, span}};
}

// var_tokens.rs:510-514
struct slice var_tokens_call_name(struct slice call) {
    struct slice inner = call.length >= 4 ? slice_from(call, 4) : (struct slice){};
    inner = slice_trim_start(inner);
    struct slice rest = {};
    if (slice_strip_prefix(inner, TEXT("--"), &rest))
        inner = rest;
    uint32_t end = 0;
    while (end < inner.length && inner.at[end] != ',' && inner.at[end] != ')')
        end++;
    return slice_trim(slice_to(inner, end));
}

// var_tokens.rs:516-527
void var_tokens_arguments(struct ast_node_list *list, void (*rewrite)(void *context, struct expr *),
                          void *context) {
    EACH (node, *list) {
        if (node->kind == AST_NODE_USE) {
            EACH (a, node->use.args)
                rewrite(context, &a->value);
        }
        struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
        for (uint32_t i = 0; i < lists.count; i++)
            var_tokens_arguments(lists.at[i], rewrite, context);
    }
}

// var_tokens.rs:531-546
void var_tokens_rows(struct ast_attr_list *list, const struct var_tokens_tokens *tokens,
                     struct rewritten *out) {
    RETAIN(a, list, var_tokens_row_kept(a, tokens, out));
}

// Keeps a style row, rewriting its `var()`s; a refused one is recorded in `out` and dropped.
static bool var_tokens_row_kept(struct ast_attr *a, const struct var_tokens_tokens *tokens,
                                struct rewritten *out) {
    if (!tags_style(a->name))
        return true;
    struct var_tokens_why_slice_syntax_span_triple_option refused = {};
    var_tokens_value(&a->value, tokens, VAR_TOKENS_MODE_ROW, out, &refused);
    if (!refused.some)
        return true;
    struct lower_error error =
        var_tokens_refusal(a, refused.value.first, refused.value.second, refused.value.third, tokens);
    PUSH(&out->refused, error);
    return false;
}

static struct slice_option var_tokens_design_text(const struct ast_file *file) {
    if (!file->design.some)
        return (struct slice_option){};
    return (struct slice_option){true, file->design.value.text};
}

static bool var_tokens_is_foreign(void *context, struct syntax_span span) {
    return !syntax_span_set_has(file_tokens_own_literals(context), span);
}

static bool var_tokens_any_span(void *context, struct syntax_span span) {
    (void)context;
    (void)span;
    return true;
}

// Whether the text holds `var(` in any letter case, as the bytes of Rust's `eq_ignore_ascii_case`.
static bool var_tokens_names_var(struct slice text) {
    static const char CALL[] = "var(";
    for (uint32_t i = 0; i + 4 <= text.length; i++) {
        uint32_t k = 0;
        while (k < 4) {
            uint32_t c = (unsigned char)text.at[i + k];
            if (is_ascii_upper(c))
                c += 'a' - 'A';
            if (c != (unsigned char)CALL[k])
                break;
            k++;
        }
        if (k == 4)
            return true;
    }
    return false;
}

static void own_literals_view(struct ast_node_list view, struct syntax_span_set *set) {
    struct ast_node_ref_list nodes = ast_node_walk(view);
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = nodes.at[i];
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        for (uint32_t j = 0; j < node->element.attrs.count; j++) {
            const struct ast_attr *a = &node->element.attrs.at[j];
            if (!tags_style(a->name))
                continue;
            struct expr_ref_list refs = expr_walk(&a->value);
            for (uint32_t k = 0; k < refs.count; k++) {
                const struct expr *e = refs.at[k];
                if (e->kind == EXPR_STR || e->kind == EXPR_TEMPLATE)
                    syntax_span_set_add(set, expr_span(e));
            }
        }
    }
}

static void var_tokens_write_carried(void *context, struct ast_attr_list *attrs) {
    struct file_tokens *file = context;
    EACH (a, *attrs) {
        struct expr_rewritten_pair_option carried = var_tokens_carried_value(a, file);
        if (carried.some)
            a->value = carried.value.first;
    }
}

static void var_tokens_rows_attrs(void *context, struct ast_attr_list *attrs) {
    struct var_tokens_rows_context *ctx = context;
    RETAIN(a, attrs, var_tokens_row_kept(a, ctx->tokens, ctx->out));
}

static void var_tokens_rewrite_input(void *context, struct expr *e) {
    struct var_tokens_input_context *ctx = context;
    if (syntax_span_set_has(ctx->published, expr_span(e)))
        return;
    struct var_tokens_why_slice_syntax_span_triple_option refused = {};
    var_tokens_value(e, ctx->tokens, VAR_TOKENS_MODE_WHOLE, ctx->out, &refused);
}

static void var_tokens_rewrite_component_inputs(struct ast_component *c,
                                                struct var_tokens_input_context *ctx) {
    EACH (d, c->derives)
        var_tokens_rewrite_input(ctx, &d->expr);
    var_tokens_arguments(&c->view, var_tokens_rewrite_input, ctx);
}

static void var_tokens_carry_attrs(void *context, struct ast_attr_list *attrs) {
    struct var_tokens_carry_context *ctx = context;
    EACH (a, *attrs) {
        struct expr_rewritten_pair_option carried = var_tokens_carried_value(a, ctx->file);
        if (!carried.some)
            continue;
        a->value = carried.value.first;
        PUSH(&ctx->carried_rows, ast_attr_clone(a));
        // Keep distinct calls in one literal, but count that literal only once
        // when expansion carries it into several rows.
        uint32_t start = ctx->fallbacks.count;
        EACH (f, carried.value.second.fallbacks) {
            if (!syntax_span_set_has(ctx->own, f->first) && !syntax_span_set_has(ctx->said, f->first))
                PUSH(&ctx->fallbacks, *f);
        }
        for (uint32_t i = start; i < ctx->fallbacks.count; i++)
            syntax_span_set_add(&ctx->said, ctx->fallbacks.at[i].first);
    }
}
