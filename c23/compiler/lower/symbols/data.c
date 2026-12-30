// contract/lower/src/symbols/data.rs
#include "../lower.h"

void data_unshown(const struct expr *e, void (*visit)(void *context, const struct expr *),
                         void *context);

// The state of one walk of `data_in_data`: what it lints, and the names whose `fn`s it has yet to read.
struct data_scan {
    struct lower_cx *cx;
    struct lower_error_list *platform;
    struct syntax_span_slice_pair_set *seen;
    struct lower_error_list *out;
    struct slice_list called;
};

// data.rs:21-41
static void data_lint(void *context, struct slice text, struct syntax_span span) {
    struct data_scan *scan = context;
    struct slice name;
    if (!slice_strip_prefix(text, TEXT("symbol:"), &name))
        return;
    if (syntax_span_slice_pair_set_has(*scan->seen, (struct syntax_span_slice_pair){span, text}))
        return;
    // An app refused before lowering has not read the icon tokens, whose names have a dot.
    if (data_complete(name) && (scan->cx->icons_read || !slice_contains(name, TEXT(".")))) {
        struct slice_option advice = symbols_unknown(scan->cx, name);
        if (advice.some)
            PUSH(scan->out,
                 ((struct lower_error){TEXT("lower-symbol-unknown"),
                                       format("symbol `{}` is not a role, so an image that takes it is "
                                              "blank; {}",
                                              name, advice.value),
                                       span}));
    }
    struct expr source = {EXPR_STR, .str = {text, span}};
    EXTEND(scan->out, symbols_aliases(scan->cx, &source, scan->platform, scan->seen));
}

// data.rs:43-46
static void data_visit(void *context, const struct expr *e) {
    struct data_scan *scan = context;
    EXTEND(&scan->called, data_calls(e));
    data_literals(e, data_lint, scan);
}

// The warnings of a literal source, and `lower-symbol-unknown`, for each complete `symbol:`
// literal in the components the app uses and in the `fn`s they call.
// data.rs:14-66
void data_in_data(struct lower_cx *cx, const struct ast_file *file, struct lower_error_list *platform,
                  struct syntax_span_slice_pair_set *seen, struct lower_error_list *out) {
    struct data_scan scan = {cx, platform, seen, out, {}};
    struct slice_size_map used = components_frames_reachable_component_uses(file).first;
    if (file->routes.some)
        EACH (route, routes_decl_components(&file->routes.value))
            slice_size_map_entry(&used, route->first, nullptr);
    if (file->components.count)
        slice_size_map_entry(&used, file->components.at[0].name, nullptr);
    EACH (component, file->components)
        if (slice_size_map_has(used, component->name))
            data_exprs(component, data_visit, &scan);
    LIST(fn_refs, const struct fn_decl *);
    struct fn_refs fns = {};
    EACH (f, file->fns)
        PUSH(&fns, f);
    while (scan.called.count) {
        struct slice name = *POP(&scan.called);
        for (uint32_t i = 0; i < fns.count; i++) {
            if (!slice_equal(fns.at[i]->name, name))
                continue;
            const struct fn_decl *f = fns.at[i];
            fns.at[i] = fns.at[--fns.count];
            EXTEND(&scan.called, data_calls(&f->body));
            data_literals(&f->body, data_lint, &scan);
            break;
        }
    }
}

// data.rs:69-74
struct slice_list data_calls(const struct expr *e) {
    struct slice_list out = {};
    EACH (sub, expr_walk(e))
        if ((*sub)->kind == EXPR_CALL)
            PUSH(&out, (*sub)->call.name);
    return out;
}

// data.rs:77-116
void data_exprs(const struct ast_component *component, void (*visit)(void *context, const struct expr *),
                void *context) {
    EACH (b, component->states)
        visit(context, &b->expr);
    EACH (b, component->derives)
        visit(context, &b->expr);
    EACH (b, ast_component_provider_bindings(component))
        visit(context, &(*b)->expr);
    EACH (r, component->resources) {
        EACH (e, r->args)
            visit(context, e);
        if (r->placeholder.some)
            EACH (e, r->placeholder.value.args)
                visit(context, e);
    }
    EACH (a, component->actions)
        scan_stmts(a->body, visit, context);
    EACH (node, ast_node_walk(component->view)) {
        const struct ast_node *n = *node;
        if (n->kind != AST_NODE_ELEMENT) {
            EACH (e, ast_node_exprs(n))
                visit(context, *e);
            continue;
        }
        bool image = slice_is(n->element.tag, "image");
        EACH (e, n->element.positional) {
            if (image)
                visit(context, e);
            else
                data_unshown(e, visit, context);
        }
        EACH (a, n->element.attrs) {
            if (slice_is(a->name, "tipImage"))
                visit(context, &a->value);
            else
                data_unshown(&a->value, visit, context);
        }
    }
}

// data.rs:119-129
// `e` without the words it shows, such as `text "symbol:mic"`, which name no symbol.
void data_unshown(const struct expr *e, void (*visit)(void *context, const struct expr *),
                         void *context) {
    switch (e->kind) {
    case EXPR_STR:
    case EXPR_TEMPLATE:
        return;
    case EXPR_TERNARY:
        visit(context, e->ternary.condition);
        data_unshown(e->ternary.yes, visit, context);
        data_unshown(e->ternary.no, visit, context);
        return;
    default:
        visit(context, e);
    }
}

// Every string of literal text in `e`, except one that is compared with or joined to other
// text, which may not be a source.
// data.rs:133-156
void data_literals(const struct expr *e, void (*visit)(void *context, struct slice, struct syntax_span),
                   void *context) {
    if (e->kind == EXPR_STR) {
        visit(context, e->str.text, e->str.span);
        return;
    }
    if (e->kind == EXPR_TEMPLATE) {
        struct slice_option text = symbols_constant(e->template.parts);
        if (text.some) {
            visit(context, text.value, e->template.span);
            return;
        }
    }
    bool part =
        e->kind == EXPR_TEMPLATE
        || (e->kind == EXPR_BINARY
            && (e->binary.op == BIN_OP_ADD || e->binary.op == BIN_OP_EQ || e->binary.op == BIN_OP_NE));
    if (e->kind == EXPR_CALL)
        part = slice_in(e->call.name, "includes", "indexOf", "startsWith", "endsWith", "split", "replaceAll",
                        "concat");
    EACH (operand, expr_operands(e)) {
        const struct expr *o = *operand;
        if (!(part && (o->kind == EXPR_STR || o->kind == EXPR_TEMPLATE)))
            data_literals(o, visit, context);
    }
}

// Whether `name` reads as a whole name. Text such as `heart-` is the start of one that an
// expression completes.
// data.rs:160-165
bool data_complete(struct slice name) {
    if (!name.length || !is_ascii_alphanumeric((unsigned char)name.at[name.length - 1]))
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint32_t c = (unsigned char)name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '_' && c != '.')
            return false;
    }
    return true;
}
