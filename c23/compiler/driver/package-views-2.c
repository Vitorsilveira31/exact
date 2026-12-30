// contract/cli/src/package_views.rs
#include "declaration/schema-view.h"

MAP(package_view_nodes_map, struct slice, struct ast_node_list *, slice_order);
MAP(package_view_chunks_map, struct slice, struct expr_list, slice_order);

static bool package_views_map_nodes(const struct package_view *view,
                                    struct slice_slice_pair_field_default_map defaults,
                                    struct ast_node_list *nodes, struct compile_error *error);
static bool package_views_map_arms(struct package_view_ref_slice_slice_pair_field_default_map_pair view,
                                   struct ast_node_list_ast_node_list_pair arg1, const struct expr *key,
                                   struct syntax_span span, struct slice_expr_expr_triple_list *out,
                                   struct compile_error *error);
static bool package_views_map_lists(struct package_view_ref_slice_slice_pair_field_default_map_pair view,
                                    struct ast_node_list nodes, const struct expr *key,
                                    struct slice_expr_map *out, struct compile_error *error);
static bool package_views_map_record(struct package_view_ref_slice_slice_pair_field_default_map_pair arg0,
                                     struct ast_node node, const struct expr *key,
                                     struct slice_expr_pair *out, struct compile_error *error);

struct local_view_types {
    struct scope_kind_slice_pair_slice_map own;
    struct slice_slice_list_map enums;
    struct json shapes;
};

// IDs can name entities outside the package. Only a declared shape uses the call namespace.
static bool local_view_type(const struct local_view_types *types, struct type_ref *ty, struct slice *out,
                            struct slice *error) {
    struct type_ref *inner = ty;
    while (inner->kind == TYPE_REF_OPTION || inner->kind == TYPE_REF_LIST)
        inner = inner->kind == TYPE_REF_OPTION ? inner->option.inner : inner->list.item;
    struct slice *name = nullptr;
    if (inner->kind == TYPE_REF_NAMED)
        name = &inner->named.name;
    else if (inner->kind == TYPE_REF_ID && json_get(&types->shapes, inner->id.entity))
        name = &inner->id.entity;
    if (name) {
        struct scope_kind_slice_pair key = {SCOPE_KIND_CALL, *name};
        const struct slice *unique = scope_kind_slice_pair_slice_map_get(types->own, key);
        if (unique)
            *name = *unique;
    }
    return export_type_string(ty, types->enums, out, error);
}

// package_views.rs:447-517
bool package_views_local(struct slice package, const struct json *declaration,
                         struct scope_kind_slice_pair_slice_map own, struct slice_package_view_pair_list *out,
                         struct slice *error) {
    struct local_view_types types = {.own = own, .shapes = json_member(declaration, TEXT("shapes"))};
    struct json enums = json_member(declaration, TEXT("enums"));
    TRY(schema_view_enums(&enums, &types.enums, error));
    struct slice_package_view_pair_list exported = {};
    struct json views = json_member(declaration, TEXT("views"));
    EACH (entry, declaration_object(&views)->object) {
        struct view_decl view;
        TRY(schema_view_decl(&entry->value, &view, error));
        struct slice tag = local_view_tag(package, entry->key);
        if (!native_is_module_tag(tag)) {
            *error = format("invalid view tag `{}` in `{}`", entry->key, package);
            return false;
        }
        struct json props = json_object();
        struct slice_list required = {};
        EACH (field, view.props) {
            if (slice_is(field->name, "id")) {
                *error = format("`{}` reserves `id` for its mount", entry->key);
                return false;
            }
            if (!field->optional && field->ty.kind != TYPE_REF_OPTION)
                PUSH(&required, field->name);
            struct slice ty;
            TRY(local_view_type(&types, &field->ty, &ty, error));
            json_set(&props, field->name, json_text(ty));
        }
        struct json_list events = {};
        EACH (event, view.events) {
            struct json_list args = {};
            if (event->payload.kind != TYPE_REF_UNIT) {
                struct slice ty;
                TRY(local_view_type(&types, &event->payload, &ty, error));
                PUSH(&args, json_text(ty));
            }
            PUSH(&events, OBJECT({TEXT("event"), json_text(event->name)}, {TEXT("args"), json_array(args)}));
        }
        struct json descriptor = OBJECT({TEXT("props"), props}, {TEXT("events"), json_array(events)});
        struct json package_json = OBJECT({TEXT("views"), OBJECT({tag, descriptor})});
        struct json agent = json_null();
        struct package_view_list bound = {};
        struct declaration_error refusal;
        if (!package_views_views(&package_json, package, package, &agent, &bound, &refusal)) {
            *error = refusal.message;
            return false;
        }
        if (bound.count != 1)
            UNREACHABLE("a valid local view tag binds exactly one view");
        struct package_view result = bound.at[0];
        result.declared.required = required;
        struct json defaults = json_member(&entry->value, TEXT("defaults"));
        if (defaults.kind == JSON_OBJECT)
            result.declared.defaults = json_clone(defaults);
        PUSH(&exported, ((struct slice_package_view_pair){entry->key, result}));
    }
    *out = exported;
    return true;
}

