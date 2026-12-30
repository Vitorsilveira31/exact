// contract/syntax/src/inline/use_node.rs
#include "../syntax.h"

static struct ast_node_list use_node_finish_use(struct slice name, struct syntax_span span,
                                                const struct resources *resources, struct ast_node_list body,
                                                struct ctx *ctx);

// use_node.rs:15-24
// Only substitution can trigger another expansion. A constant written in
// the view keeps both arms, and an empty excluded arm saves no work.
struct bool_option use_node_decided_arm(const struct expr *written, const struct expr *cond,
                                        struct ast_node_list then, struct ast_node_list otherwise) {
    struct bool_option selected = use_node_constant(cond);
    if (!selected.some)
        return (struct bool_option){};
    struct ast_node_list excluded = selected.value ? otherwise : then;
    if (!excluded.count || use_node_constant(written).some)
        return (struct bool_option){};
    return selected;
}

// use_node.rs:26-41
struct bool_option use_node_constant(const struct expr *cond) {
    switch (cond->kind) {
    case EXPR_BOOL:
        return (struct bool_option){true, cond->bool_.value};
    case EXPR_TYPED:
        return use_node_constant(cond->typed.value);
    case EXPR_BINARY: {
        enum bin_op op = cond->binary.op;
        if (op != BIN_OP_EQ && op != BIN_OP_NE)
            return (struct bool_option){};
        const struct expr *l = cond->binary.left, *r = cond->binary.right;
        bool same;
        if (l->kind == EXPR_STR && r->kind == EXPR_STR)
            same = slice_equal(l->str.text, r->str.text);
        else if (l->kind == EXPR_BOOL && r->kind == EXPR_BOOL)
            same = l->bool_.value == r->bool_.value;
        else
            return (struct bool_option){};
        return (struct bool_option){true, same == (op == BIN_OP_EQ)};
    }
    default:
        return (struct bool_option){};
    }
}

// use_node.rs:58-64
struct provided provided_new(const struct ast_binding *b, struct subst_expr *subst,
                             struct use_node_origin origin) {
    return (struct provided){b->name, subst_expr_expr(&b->expr, subst), origin};
}

// use_node.rs:67-76
void use_node_root_providers(struct ctx *ctx, struct subst_expr *subst, bool app_root) {
    EACH (b, ctx->file->components.at[0].provides) {
        struct use_node_origin origin = {USE_NODE_ORIGIN_VIEW};
        if (app_root && ast_file_is_preview_fallback(ctx->file, b))
            origin = (struct use_node_origin){USE_NODE_ORIGIN_FALLBACK};
        PUSH(&ctx->provides, provided_new(b, subst, origin));
    }
}

// use_node.rs:79-104
// Inline uses substitute these values. Shared uses pass them as arguments.
void use_node_bind_injects(const struct ast_component *c, struct syntax_span span, struct ctx *ctx,
                           bool typed, void (*bind)(void *context, struct slice, struct expr),
                           void *context) {
    struct size_list missing = {};
    for (size_t index = 0; index < c->injects.count; index++) {
        const struct syntax_ast_param *p = &c->injects.at[index];
        bool action = p->ty.some && inline_is_action(&p->ty.value);
        const struct provided *supplier = nullptr;
        EACH_BACK (b, ctx->provides)
            if (slice_equal(b->name, p->name) && (action || b->origin.kind != USE_NODE_ORIGIN_FALLBACK)) {
                supplier = b;
                break;
            }
        struct expr_option supplied = {};
        if (supplier)
            supplied = (struct expr_option){true, expr_clone(&supplier->value)};
        struct expr_option input = use_node_input_value(ctx, c, p, supplied, typed);
        struct expr value;
        if (input.some) {
            value = input.value;
        } else {
            PUSH(&missing, index);
            value = inline_absent(span);
        }
        bind(context, p->name, value);
    }
    if (missing.count)
        refusals_refuse_missing_injects(c, span, ctx, missing);
}

// The string literal check of `use_node_input_value`: a literal keeps the type it was first read at.
struct string_input_check {
    struct ctx *ctx;
    const struct type_expr *ty;
};

static bool string_input_matches(void *context, const struct expr *e) {
    struct string_input_check *check = context;
    if (e->kind != EXPR_STR)
        return true;
    bool fresh;
    const struct type_expr **slot =
        syntax_span_type_expr_ref_map_entry(&check->ctx->string_inputs, e->str.span, &fresh);
    if (fresh)
        *slot = check->ty;
    const struct type_expr *original = *slot, *ty = check->ty;
    if (original->kind == TYPE_EXPR_NAMED && ty->kind == TYPE_EXPR_NAMED)
        return slice_equal(original->named.name, ty->named.name);
    if (original->kind == TYPE_EXPR_ENUM && ty->kind == TYPE_EXPR_ENUM)
        return slice_list_equal(original->enum_.values, ty->enum_.values);
    return false;
}

