// contract/types/src/routes.rs
#include "types.h"

// What a path segment holds so far. Two pieces, such as text then a value, match no route, so
// building stops as soon as a segment would need one.
enum route_segment_kind : uint8_t {
    ROUTE_SEGMENT_EMPTY,
    ROUTE_SEGMENT_TEXT,
    ROUTE_SEGMENT_VALUE,
};
struct path_segment {
    enum route_segment_kind kind;
    struct builder text;
    const struct expr *value;
};
struct path_segment_list {
    struct path_segment *at;
    uint32_t count, room;
};

static struct slice_option path_written(const struct expr *e);

// routes.rs:1035-1038
// Text that reads the same written back in a string or a template: no escape, quote, backtick or
// `$` (the generic hint covers the rest).
static bool path_plain(struct slice s) {
    for (uint32_t i = 0; i < s.length;) {
        uint32_t c = next_code_point(s, &i);
        if (c == '\\' || c == '`' || c == '"' || c == '$' || is_control(c))
            return false;
    }
    return true;
}

// routes.rs:1048-1054
static struct slice_option path_written_call(struct slice f, struct expr_list call_args) {
    struct slice_list args = {};
    EACH (a, call_args) {
        struct slice_option text = path_written(a);
        if (!text.some)
            return (struct slice_option){};
        PUSH(&args, text.value);
    }
    // A method, and `length`, as the author writes them.
    if (slice_is(f, "length") && args.count == 1)
        return (struct slice_option){true, format("{}.length", args.at[0])};
    if (args.count && idioms_is_method(f))
        return (struct slice_option){
            true, format("{}.{}({})", args.at[0], f, slice_join(SUBLIST(args, 1, args.count), TEXT(", ")))};
    return (struct slice_option){true, format("{}({})", f, slice_join(args, TEXT(", ")))};
}

// routes.rs:1039-1058
static struct slice_option path_written(const struct expr *e) {
    switch (e->kind) {
    case EXPR_IDENT:
        return (struct slice_option){true, e->ident.name};
    case EXPR_MEMBER: {
        struct slice_option base = path_written(e->member.base);
        if (!base.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("{}.{}", base.value, e->member.field)};
    }
    case EXPR_STR:
        if (!path_plain(e->str.text))
            return (struct slice_option){};
        return (struct slice_option){true, format("\"{}\"", e->str.text)};
    case EXPR_NUMBER:
        return (struct slice_option){true, format("{}", e->number.value)};
    case EXPR_CALL:
        return path_written_call(e->call.name, e->call.args);
    default:
        return (struct slice_option){};
    }
}

// Appends a character to the last segment's text. False when that would be a second piece.
static bool path_push_char(struct path_segment_list *segments, uint32_t c) {
    struct path_segment *last = LAST(*segments);
    if (last->kind == ROUTE_SEGMENT_VALUE)
        return false;
    last->kind = ROUTE_SEGMENT_TEXT;
    put_code_point(&last->text, c);
    return true;
}

// Sets the last segment to a value. False when it already holds a piece.
static bool path_push_value(struct path_segment_list *segments, const struct expr *value) {
    struct path_segment *last = LAST(*segments);
    if (last->kind != ROUTE_SEGMENT_EMPTY)
        return false;
    last->kind = ROUTE_SEGMENT_VALUE;
    last->value = value;
    return true;
}

// routes.rs:1090-1102
static bool path_matches(struct slice pattern, const struct path_segment_list *segments) {
    struct slice_list parts = slice_split(pattern, TEXT("/"));
    if (parts.count != segments->count)
        return false;
    for (uint32_t i = 0; i < parts.count; i++) {
        struct slice p = parts.at[i];
        const struct path_segment *s = &segments->at[i];
        bool param = slice_starts(p, TEXT(":"));
        bool fits;
        switch (s->kind) {
        case ROUTE_SEGMENT_EMPTY:
            fits = p.length == 0;
            break;
        case ROUTE_SEGMENT_TEXT:
            fits = param || slice_equal(p, built(&s->text));
            break;
        case ROUTE_SEGMENT_VALUE:
            fits = param;
            break;
        default:
            UNREACHABLE("every segment kind is listed");
        }
        if (!fits)
            return false;
    }
    return true;
}