// package_views.rs:520-538
struct syntax_span_option package_views_drawn(const struct expr *list) {
    switch (list->kind) {
    case EXPR_LIST:
        EACH (item, list->list.items) {
            struct syntax_span_option found = package_views_drawn(item);
            if (found.some)
                return found;
        }
        return (struct syntax_span_option){};
    case EXPR_TERNARY: {
        if (list->ternary.condition->kind == EXPR_BOOL)
            return package_views_drawn(list->ternary.condition->bool_.value ? list->ternary.yes
                                                                            : list->ternary.no);
        struct syntax_span_option yes = package_views_drawn(list->ternary.yes);
        return yes.some ? yes : package_views_drawn(list->ternary.no);
    }
    case EXPR_MATCH: {
        struct syntax_span_option some = package_views_drawn(list->match.some);
        return some.some ? some : package_views_drawn(list->match.none);
    }
    case EXPR_CALL:
        if (slice_equal(list->call.name, BUILTIN_FLAT))
            return list->call.args.count ? package_views_drawn(&list->call.args.at[0])
                                         : (struct syntax_span_option){};
        if (slice_equal(list->call.name, BUILTIN_MAP)) {
            const struct expr *callback = list->call.args.count > 1 ? &list->call.args.at[1] : nullptr;
            if (callback && callback->kind == EXPR_ARROW)
                return package_views_drawn(callback->arrow.body);
            return (struct syntax_span_option){true, expr_span(list)};
        }
        break;
    default:
        break;
    }
    return (struct syntax_span_option){true, expr_span(list)};
}

// Take the nodes of the component `name` off the map, pushing them onto the stack in order.
static void package_views_take_view(struct ast_node_ref_list *nodes, struct package_view_nodes_map *views,
                                    struct slice name) {
    struct ast_node_list *view = nullptr;
    if (!package_view_nodes_map_remove(views, name, &view))
        return;
    EACH (node, *view)
        PUSH(nodes, node);
}