// use_node.rs:108-143
// A default and its override both stand for a read of the declared input.
// Resolve a default in file scope and a supplied value in the caller's scope.
struct expr_option use_node_input_value(struct ctx *ctx, const struct ast_component *c,
                                        const struct syntax_ast_param *p, struct expr_option supplied,
                                        bool typed) {
    const struct ast_file *file = ctx->file;
    bool defaulted = !supplied.some || ast_file_prop_default(file, c->name, p->name) != nullptr;
    struct expr value;
    if (supplied.some) {
        value = supplied.value;
    } else {
        struct expr_option filled = ast_file_filled_default(file, c->name, p->name);
        if (!filled.some)
            return (struct expr_option){};
        value = filled.value;
    }
    if (!p->ty.some)
        return (struct expr_option){true, value};
    const struct type_expr *ty = &p->ty.value;
    if (!(typed || defaulted) || inline_is_action(ty))
        return (struct expr_option){true, value};
    value = inline_ascribe_input(value, ty, defaulted);
    // Keep each literal's source. A forwarded value needs an annotation
    // only when the input changes its type, as from an enum to a string.
    if (defaulted) {
        struct string_input_check check = {ctx, ty};
        if (!expr_all_results(&value, string_input_matches, &check))
            return (struct expr_option){true, inline_ascribe_input(value, ty, false)};
    }
    return (struct expr_option){true, value};
}

// use_node.rs:147-162
// The component's names that a read takes as a value: its states, derives,
// resources, mutations, and props and injects that are not actions.
struct slice_set use_node_value_names(const struct ast_component *c) {
    struct slice_set names = {};
    EACH (b, c->states)
        slice_set_add(&names, b->name);
    EACH (b, c->derives)
        slice_set_add(&names, b->name);
    EACH (r, c->resources)
        slice_set_add(&names, r->name);
    EACH (m, c->mutations)
        slice_set_add(&names, m->name);
    EACH (p, c->props)
        if (!(p->ty.some && inline_is_action(&p->ty.value)))
            slice_set_add(&names, p->name);
    EACH (p, c->injects)
        if (!(p->ty.some && inline_is_action(&p->ty.value)))
            slice_set_add(&names, p->name);
    return names;
}

// use_node.rs:165-181
// `expr`, which the root evaluates, inside the view `let`s that it reads.
struct expr use_node_with_lets(struct expr expr, struct slice_expr_pair_list lets) {
    // The type of a state is read from the outermost expression.
    if (expr.kind == EXPR_TYPED)
        return (struct expr){EXPR_TYPED, .typed = {BOX(use_node_with_lets(*expr.typed.value, lets)),
                                                   expr.typed.type, expr.typed.span}};
    EACH_BACK (pair, lets) {
        struct slice_set names = {};
        slice_set_add(&names, pair->first);
        if (derives_expr_mentions_free(&expr, names)) {
            struct syntax_span span = expr_span(&expr);
            expr = (struct expr){EXPR_LET,
                                 .let = {pair->first, BOX(expr_clone(&pair->second)), BOX(expr), span}};
        }
    }
    return expr;
}

// use_node.rs:184-198
// Protect file data only where the destination would capture its name.
struct slice_expr_map use_node_data_reads(const struct ast_component *c, struct syntax_span span,
                                          struct ctx *ctx) {
    const struct ast_file *file = ctx->file;
    if (!ctx->hidden_data.some) {
        struct slice_list hidden = {};
        EACH (d, ast_file_data_decls(file))
            if (ast_file_shadows_data(file, &file->components.at[0], d->name))
                PUSH(&hidden, d->name);
        ctx->hidden_data = (struct slice_list_option){true, hidden};
    }
    struct slice_expr_map reads = {};
    EACH (name, ctx->hidden_data.value)
        if (!ast_file_shadows_data(file, c, *name))
            slice_expr_map_put(&reads, *name,
                               (struct expr){EXPR_IDENT, .ident = {format("{}@", *name), span}});
    return reads;
}

// use_node.rs:219-257
// Inline a component use. The stack holds this frame once for each use
// being expanded, under every view site below it, so the work done before
// the callee's view is inlined is in [`prepare_use`], whose frame is gone by
// then, and the work after it in [`finish_use`].
bool use_node_inline_use(const struct ast_node *node, struct subst_expr *subst, struct ctx *ctx,
                         struct ast_node_list *out, struct syntax_error *error) {
    if (node->kind != AST_NODE_USE)
        UNREACHABLE("inline_use only receives uses");
    struct use_node_prepared_option prepared_option = use_node_prepare_use(node, subst, ctx);
    if (!prepared_option.some) {
        *out = (struct ast_node_list){};
        return true;
    }
    struct use_node_prepared prepared = prepared_option.value;
    struct inline_fill *outer_fill = REPLACE(&ctx->fill, prepared.fill);
    uint32_t outer_instance = REPLACE(&ctx->instance, prepared.instance);
    // The child's `provide` section covers its whole view, after
    // the fill took the use site's (LLP 1035.005.000 D9).
    uint32_t outer_provides = ctx->provides.count;
    EXTEND(&ctx->provides, prepared.provides);
    ctx->depth++;
    PUSH(&ctx->path, node->use.name);
    struct slice_set records = ctx->records;
    struct subst_expr child = subst_expr_new(prepared.subst, records);
    child = subst_expr_with_value_only(child, prepared.value_only);
    child = subst_expr_with_resources(child, &prepared.resources);
    bool in_element = REPLACE(&ctx->in_element, false);
    struct ast_node_list body = {};
    bool ok = inline_nodes(prepared.view, &child, ctx, &body, error);
    ctx->in_element = in_element;
    POP(&ctx->path);
    ctx->depth--;
    ctx->provides.count = outer_provides;
    ctx->fill = outer_fill;
    ctx->instance = outer_instance;
    if (!ok)
        return false;
    *out = use_node_finish_use(node->use.name, ast_node_span(node), &prepared.resources, body, ctx);
    return true;
}

