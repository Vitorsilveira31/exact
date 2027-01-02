// session/verify/src/symmetry.rs: analyze_file (LLP 1196 D2a).
#include "symmetry.h"

struct verify_symmetry_scanner {
    bool has_param_route;
    struct slice_set entities;
    uint32_t parse_id_hits, literal_route_id_hits, format_id_hits, raw_url_hits;
    bool collection_reads;
    struct slice error;
};

static void symmetry_entity(struct verify_symmetry_scanner *scan, struct slice name) {
    if (name.length)
        slice_set_add(&scan->entities, name);
}

static void symmetry_type(struct verify_symmetry_scanner *scan, const struct type_expr *type) {
    switch (type->kind) {
    case TYPE_EXPR_ID:
        symmetry_entity(scan, type->id.entity);
        break;
    case TYPE_EXPR_OPTION:
        if (type->option.item)
            symmetry_type(scan, type->option.item);
        break;
    case TYPE_EXPR_LIST:
        if (type->list.item)
            symmetry_type(scan, type->list.item);
        break;
    case TYPE_EXPR_BOUNDED_LIST:
        if (type->bounded_list.item)
            symmetry_type(scan, type->bounded_list.item);
        break;
    case TYPE_EXPR_ACTION:
        if (type->action.params.some)
            EACH (param, type->action.params.value)
                symmetry_type(scan, param);
        break;
    case TYPE_EXPR_ENUM:
    case TYPE_EXPR_NAMED:
    case TYPE_EXPR_INFER:
        break;
    }
}

static void symmetry_params(struct verify_symmetry_scanner *scan,
                            const struct syntax_ast_param_list *params) {
    EACH (param, *params)
        if (param->ty.some)
            symmetry_type(scan, &param->ty.value);
}

static bool symmetry_literal_route_url(struct slice url) {
    uint32_t segments = 0;
    bool in_segment = false;
    for (size_t i = 0; i < url.length; i++) {
        if (url.at[i] == '/') {
            in_segment = false;
        } else if (!in_segment) {
            segments++;
            in_segment = true;
        }
    }
    return segments >= 2;
}

static bool symmetry_call_name(struct slice name, const char *one, const char *two,
                               const char *three, const char *four) {
    return (one && slice_is(name, one)) || (two && slice_is(name, two))
           || (three && slice_is(name, three)) || (four && slice_is(name, four));
}

static void symmetry_expr(struct verify_symmetry_scanner *scan, const struct expr *root) {
    EACH (ref, expr_walk(root)) {
        const struct expr *expr = *ref;
        switch (expr->kind) {
        case EXPR_PARSE_ID:
            scan->parse_id_hits++;
            break;
        case EXPR_CALL: {
            struct slice name = expr->call.name;
            if (slice_is(name, "formatId"))
                scan->format_id_hits++;
            if (slice_is(name, "path")) {
                for (uint32_t i = expr->call.args.count ? 1 : 0; i < expr->call.args.count; i++) {
                    const struct expr *arg = &expr->call.args.at[i];
                    if (arg->kind == EXPR_STR || arg->kind == EXPR_NUMBER)
                        scan->literal_route_id_hits++;
                }
            }
            if (symmetry_call_name(name, "go", "push", "replace", "open")
                && scan->has_param_route && expr->call.args.count > 1
                && expr->call.args.at[1].kind == EXPR_STR
                && symmetry_literal_route_url(expr->call.args.at[1].str.text))
                scan->literal_route_id_hits++;
            break;
        }
        case EXPR_MEMBER:
            if (slice_is(expr->member.field, "url") && scan->has_param_route)
                scan->raw_url_hits++;
            break;
        default:
            break;
        }
    }
}

static void symmetry_statements(struct verify_symmetry_scanner *scan,
                                const struct stmt_list *statements, uint32_t depth) {
    if (depth > 64) {
        scan->error = TEXT("Contract statement nesting exceeds the parser's 64-level limit");
        return;
    }
    EACH (stmt, *statements) {
        EACH (expr, stmt_exprs(stmt))
            symmetry_expr(scan, *expr);
        EACH (child, stmt_blocks(stmt))
            symmetry_statements(scan, child, depth + 1);
    }
}

static bool symmetry_contains(struct slice text, const char *needle) {
    uint32_t length = 0;
    while (needle[length])
        length++;
    return slice_contains(text, (struct slice){needle, length});
}

struct verify_symmetry_report verify_symmetry_analyze_file(const struct ast_file *file,
                                                           bool world_equivariant,
                                                           bool reaches_store_collection) {
    struct verify_symmetry_scanner scan = {.collection_reads = reaches_store_collection};
    if (file->routes.some)
        EACH (route, file->routes.value.rows)
            scan.has_param_route |= symmetry_contains(route->pattern, ":");
    EACH (shape, file->shapes)
        EACH (field, shape->fields)
            symmetry_type(&scan, &field->ty);
    EACH (decl, file->enums)
        EACH (variant, decl->variants)
            EACH (field, variant->fields)
                symmetry_type(&scan, &field->ty);
    EACH (source, file->sources) {
        symmetry_type(&scan, &source->shape);
        symmetry_params(&scan, &source->params);
    }
    EACH (function, file->fns) {
        symmetry_type(&scan, &function->ret);
        symmetry_params(&scan, &function->params);
        symmetry_expr(&scan, &function->body);
    }
    EACH (component, file->components) {
        symmetry_params(&scan, &component->props);
        symmetry_params(&scan, &component->injects);
        EACH (binding, ast_component_bindings(component))
            symmetry_expr(&scan, &(*binding)->expr);
        EACH (resource, component->resources) {
            symmetry_type(&scan, &resource->shape);
            scan.collection_reads |= symmetry_contains(resource->source, "collection")
                                     || symmetry_contains(resource->source, "Collection");
            EACH (arg, resource->args)
                symmetry_expr(&scan, arg);
            if (resource->gate.some)
                symmetry_expr(&scan, &resource->gate.value);
        }
        EACH (mutation, component->mutations)
            symmetry_type(&scan, &mutation->shape);
        EACH (action, component->actions) {
            symmetry_params(&scan, &action->params);
            symmetry_statements(&scan, &action->body, 0);
        }
        EACH (node, ast_node_walk(component->view))
            EACH (expr, ast_node_exprs(*node))
                symmetry_expr(&scan, *expr);
    }
    struct verify_symmetry_scan summary = {
        .entities = scan.entities.at,
        .entity_count = scan.entities.count,
        .parse_id_hits = scan.parse_id_hits,
        .literal_route_id_hits = scan.literal_route_id_hits,
        .format_id_hits = scan.format_id_hits,
        .raw_url_hits = scan.raw_url_hits,
        .world_equivariant = world_equivariant,
        .reaches_store_collection = scan.collection_reads,
        .refusal = scan.error,
    };
    return verify_symmetry_report_make(&summary);
}

bool verify_symmetry_analyze_source(struct slice path, struct slice source,
                                    struct slice app_root, bool world_equivariant,
                                    bool reaches_store_collection,
                                    struct verify_symmetry_report *out,
                                    struct compile_error_list *error) {
    struct ast_file_sources_sources_pair loaded = {};
    if (!sources_load(path, source, app_root, &loaded, error))
        return false;
    *out = verify_symmetry_analyze_file(&loaded.first, world_equivariant,
                                        reaches_store_collection);
    return true;
}