// package_views.rs:542-603
struct level_syntax_span_option_pair package_views_map_layers(const struct ast_file *file, struct slice tag) {
    bool layers = false, points = false;
    struct syntax_span_option user = {};
    struct package_view_nodes_map views = {};
    EACH (component, file->components)
        package_view_nodes_map_put(&views, component->name, &component->view);
    struct ast_node_ref_list nodes = {};
    const struct ast_component *root = FIRST(file->components);
    if (root)
        EACH (node, root->view)
            PUSH(&nodes, node);
    if (file->routes.some)
        EACH (route, routes_decl_components(&file->routes.value))
            package_views_take_view(&nodes, &views, route->first);
    for (const struct ast_node **popped = POP(&nodes); popped; popped = POP(&nodes)) {
        const struct ast_node *node = *popped;
        if (node->kind == AST_NODE_USE) {
            package_views_take_view(&nodes, &views, node->use.name);
        } else if (node->kind == AST_NODE_WHEN && node->when.cond.kind == EXPR_BOOL) {
            struct ast_node_list branch =
                node->when.cond.bool_.value ? node->when.then : node->when.otherwise;
            EACH (child, branch)
                PUSH(&nodes, child);
            continue;
        } else if (node->kind == AST_NODE_ELEMENT && slice_equal(node->element.tag, tag)) {
            EACH (attr, node->element.attrs) {
                if (slice_is(attr->name, "users")) {
                    if (!user.some)
                        user = package_views_drawn(&attr->value);
                } else if (slice_is(attr->name, "points")) {
                    points |= package_views_drawn(&attr->value).some;
                } else if (slice_in(attr->name, "markers", "polylines", "polygons")) {
                    layers |= package_views_drawn(&attr->value).some;
                }
            }
        }
        EACH (child, ast_node_children(node))
            PUSH(&nodes, *child);
    }
    enum level level = LEVEL_CAMERA;
    if (points && user.some)
        level = LEVEL_POINTS_AND_USER;
    else if (points)
        level = LEVEL_POINTS;
    else if (user.some)
        level = LEVEL_USER;
    else if (layers)
        level = LEVEL_LAYERS;
    return (struct level_syntax_span_option_pair){level, user};
}

// package_views.rs:607-615
bool package_views_map_children(const struct package_view *view, struct ast_file *file,
                                struct compile_error *error) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    struct slice_slice_pair_field_default_map defaults =
        vnext ? slice_slice_pair_field_default_map_clone(vnext->field_defaults)
              : (struct slice_slice_pair_field_default_map){};
    EACH (component, file->components)
        if (!package_views_map_nodes(view, defaults, &component->view, error))
            return false;
    return true;
}

// package_views.rs:617-660
static bool package_views_map_nodes(const struct package_view *view,
                                    struct slice_slice_pair_field_default_map defaults,
                                    struct ast_node_list *nodes, struct compile_error *error) {
    EACH (node, *nodes) {
        if (node->kind != AST_NODE_ELEMENT || !slice_equal(node->element.tag, view->tag)) {
            struct ast_node_list_mut_list branches = ast_node_child_lists_mut(node);
            for (uint32_t i = 0; i < branches.count; i++)
                if (!package_views_map_nodes(view, defaults, branches.at[i], error))
                    return false;
            continue;
        }
        struct ast_attr_list *parent = &node->element.attrs;
        if (!node->element.children.count)
            continue;
        struct ast_node_list children = node->element.children;
        node->element.children = (struct ast_node_list){};
        struct slice_expr_map lists = {};
        struct package_view_ref_slice_slice_pair_field_default_map_pair arg = {view, defaults};
        if (!package_views_map_lists(arg, children, nullptr, &lists, error))
            return false;
        EACH (entry, lists) {
            struct syntax_span span = expr_span(&entry->value);
            EACH (attr, *parent) {
                if (slice_equal(attr->name, entry->key)) {
                    *error = helpers_name_error(
                        TEXT("contract-view-prop"),
                        format("Give map either `{}` or the corresponding children.", entry->key), span);
                    return false;
                }
            }
            struct ast_attr attr = {.name = entry->key, .span = span, .value = entry->value, .written = true};
            PUSH(parent, attr);
        }
    }
    return true;
}