static bool attrs_have_navigation_key(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "navigationKey"))
            return true;
    return false;
}

// use_node.rs:260-308
static struct ast_node_list use_node_finish_use(struct slice name, struct syntax_span span,
                                                const struct resources *resources, struct ast_node_list body,
                                                struct ctx *ctx) {
    if (resources->row_operation && resources->row_operation->some) {
        struct slice resource = resources->row_operation->value;
        ctx_refuse(ctx, TEXT("syntax-child-request-place"),
                   format("Status and refresh for `{}` would cover every row. "
                          "Read its value in `{}`, or declare a list resource in the root for shared status "
                          "and refresh.",
                          resource, name),
                   span);
    }
    const struct route_visit *visit = ctx->route_entry.some ? &ctx->route_entry.value : nullptr;
    if (visit && visit->parent_instance == ctx->instance && visit->depth == ctx->gates.count) {
        const struct ast_component *root = FIRST(ctx->file->components);
        const struct ast_node *first_view = root ? FIRST(root->view) : nullptr;
        bool root_has_nav_key = first_view && first_view->kind == AST_NODE_ELEMENT
                                && attrs_have_navigation_key(first_view->element.attrs);
        if (root_has_nav_key && body.count == 1) {
            struct ast_node *first = FIRST(body);
            if (first->kind == AST_NODE_ELEMENT && !attrs_have_navigation_key(first->element.attrs)) {
                struct syntax_span sp = first->element.span;
                struct expr entry = {EXPR_IDENT, .ident = {visit->entry, sp}};
                struct expr id = {EXPR_MEMBER, .member = {BOX(entry), TEXT("id"), sp}};
                struct expr template = {
                    EXPR_TEMPLATE,
                    .template = {LIST_OF(struct template_part_list, {TEMPLATE_PART_EXPR, .expr = id}), sp}};
                INSERT(&first->element.attrs, 0,
                       ((struct ast_attr){TEXT("navigationKey"), template, sp, false}));
            }
        }
    }
    return body;
}

// use_node.rs:312-320
// The empty action of a use that omits `p`, whose default is `noop`. The caller declares it, so
// it is renamed with the caller's other actions.
struct expr_option use_node_omitted_noop(const struct ast_component *c, const struct syntax_ast_param *p,
                                         const struct ast_file *file, struct subst_expr *subst) {
    const struct expr *def = ast_file_prop_default(file, c->name, p->name);
    if (!def || !expr_is_noop(def))
        return (struct expr_option){};
    return (struct expr_option){true, subst_expr_expr(def, subst)};
}

// use_node.rs:322-339
void use_node_fill_prop_defaults(const struct ast_file *file, const struct ast_component *c,
                                 struct ast_attr_list *args) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (!vnext || !vnext->prop_defaults.count)
        return;
    EACH (p, c->props) {
        bool given = false;
        EACH (a, *args)
            given |= slice_equal(a->name, p->name);
        if (given)
            continue;
        struct expr_option value = ast_file_filled_default(file, c->name, p->name);
        if (value.some)
            PUSH(args, ((struct ast_attr){p->name, value.value, p->span, false}));
    }
}

// use_node.rs:342-370
struct ast_node_list_slice_ast_node_list_map_pair use_node_split_slot_children(
    struct ast_node_list children) {
    struct ast_node_list default_nodes = {};
    struct slice_ast_node_list_map named = {};
    EACH (ch, children) {
        if (ch->kind != AST_NODE_SECTION) {
            PUSH(&default_nodes, ast_node_clone(ch));
            continue;
        }
        struct ast_node_list *fill = slice_ast_node_list_map_entry(&named, ch->section.name, nullptr);
        if (ch->section.when.some) {
            struct ast_node when = {AST_NODE_WHEN, .when = {
                                                       .tag = 0,
                                                       .cond = expr_clone(&ch->section.when.value),
                                                       .then = ast_node_list_clone(ch->section.body),
                                                       .span = ch->section.span,
                                                   }};
            PUSH(fill, when);
        } else {
            EXTEND(fill, ast_node_list_clone(ch->section.body));
        }
    }
    return (struct ast_node_list_slice_ast_node_list_map_pair){default_nodes, named};
}