// routes.rs:1027-1125
// The `path()` a template location spells, when each interpolation is a
// whole segment of one route's pattern and simple enough to write back:
// `` `/day/${d.key}` `` is `path("day", d.key)`. A query after it is
// concatenated, `path("open") + `?u=${u}``.
struct slice_option routes_path_call(struct template_part_list parts, const struct route_table *table,
                                     const struct types_scope *scope, const struct types_shapes *shapes) {
    EACH (part, parts) {
        if (part->kind == TEMPLATE_PART_TEXT && !path_plain(part->text))
            return (struct slice_option){};
    }
    // The path's segments, and the query's own text once a `?` or `#` starts it.
    struct path_segment_list segments = {};
    PUSH(&segments, (struct path_segment){});
    bool in_query = false;
    struct builder query = {};
    EACH (part, parts) {
        if (in_query) {
            if (part->kind == TEMPLATE_PART_TEXT) {
                put(&query, part->text);
            } else {
                struct slice_option value = path_written(&part->expr);
                if (!value.some)
                    return (struct slice_option){};
                put_format(&query, "${{{}}}", value.value);
            }
        } else if (part->kind == TEMPLATE_PART_EXPR) {
            if (!path_push_value(&segments, &part->expr))
                return (struct slice_option){};
        } else {
            for (uint32_t i = 0; i < part->text.length;) {
                uint32_t at = i, c = next_code_point(part->text, &i);
                if (c == '/') {
                    PUSH(&segments, (struct path_segment){});
                } else if (c == '?' || c == '#') {
                    put(&query, slice_from(part->text, at));
                    in_query = true;
                    break;
                } else if (!path_push_char(&segments, c)) {
                    return (struct slice_option){};
                }
            }
        }
    }
    const struct route_route *route = nullptr;
    EACH (r, table->routes) {
        if (!r->notfound && path_matches(r->pattern, &segments)) {
            route = r;
            break;
        }
    }
    if (!route)
        return (struct slice_option){};
    struct slice_list args = {};
    PUSH(&args, format("\"{}\"", route->name));
    struct slice_list pattern = slice_split(route->pattern, TEXT("/"));
    for (uint32_t i = 0; i < pattern.count; i++) {
        struct slice p = pattern.at[i];
        struct path_segment *s = &segments.at[i];
        if (slice_starts(p, TEXT(":")) && s->kind == ROUTE_SEGMENT_VALUE) {
            struct slice_option value = path_written(s->value);
            if (!value.some)
                return (struct slice_option){};
            struct types_ty ty = {};
            struct type_error ignored = {};
            if (!inference_infer(s->value, scope, shapes, &ty, &ignored))
                return (struct slice_option){};
            const struct route_param_kind_ast *kind = routes_path_kind(shapes, route->name, slice_from(p, 1));
            if (routes_accepts_route_value(kind, &ty))
                PUSH(&args, value.value);
            else if (kind->kind == ROUTE_PARAM_KIND_AST_TEXT)
                PUSH(&args, format("`${{{}}}`", value.value));
            else
                return (struct slice_option){};
        } else if (slice_starts(p, TEXT(":")) && s->kind == ROUTE_SEGMENT_TEXT) {
            PUSH(&args, format("\"{}\"", built(&s->text)));
        }
    }
    struct slice tail = in_query ? format(" + `{}`", built(&query)) : TEXT("");
    return (struct slice_option){true, format("path({}){}", slice_join(args, TEXT(", ")), tail)};
}

// Orders named query arguments by name, as `sort_by` on their names does.
static int named_arg_order(const void *a, const void *b) {
    const struct expr *const *x = a, *const *y = b;
    return slice_compare((*x)->named_arg.name, (*y)->named_arg.name);
}