// package_views.rs:663-679
// The lists of two arms by name. An arm without children of a kind has an empty list for it.
static bool package_views_map_arms(struct package_view_ref_slice_slice_pair_field_default_map_pair view,
                                   struct ast_node_list_ast_node_list_pair arg1, const struct expr *key,
                                   struct syntax_span span, struct slice_expr_expr_triple_list *out,
                                   struct compile_error *error) {
    struct slice_expr_map then = {}, other = {};
    if (!package_views_map_lists(view, arg1.first, key, &then, error))
        return false;
    if (!package_views_map_lists(view, arg1.second, key, &other, error))
        return false;
    struct slice_list names = {};
    EACH (entry, then)
        PUSH(&names, entry->key);
    EACH (entry, other)
        PUSH(&names, entry->key);
    SORT(&names, slice_order);
    DEDUP(&names, slice_order);
    *out = (struct slice_expr_expr_triple_list){};
    struct expr empty = {.kind = EXPR_LIST, .list = {{}, span}};
    EACH (name, names) {
        struct expr *in_then = slice_expr_map_get(then, *name);
        struct expr *in_other = slice_expr_map_get(other, *name);
        struct slice_expr_expr_triple triple = {*name, in_then ? *in_then : empty,
                                                in_other ? *in_other : empty};
        PUSH(out, triple);
    }
    return true;
}

// Several chunks of one prop become one list, in order.
static struct expr package_views_join(struct expr_list chunks) {
    if (chunks.count == 1)
        return chunks.at[0];
    struct syntax_span span = expr_span(&chunks.at[0]);
    struct expr lists = {.kind = EXPR_LIST, .list = {chunks, span}};
    return (struct expr){.kind = EXPR_CALL, .call = {BUILTIN_FLAT, LIST_OF(struct expr_list, lists), span}};
}

// package_views.rs:683-776
// The records that a map's children stand for, one list per prop of the view. A loop maps its
// list and a condition chooses between lists, so a record comes and goes with its child.
static bool package_views_map_lists(struct package_view_ref_slice_slice_pair_field_default_map_pair view,
                                    struct ast_node_list nodes, const struct expr *key,
                                    struct slice_expr_map *out, struct compile_error *error) {
    struct package_view_chunks_map chunks = {};
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_WHEN: {
            struct ast_node_list_ast_node_list_pair arms = {node->when.then, node->when.otherwise};
            struct slice_expr_expr_triple_list pairs = {};
            if (!package_views_map_arms(view, arms, key, node->when.span, &pairs, error))
                return false;
            EACH (pair, pairs) {
                struct expr cond = expr_clone(&node->when.cond);
                struct expr choice = {
                    .kind = EXPR_TERNARY,
                    .ternary = {BOX(cond), BOX(pair->second), BOX(pair->third), node->when.span}};
                PUSH(package_view_chunks_map_entry(&chunks, pair->first, nullptr), choice);
            }
            break;
        }
        case AST_NODE_MATCH: {
            struct ast_node_list_ast_node_list_pair arms = {node->match.some.second, node->match.none};
            struct slice_expr_expr_triple_list pairs = {};
            if (!package_views_map_arms(view, arms, key, node->match.span, &pairs, error))
                return false;
            EACH (pair, pairs) {
                struct expr subject = expr_clone(&node->match.subject);
                struct expr choice = {.kind = EXPR_MATCH,
                                      .match = {BOX(subject), node->match.some.first, BOX(pair->second),
                                                BOX(pair->third), node->match.span}};
                PUSH(package_view_chunks_map_entry(&chunks, pair->first, nullptr), choice);
            }
            break;
        }
        case AST_NODE_EACH: {
            struct slice_expr_map items = {};
            if (!package_views_map_lists(view, node->each.body, &node->each.key, &items, error))
                return false;
            EACH (item, items) {
                bool nested = true;
                struct expr body = item->value;
                if (body.kind == EXPR_LIST && body.list.items.count == 1) {
                    body = body.list.items.at[0];
                    nested = false;
                }
                struct slice_list params = {};
                PUSH(&params, node->each.var);
                if (node->each.index.some)
                    PUSH(&params, node->each.index.value);
                struct expr row = {.kind = EXPR_ARROW, .arrow = {params, BOX(body), node->each.span}};
                struct expr mapped = {.kind = EXPR_CALL,
                                      .call = {BUILTIN_MAP,
                                               LIST_OF(struct expr_list, expr_clone(&node->each.list), row),
                                               node->each.span}};
                struct expr rows = mapped;
                if (nested)
                    rows = (struct expr){
                        .kind = EXPR_CALL,
                        .call = {BUILTIN_FLAT, LIST_OF(struct expr_list, mapped), node->each.span}};
                PUSH(package_view_chunks_map_entry(&chunks, item->key, nullptr), rows);
            }
            break;
        }
        default: {
            struct slice_expr_pair record = {};
            if (!package_views_map_record(view, *node, key, &record, error))
                return false;
            struct expr_list *chunk = package_view_chunks_map_entry(&chunks, record.first, nullptr);
            struct expr *last = LAST(*chunk);
            if (last && last->kind == EXPR_LIST) {
                PUSH(&last->list.items, record.second);
            } else {
                struct syntax_span span = expr_span(&record.second);
                struct expr list = {.kind = EXPR_LIST,
                                    .list = {LIST_OF(struct expr_list, record.second), span}};
                PUSH(chunk, list);
            }
            break;
        }
        }
    }
    *out = (struct slice_expr_map){};
    EACH (chunk, chunks)
        slice_expr_map_put(out, chunk->key, package_views_join(chunk->value));
    return true;
}

