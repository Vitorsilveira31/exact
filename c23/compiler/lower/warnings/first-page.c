// contract/lower/src/warnings/first_page.rs
#include "../lower.h"

struct first_page_reads {
    const struct resource_decl *of;
    struct slice rows;
    bool shown, on;
};

static bool first_page_is_next_expr(const struct expr *e) {
    return e->kind == EXPR_MEMBER && slice_is(e->member.field, "next");
}

static bool first_page_is_next_field(const struct ast_field *f) {
    return slice_is(f->name, "next") && f->ty.kind == TYPE_EXPR_OPTION;
}

static bool first_page_is_name(const struct expr *e, struct slice name) {
    return e->kind == EXPR_IDENT && slice_equal(e->ident.name, name);
}

static bool first_page_all_names(struct expr_list args, struct slice name) {
    EACH (arg, args)
        if (!first_page_is_name(arg, name))
            return false;
    return true;
}

// Whether a resource's arguments read `next` anywhere.
static bool first_page_reads_next(const struct resource_decl *r) {
    EACH (arg, r->args)
        EACH (e, expr_walk(arg))
            if (first_page_is_next_expr(*e))
                return true;
    return false;
}

static bool first_page_is_list(const struct type_expr *ty) {
    if (ty->kind == TYPE_EXPR_LIST)
        return true;
    return ty->kind == TYPE_EXPR_BOUNDED_LIST && ty->bounded_list.maximum >= FIRST_PAGE_LONG;
}

static void first_page_field(void *context, struct slice_option field) {
    struct first_page_reads *reads = context;
    if (!field.some || slice_is(field.value, "next"))
        reads->on = true;
    else
        reads->shown |= slice_equal(field.value, reads->rows);
}

static void first_page_visit(void *context, const struct expr *e) {
    struct first_page_reads *reads = context;
    first_page_read(e, reads->of->name, first_page_field, reads);
}

static void first_page_each_option(void (*visit)(void *context, const struct expr *), void *context,
                                   const struct expr_option *option) {
    if (option->some)
        visit(context, &option->value);
}

// first_page.rs:22-56
void first_page_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_file *file = checked->file;
    const struct ast_component *root = &checked->expanded.root;
    struct syntax_span_set said = {};
    struct slice_list names = {};
    struct syntax_span_option span = {};
    EACH (of, root->resources) {
        if (of->pages.some || first_page_reads_next(of))
            continue;
        struct slice_option rows = first_page_paged(file, of);
        if (!rows.some)
            continue;
        struct first_page_reads reads = {of, rows.value, false, false};
        first_page_exprs(root, first_page_visit, &reads);
        if (reads.shown && !reads.on && syntax_span_set_add(&said, of->span)) {
            if (!span.some)
                span = (struct syntax_span_option){true, of->span};
            PUSH(&names, launch_authored(of->name));
        }
    }
    if (!span.some)
        return;
    struct slice one = names.at[0];
    struct slice all = slice_join(names, TEXT("`, `"));
    struct lower_error error = {
        TEXT("lower-first-page-only"),
        format(
            "only the first page is loaded of `{}`, and nothing reads `next` there. When there are more "
            "rows, "
            "they are not shown and nothing says so. In a list sorted from old to new, the newest rows are "
            "the "
            "missing ones. Load them with `pages`, or show that there are more when `{}.next != none`. If an "
            "answer can hold only a few rows, give its list a maximum below {}, as in `Row[10]`",
            all, one, FIRST_PAGE_LONG),
        span.value,
    };
    PUSH(out, error);
}

// first_page.rs:59-76
struct slice_option first_page_paged(const struct ast_file *file, const struct resource_decl *of) {
    const struct source_decl *source = nullptr;
    EACH (s, file->sources)
        if (slice_equal(s->name, of->source)) {
            source = s;
            break;
        }
    if (!source || source->shape.kind != TYPE_EXPR_NAMED)
        return (struct slice_option){};
    const struct ast_shape_decl *shape = nullptr;
    EACH (s, file->shapes)
        if (slice_equal(s->name, source->shape.named.name)) {
            shape = s;
            break;
        }
    if (!shape)
        return (struct slice_option){};
    const struct ast_field *rows = nullptr;
    EACH (f, shape->fields)
        if (first_page_is_list(f->ty.kind == TYPE_EXPR_OPTION ? f->ty.option.item : &f->ty)) {
            rows = f;
            break;
        }
    if (!rows)
        return (struct slice_option){};
    EACH (f, shape->fields)
        if (first_page_is_next_field(f))
            return (struct slice_option){true, rows->name};
    return (struct slice_option){};
}

// first_page.rs:79-89
void first_page_read(const struct expr *e, struct slice name,
                     void (*found)(void *context, struct slice_option), void *context) {
    if (e->kind == EXPR_MEMBER && first_page_is_name(e->member.base, name)) {
        found(context, (struct slice_option){true, e->member.field});
        return;
    }
    if (e->kind == EXPR_CALL && slice_in(e->call.name, "current", "pending", "failed", "failure")
        && first_page_all_names(e->call.args, name))
        return;
    if (first_page_is_name(e, name)) {
        found(context, (struct slice_option){});
        return;
    }
    EACH (operand, expr_operands(e))
        first_page_read(*operand, name, found, context);
}

// first_page.rs:92-121
void first_page_exprs(const struct ast_component *root, void (*visit)(void *context, const struct expr *),
                      void *context) {
    EACH (b, ast_component_bindings(root))
        visit(context, &(*b)->expr);
    EACH (r, root->resources) {
        EACH (arg, r->args)
            visit(context, arg);
        first_page_each_option(visit, context, &r->gate);
        if (r->each.some) {
            visit(context, &r->each.value.list);
            first_page_each_option(visit, context, &r->each.value.key);
        }
        if (r->pages.some)
            visit(context, &r->pages.value.next);
    }
    EACH (s, root->sequences) {
        first_page_each_option(visit, context, &s->gate);
        first_page_each_option(visit, context, &s->key);
        visit(context, &s->tracks);
        EACH (option, s->options)
            visit(context, &option->second);
    }
    EACH (t, root->tools) {
        first_page_each_option(visit, context, &t->returns);
        first_page_each_option(visit, context, &t->fails);
        first_page_each_option(visit, context, &t->available);
    }
    EACH (t, root->tasks) {
        first_page_each_option(visit, context, &t->gate);
        first_page_each_option(visit, context, &t->key);
    }
    EACH (a, root->actions)
        scan_stmts(a->body, visit, context);
    EACH (node, ast_node_walk(root->view))
        EACH (e, ast_node_exprs(*node))
            visit(context, *e);
}