// routes.rs:1137-1277
bool routes_path_parts(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                       const struct types_shapes *shapes, const struct route_table *table, struct slice name,
                       size_t inherited, struct path_part_list *out, struct type_error *error) {
    struct expr_ref_list positional = {};
    struct expr_ref_list named = {};
    for (uint32_t i = 1; i < args.count; i++) {
        struct expr *arg = &args.at[i];
        if (arg->kind == EXPR_NAMED_ARG) {
            EACH (prev, named) {
                if (slice_equal((*prev)->named_arg.name, arg->named_arg.name))
                    return sink_err(TEXT("route-query-duplicate"),
                                    format("`path(\"{}\", ...)` sets query parameter `{}` twice", name,
                                           arg->named_arg.name),
                                    arg->named_arg.span, error);
            }
            PUSH(&named, arg);
        } else if (named.count) {
            return sink_err(TEXT("type-argument"),
                            TEXT("`path()` positional path arguments must come before named query arguments"),
                            expr_span(arg), error);
        } else {
            PUSH(&positional, arg);
        }
    }
    // Table::path is the arity/name authority, including refusal of notfound.
    struct slice_list params = {};
    for (size_t k = 0; k < inherited; k++)
        PUSH(&params, TEXT("parameter"));
    EACH (arg, positional)
        PUSH(&params, (*arg)->kind == EXPR_STR ? (*arg)->str.text : TEXT("parameter"));
    struct slice ignored_path;
    struct path_error path_error;
    if (!route_table_path(table, name, params, &ignored_path, &path_error)) {
        *error = type_error_new(TEXT("route-unknown"), path_error.message, span);
        return false;
    }
    const struct route_route *route = nullptr;
    EACH (r, table->routes) {
        if (slice_equal(r->name, name)) {
            route = r;
            break;
        }
    }
    if (!route)
        UNREACHABLE("Table::path checked the name");
    // A route can hold raw text, such as a space. The link is an address.
    struct slice pattern = url_canonical(route->pattern);
    // Keep a static path as one literal so the runner never joins its segments.
    if (args.count == 1) {
        PUSH(out, ((struct path_part){.kind = PATH_PART_TEXT, .text = pattern}));
        return true;
    }
    uint32_t next_positional = 0;
    struct slice_list segments = slice_split(pattern, TEXT("/"));
    for (uint32_t i = 0; i < segments.count; i++) {
        struct slice segment = segments.at[i];
        if (i > 0)
            PUSH(out, ((struct path_part){.kind = PATH_PART_TEXT, .text = TEXT("/")}));
        struct slice param;
        if (slice_strip_prefix(segment, TEXT(":"), &param)) {
            if (inherited > 0) {
                inherited--;
                continue;
            }
            if (next_positional == positional.count)
                UNREACHABLE("arity checked");
            const struct expr *arg = positional.at[next_positional++];
            struct types_ty arg_ty = {};
            TRY(inference_infer(arg, scope, shapes, &arg_ty, error));
            const struct route_param_kind_ast *kind = routes_path_kind(shapes, route->name, param);
            if (!routes_accepts_route_value(kind, &arg_ty)) {
                struct slice message =
                    kind->kind == ROUTE_PARAM_KIND_AST_TEXT
                        ? format("`path()` expects a string, number, or `Id<T>`, given `{}`",
                                 types_ty_text(&arg_ty))
                        : format("`path(\"{}\", ...)` parameter `:{}` expects `{}`, given `{}`", name, param,
                                 route_param_kind_ast_text(kind), types_ty_text(&arg_ty));
                return sink_err(TEXT("type-argument"), message, expr_span(arg), error);
            }
            PUSH(out, ((struct path_part){.kind = PATH_PART_SEGMENT, .segment = arg}));
        } else if (segment.length) {
            PUSH(out, ((struct path_part){.kind = PATH_PART_TEXT, .text = segment}));
        }
    }
    if (named.count) {
        SORT(&named, named_arg_order);
        for (uint32_t idx = 0; idx < named.count; idx++) {
            const struct expr *named_arg = named.at[idx];
            struct slice qname = named_arg->named_arg.name;
            const struct expr *qval = named_arg->named_arg.value;
            struct syntax_span qspan = named_arg->named_arg.span;
            struct types_ty arg_ty = {};
            TRY(inference_infer(qval, scope, shapes, &arg_ty, error));
            if (slice_equal(qname, TEXT("_context"))) {
                if (shapes->route_tabs.count < 2)
                    return sink_err(
                        TEXT("route-query-unknown"),
                        format("`path(\"{}\", ...)` cannot set `_context` without multiple declared tabs",
                               route->name),
                        qspan, error);
                if (!types_ty_is_string(&arg_ty))
                    return sink_err(TEXT("type-argument"),
                                    format("`path(\"{}\", ...)` `_context` expects `string`, given `{}`",
                                           route->name, types_ty_text(&arg_ty)),
                                    expr_span(qval), error);
            } else {
                const struct route_param_kind_ast *declared = slice_slice_pair_route_param_kind_ast_map_get(
                    shapes->route_query_kinds, (struct slice_slice_pair){route->name, qname});
                if (!declared)
                    return sink_err(
                        TEXT("route-query-unknown"),
                        format("route `{}` has no declared query parameter `{}`", route->name, qname), qspan,
                        error);
                if (!routes_accepts_route_value(declared, &arg_ty))
                    return sink_err(
                        TEXT("type-argument"),
                        format("`path(\"{}\", ...)` query parameter `{}` expects `{}`, given `{}`",
                               route->name, qname, route_param_kind_ast_text(declared),
                               types_ty_text(&arg_ty)),
                        expr_span(qval), error);
            }
            struct slice sep = idx == 0 ? TEXT("?") : TEXT("&");
            PUSH(out, ((struct path_part){.kind = PATH_PART_TEXT, .text = format("{}{}=", sep, qname)}));
            PUSH(out, ((struct path_part){.kind = PATH_PART_QUERY, .query = qval}));
        }
    }
    return true;
}

// routes.rs:1280-1282
// Every query read in the app's executable expressions, before route selection.
struct expr_ref_list routes_query_calls(const struct ast_file *file) {
    return routes_calls(file, TEXT("searchParam"));
}