static bool package_views_invalid(struct syntax_span span, struct compile_error *error) {
    *error = helpers_name_error(
        TEXT("contract-view-prop"),
        TEXT("Use map-marker, map-polyline, map-polygon, map-points or map-user under map. An if, a for or a "
             "match on an optional value can hold them, and nothing can be inside them."),
        span);
    return false;
}

// package_views.rs:779-834
// A loop key supplies a missing ID for markers, lines and polygons.
static bool package_views_map_record(struct package_view_ref_slice_slice_pair_field_default_map_pair arg0,
                                     struct ast_node node, const struct expr *key,
                                     struct slice_expr_pair *out, struct compile_error *error) {
    struct syntax_span span = ast_node_span(&node);
    if (node.kind != AST_NODE_ELEMENT || node.element.positional.count || node.element.children.count)
        return package_views_invalid(span, error);
    struct slice tag = node.element.tag;
    struct slice prop;
    if (slice_is(tag, "map-polyline"))
        prop = TEXT("polylines");
    else if (slice_is(tag, "map-polygon"))
        prop = TEXT("polygons");
    else if (slice_is(tag, "map-marker"))
        prop = TEXT("markers");
    else if (slice_is(tag, "map-user"))
        prop = TEXT("users");
    else if (slice_is(tag, "map-points"))
        prop = TEXT("points");
    else
        return package_views_invalid(span, error);
    const struct package_view *view = arg0.first;
    struct slice *declared = slice_slice_map_get(view->declared.props, prop);
    struct slice record = {};
    if (!declared || !slice_strip_prefix(*declared, TEXT("option<"), &record)
        || !slice_strip_suffix(record, TEXT("[]>"), &record))
        return package_views_invalid(span, error);
    bool has_id = false;
    EACH (attr, node.element.attrs)
        has_id |= slice_is(attr->name, "id");
    bool keyed = key && !slice_in(prop, "users", "points") && !has_id;
    struct expr_list fields = {};
    EACH (attr, node.element.attrs) {
        struct field_default *field = slice_slice_pair_field_default_map_get(
            arg0.second, (struct slice_slice_pair){record, attr->name});
        struct expr value = attr->value;
        if (field && field->optional)
            value = (struct expr){.kind = EXPR_CALL,
                                  .call = {BUILTIN_SOME, LIST_OF(struct expr_list, attr->value), attr->span}};
        struct expr named = {.kind = EXPR_NAMED_ARG, .named_arg = {attr->name, BOX(value), attr->span}};
        PUSH(&fields, named);
    }
    if (keyed) {
        struct syntax_span key_span = expr_span(key);
        struct expr named = {.kind = EXPR_NAMED_ARG,
                             .named_arg = {TEXT("id"), BOX(expr_clone(key)), key_span}};
        PUSH(&fields, named);
    }
    struct expr call = {.kind = EXPR_CALL, .call = {record, fields, span}};
    *out = (struct slice_expr_pair){prop, call};
    return true;
}