// routes.rs:1284-1298
struct expr_ref_list routes_calls(const struct ast_file *file, struct slice function) {
    struct expr_ref_list roots = {};
    EACH (f, file->fns)
        PUSH(&roots, &f->body);
    if (file->routes.some) {
        EACH (row, file->routes.value.rows) {
            EACH (field, row->fields)
                PUSH(&roots, &field->value);
        }
    }
    struct expr_ref_list found = {};
    EACH (root, roots)
        EXTEND(&found, expr_walk(*root));
    struct ast_component_ref_list components = {};
    EACH (c, file->components)
        PUSH(&components, c);
    if (file->members.some)
        PUSH(&components, &file->members.value);
    EXTEND(&found, routes_component_expressions(components));
    struct expr_ref_list result = {};
    EACH (e, found) {
        if ((*e)->kind == EXPR_CALL && slice_equal((*e)->call.name, function))
            PUSH(&result, *e);
    }
    return result;
}

static void push_exprs(struct expr_ref_list *roots, struct expr_list exprs) {
    EACH (e, exprs)
        PUSH(roots, e);
}

// routes.rs:1305-1355
static void component_statements(struct stmt_list body, struct expr_ref_list *roots) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_LET:
            PUSH(roots, &s->let.expr);
            break;
        case STMT_ASSIGN:
            PUSH(roots, &s->assign.expr);
            break;
        case STMT_COMMAND:
            push_exprs(roots, s->command.args);
            break;
        case STMT_SEND:
            push_exprs(roots, s->send.args);
            if (stmt_send_key(s))
                PUSH(roots, stmt_send_key(s));
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            PUSH(roots, &s->if_.cond);
            component_statements(s->if_.then, roots);
            component_statements(s->if_.otherwise, roots);
            break;
        case STMT_MATCH:
            PUSH(roots, &s->match.subject);
            component_statements(s->match.some.second, roots);
            component_statements(s->match.none, roots);
            break;
        case STMT_MATCH_ARMS:
            PUSH(roots, &s->match_arms.subject);
            if (s->match_arms.outcome && s->match_arms.outcome->gate)
                PUSH(roots, s->match_arms.outcome->gate);
            EACH (arm, s->match_arms.arms)
                component_statements(arm->body, roots);
            break;
        case STMT_CALL:
            push_exprs(roots, s->call.args);
            component_statements(s->call.body, roots);
            break;
        }
    }
}

// routes.rs:1301-1397
// Expressions in the given components, including operands of nested calls.
struct expr_ref_list routes_component_expressions(struct ast_component_ref_list components) {
    struct expr_ref_list roots = {};
    EACH (cp, components) {
        const struct ast_component *c = *cp;
        struct ast_binding_ref_list bindings = ast_component_bindings(c);
        EACH (b, bindings)
            PUSH(&roots, &(*b)->expr);
        EACH (r, c->resources) {
            push_exprs(&roots, r->args);
            if (r->gate.some)
                PUSH(&roots, &r->gate.value);
            if (r->pages.some)
                PUSH(&roots, &r->pages.value.next);
            if (r->placeholder.some)
                push_exprs(&roots, r->placeholder.value.args);
            if (r->each.some) {
                PUSH(&roots, &r->each.value.list);
                if (r->each.value.key.some)
                    PUSH(&roots, &r->each.value.key.value);
            }
        }
        EACH (action, c->actions)
            component_statements(action->body, &roots);
        EACH (task, c->tasks) {
            PUSH(&roots, &task->timer.first);
            if (task->gate.some)
                PUSH(&roots, &task->gate.value);
            if (task->key.some)
                PUSH(&roots, &task->key.value);
            EACH (o, task->options)
                PUSH(&roots, &o->second);
        }
        EACH (seq, c->sequences) {
            PUSH(&roots, &seq->tracks);
            if (seq->gate.some)
                PUSH(&roots, &seq->gate.value);
            if (seq->key.some)
                PUSH(&roots, &seq->key.value);
            EACH (o, seq->options)
                PUSH(&roots, &o->second);
        }
        EACH (tool, c->tools) {
            if (tool->returns.some)
                PUSH(&roots, &tool->returns.value);
            if (tool->fails.some)
                PUSH(&roots, &tool->fails.value);
            if (tool->available.some)
                PUSH(&roots, &tool->available.value);
        }
        struct ast_node_ref_list nodes = ast_node_walk(c->view);
        EACH (node, nodes)
            EXTEND(&roots, ast_node_exprs(*node));
    }
    struct expr_ref_list result = {};
    EACH (root, roots)
        EXTEND(&result, expr_walk(*root));
    return result;
}
