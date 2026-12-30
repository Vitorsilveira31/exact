// The router of an app: the routes of its plan, checked once, and the calls that read or move the
// router value. The routes live in an arena of their own, which no call writes to.
#include "router.h"
#include "../compiler/route/route.h"
#include "../compiler/location/location.h"

// router-values.c
struct value value_of_entry(struct slice_list names, const struct route_entry *e);
struct value value_of_router(struct slice_list names, const struct router *r);
bool router_of_value(const struct checked_table *table, struct slice_list names, struct size_list order,
                     const struct value *v, struct router *out);
bool entry_of_value(struct slice_list names, struct size_list order, const struct value *v,
                    struct route_entry *out);

struct routes {
    struct arena arena;
    struct checked_table table;
    struct slice_list names;            // parameter names, in declaration order
    struct size_list order;             // indices of `names`, in name order
    struct slice_list queries;          // query parameter names
    struct slice_list identity_queries; // query parameters that identify an entity
    struct declared_declared_list rows; // the routes, for the location codec
    struct declared_param_list typed;   // typed parameters, by route
    struct redirect_redirect_list redirects;
};

// The static pages of a route, when it declares them, copied into the arena.
static void allowed_pages(const struct plan *p, uint32_t route, struct slice_list_option *out) {
    *out = (struct slice_list_option){};
    if (!slice_is(plan_string(p, routes_pages(p, route)), "@static")) return;
    struct range args = routes_pages_args(p, route);
    struct value list;
    if (!value_decode(p->data + args.start, args.count, &list)) return;
    struct slice_list pages = {};
    bool listed = list.kind == LIST;
    for (uint32_t i = 0; listed && i < count_of(&list); ++i) {
        const struct value *item = item_of(&list, i);
        if (item->kind == STRING)
            PUSH(&pages, slice_copy(text_of(item)));
        else
            listed = false;
    }
    drop(list);
    if (listed) *out = (struct slice_list_option){true, pages};
}

static void add_routes(const struct plan *p, struct route_table *table) {
    for (uint32_t i = 0; i < p->count[TABLE_ROUTES]; ++i) {
        struct route_route route = {
            .name = plan_string(p, routes_name(p, i)),
            .pattern = plan_string(p, routes_pattern(p, i)),
            .tab = routes_tab(p, i),
            .notfound = routes_notfound(p, i),
        };
        uint32_t parent = routes_parent(p, i);
        if (parent != NONE) route.parent = (struct size_option){true, parent};
        allowed_pages(p, i, &route.allowed_values);
        PUSH(&table->routes, route);
    }
}

// The order of the parameter names, by name.
static int by_name(void *context, const void *a, const void *b) {
    const struct slice_list *names = context;
    return slice_compare(names->at[*(const size_t *)a], names->at[*(const size_t *)b]);
}

static void add_order(struct routes *r) {
    for (uint32_t i = 0; i < r->names.count; ++i)
        PUSH(&r->order, (size_t)i);
    sort_with(r->order.at, r->order.count, sizeof *r->order.at, by_name, &r->names);
}

static void add_queries(const struct plan *p, struct routes *r) {
    for (uint32_t i = 0; i < p->count[TABLE_QUERY_PARAMS]; ++i)
        PUSH(&r->queries, plan_string(p, query_params_name(p, i)));
}

static void add_identity_queries(const struct plan *p, struct routes *r) {
    for (uint32_t i = 0; i < p->count[TABLE_ROUTE_PARAMS]; ++i) {
        if (!route_params_is_query(p, i) || !route_params_identity(p, i)) continue;
        struct slice name = plan_string(p, route_params_name(p, i));
        if (!slice_list_has(r->identity_queries, name)) PUSH(&r->identity_queries, name);
    }
}

// The comma-separated enumeration of a parameter, empty when it has none.
static struct slice_list variants_of(struct slice raw) {
    if (!raw.length) return (struct slice_list){};
    return slice_split(raw, TEXT(","));
}

static struct declared_param declared_param_of(const struct plan *p, uint32_t i) {
    struct declared_param param = {
        .route_index = route_params_route(p, i),
        .name = plan_string(p, route_params_name(p, i)),
        .required = route_params_required(p, i),
        .identity = route_params_identity(p, i),
    };
    switch (route_params_kind(p, i)) {
    case ROUTE_PARAM_KIND_TEXT: param.kind.kind = MODEL_KIND_TEXT; break;
    case ROUTE_PARAM_KIND_SAFE_UINT: param.kind.kind = MODEL_KIND_SAFE_UINT; break;
    case ROUTE_PARAM_KIND_SAFE_INT: param.kind.kind = MODEL_KIND_SAFE_INT; break;
    case ROUTE_PARAM_KIND_BOOL: param.kind.kind = MODEL_KIND_BOOL; break;
    default:
        param.kind.kind = MODEL_KIND_ENUM;
        param.kind.enum_ = variants_of(plan_string(p, route_params_enum_values(p, i)));
        break;
    }
    struct slice fallback = plan_string(p, route_params_default_value(p, i));
    if (fallback.length) param.default_value = (struct slice_option){true, fallback};
    return param;
}

// The typed parameters grouped by route, in declaration order within each route.
static void add_typed(const struct plan *p, struct routes *r) {
    uint32_t routes = p->count[TABLE_ROUTES];
    uint32_t *offset = allocate((routes + 1) * sizeof *offset);
    for (uint32_t i = 0; i < p->count[TABLE_ROUTE_PARAMS]; ++i) {
        uint32_t route = route_params_route(p, i);
        if (route < routes) offset[route + 1]++;
    }
    for (uint32_t route = 0; route < routes; ++route)
        offset[route + 1] += offset[route];
    uint32_t total = offset[routes];
    r->typed.at = allocate(total * sizeof *r->typed.at);
    r->typed.count = r->typed.room = total;
    for (uint32_t i = 0; i < p->count[TABLE_ROUTE_PARAMS]; ++i) {
        uint32_t route = route_params_route(p, i);
        if (route < routes) r->typed.at[offset[route]++] = declared_param_of(p, i);
    }
}

// The `(target, source)` pairs of a redirect's `param_map`, which is `target=source,…`.
static struct slice_slice_pair_list param_pairs(struct slice raw) {
    struct slice_slice_pair_list pairs = {};
    struct slice_list pieces = slice_split(raw, TEXT(","));
    for (uint32_t i = 0; i < pieces.count; ++i) {
        struct slice target, source;
        if (pieces.at[i].length && slice_split_once(pieces.at[i], TEXT("="), &target, &source))
            PUSH(&pairs, ((struct slice_slice_pair){target, source}));
    }
    return pairs;
}

static void add_redirects(const struct plan *p, struct routes *r) {
    for (uint32_t i = 0; i < p->count[TABLE_REDIRECTS]; ++i) {
        uint32_t to = redirects_to_route(p, i);
        if (to >= p->count[TABLE_ROUTES]) continue;
        struct redirect_redirect redirect = {
            .from_pattern = plan_string(p, redirects_from_pattern(p, i)),
            .to_route = plan_string(p, routes_name(p, to)),
            .param_map = param_pairs(plan_string(p, redirects_param_map(p, i))),
            .status = (uint16_t)redirects_status(p, i),
        };
        PUSH(&r->redirects, redirect);
    }
}

// The routes as the location codec reads them.
static void add_rows(struct routes *r, const struct route_table *table) {
    for (uint32_t i = 0; i < table->routes.count; ++i) {
        const struct route_route *route = &table->routes.at[i];
        struct declared_declared row = {
            .name = route->name,
            .pattern = route->pattern,
            .parent = route->parent,
            .tab = route->tab,
            .notfound = route->notfound,
        };
        if (route->allowed_values.some)
            row.pages = (struct static_pages_option){true, {route->allowed_values.value}};
        PUSH(&r->rows, row);
    }
}

static bool record_is(const struct plan *p, uint32_t type, const char *name, struct slice_list keys,
                      struct range *fields) {
    if (types_kind(p, type) != TYPE_KIND_RECORD || !slice_is(plan_string(p, types_name(p, type)), name))
        return false;
    *fields = types_fields(p, type);
    if (fields->count != keys.count) return false;
    for (uint32_t i = 0; i < keys.count; ++i)
        if (!slice_equal(plan_string(p, fields_name(p, fields->start + i)), keys.at[i])) return false;
    return true;
}

static bool elem_is(const struct plan *p, uint32_t type, uint32_t *elem) {
    if (types_kind(p, type) != TYPE_KIND_LIST) return false;
    *elem = types_elem(p, type);
    return *elem != NONE;
}

static uint32_t field_type(const struct plan *p, struct range fields, uint32_t i) {
    return fields_ty(p, fields.start + i);
}

// The plan declares the router as a record of records, which the calls read: Router, its Tab
// list, and the Entry list of each tab with its Params record.
static bool check_shape(const struct plan *p, struct slice_list names) {
    struct slice router_keys[] = {TEXT("tab"), TEXT("tabs"), TEXT("next")};
    struct slice tab_keys[] = {TEXT("name"), TEXT("stack")};
    struct slice entry_keys[] = {TEXT("id"),  TEXT("name"),   TEXT("url"),
                                 TEXT("tab"), TEXT("params"), TEXT("fragment")};
    struct range router, tab, entry, params;
    uint32_t tab_type, entry_type;
    if (!record_is(p, slots_ty(p, p->router), "Router", (struct slice_list){router_keys, 3, 3}, &router))
        return false;
    if (!elem_is(p, field_type(p, router, 1), &tab_type)) return false;
    if (!record_is(p, tab_type, "Tab", (struct slice_list){tab_keys, 2, 2}, &tab)) return false;
    if (!elem_is(p, field_type(p, tab, 1), &entry_type)) return false;
    if (!record_is(p, entry_type, "Entry", (struct slice_list){entry_keys, 6, 6}, &entry)) return false;
    if (!record_is(p, field_type(p, entry, 4), "Params", names, &params)) return false;
    if (types_kind(p, field_type(p, router, 2)) != TYPE_KIND_NUMBER) return false;
    if (types_kind(p, field_type(p, entry, 0)) != TYPE_KIND_NUMBER) return false;
    uint32_t texts[] = {
        field_type(p, router, 0), field_type(p, tab, 0),   field_type(p, entry, 1),
        field_type(p, entry, 2),  field_type(p, entry, 3), field_type(p, entry, 5),
    };
    for (uint32_t i = 0; i < 6; ++i)
        if (types_kind(p, texts[i]) != TYPE_KIND_STRING) return false;
    for (uint32_t i = 0; i < params.count; ++i)
        if (types_kind(p, fields_ty(p, params.start + i)) != TYPE_KIND_STRING) return false;
    return true;
}

static bool open_routes(struct routes *r, const struct plan *p, struct slice *message) {
    struct route_table table = {};
    add_routes(p, &table);
    struct check_error error = {};
    if (!checked_table_new(table, p->count[TABLE_ROUTES] > 4, &r->table, &error)) {
        *message = error.message;
        return false;
    }
    const struct route_table *checked = checked_table_deref(&r->table);
    r->names = route_table_param_names(checked);
    add_order(r);
    add_queries(p, r);
    add_identity_queries(p, r);
    add_typed(p, r);
    add_redirects(p, r);
    add_rows(r, checked);
    if (!check_shape(p, r->names)) {
        *message = TEXT("router slot requires the declared Router, Tab, Entry and Params shapes");
        return false;
    }
    return true;
}

struct routes *routes_open(struct plan *p, struct builder *reason) {
    if (p->router == NONE) {
        put(reason, TEXT("router slot requires the declared Router, Tab, Entry and Params shapes"));
        return nullptr;
    }
    struct routes *r = heap_allocate(sizeof *r);
    arena_open(&r->arena);
    struct slice message = {};
    bool ok = open_routes(r, p, &message);
    arena_leave(&r->arena);
    if (!ok) {
        put(reason, message);
        arena_free(&r->arena);
        heap_release(r);
        return nullptr;
    }
    return r;
}

void routes_close(struct routes *r) {
    if (!r) return;
    arena_free(&r->arena);
    heap_release(r);
}

// The location with its declared redirect applied, or the location when it has none or the
// codec refuses it.
static struct slice resolve_redirect(const struct routes *r, struct slice location) {
    if (!r->redirects.count) return location;
    struct slice resolved = {};
    struct model_refusal refusal = {};
    if (declared_canonical_resolved(r->rows, r->names, r->queries, r->typed, r->redirects, true,
                                    (struct slice_option){true, location}, &resolved, &refusal))
        return resolved;
    return location;
}

bool routes_launch(struct routes *r, struct slice location, bool rooted, struct value *out,
                   struct slice *reason) {
    struct router_route_refusal_option_pair start =
        checked_table_launch(&r->table, resolve_redirect(r, location), rooted);
    if (start.second.some) {
        *reason = start.second.value.message;
        return false;
    }
    *out = value_of_router(r->names, &start.first);
    return true;
}

static bool routing_value(struct call *c, struct routes **r) {
    *r = session_routes(c->session);
    return *r != nullptr || refuse_call(c, TRAP_TYPE_MISMATCH);
}

static bool argument_router(struct call *c, const struct routes *r, struct router *out) {
    if (router_of_value(&r->table, r->names, r->order, &c->arguments[0], out)) return true;
    return refuse_call(c, TRAP_TYPE_MISMATCH);
}

static bool argument_entry(struct call *c, const struct routes *r, struct route_entry *out) {
    if (entry_of_value(r->names, r->order, &c->arguments[0], out)) return true;
    return refuse_call(c, TRAP_TYPE_MISMATCH);
}

// Answers a verb with its new router. A refusal is noted with the verb's name and leaves the
// router as it was.
static bool answer_verb(struct call *c, const struct routes *r, struct slice intent,
                        struct router_route_refusal_option_pair result, struct value *out) {
    if (result.second.some) {
        session_refuse(c->session, intent, result.second.value.message);
        return give_first(c, out);
    }
    return give_collection(c, value_of_router(r->names, &result.first), out);
}

bool call_open(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice location;
    if (!routing_value(c, &r) || !text_argument(c, 1, &location) || !argument_router(c, r, &current))
        return false;
    return answer_verb(c, r, TEXT("open"),
                       router_open(checked_table_deref(&r->table), current, resolve_redirect(r, location)),
                       out);
}

bool call_push(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice location;
    if (!routing_value(c, &r) || !text_argument(c, 1, &location) || !argument_router(c, r, &current))
        return false;
    return answer_verb(c, r, TEXT("push"),
                       router_push(checked_table_deref(&r->table), current, resolve_redirect(r, location)),
                       out);
}

bool call_go(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice location;
    if (!routing_value(c, &r) || !text_argument(c, 1, &location) || !argument_router(c, r, &current))
        return false;
    return answer_verb(c, r, TEXT("go"),
                       router_go(checked_table_deref(&r->table), current, resolve_redirect(r, location)),
                       out);
}

bool call_replace(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice location;
    if (!routing_value(c, &r) || !text_argument(c, 1, &location) || !argument_router(c, r, &current))
        return false;
    return answer_verb(c, r, TEXT("replace"),
                       router_replace_entity(checked_table_deref(&r->table), current,
                                             resolve_redirect(r, location), r->identity_queries),
                       out);
}

// A reset that goes through is noted for the session after its answer is built.
bool call_reset(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice location;
    if (!routing_value(c, &r) || !text_argument(c, 1, &location) || !argument_router(c, r, &current))
        return false;
    struct router_route_refusal_option_pair result =
        router_reset(checked_table_deref(&r->table), current, resolve_redirect(r, location));
    bool went = !result.second.some;
    if (!answer_verb(c, r, TEXT("reset"), result, out)) return false;
    if (went) session_note_reset(c->session);
    return true;
}

bool call_select(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice name;
    if (!routing_value(c, &r) || !text_argument(c, 1, &name) || !argument_router(c, r, &current))
        return false;
    return answer_verb(c, r, TEXT("select"), router_select(checked_table_deref(&r->table), current, name),
                       out);
}

bool call_back(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    if (!routing_value(c, &r) || !argument_router(c, r, &current)) return false;
    return answer_verb(c, r, TEXT("back"), router_back(checked_table_deref(&r->table), current), out);
}

bool call_stack(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    if (!routing_value(c, &r) || !argument_router(c, r, &current)) return false;
    struct route_entry_list stack = router_stack(&current);
    struct value *entries = allocate(stack.count * sizeof *entries);
    for (uint32_t i = 0; i < stack.count; ++i)
        entries[i] = value_of_entry(r->names, &stack.at[i]);
    return give_collection(c, collect(LIST, entries, stack.count), out);
}

bool call_top(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    if (!routing_value(c, &r) || !argument_router(c, r, &current)) return false;
    const struct route_entry *top = router_top(&current);
    if (!top) return refuse_call(c, TRAP_TYPE_MISMATCH);
    *out = value_of_entry(r->names, top);
    return true;
}

bool call_depth(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    if (!routing_value(c, &r) || !argument_router(c, r, &current)) return false;
    return give_number((double)router_depth(&current), out);
}

bool call_params(struct call *c, struct value *out) {
    struct routes *r;
    struct router current;
    struct slice name;
    if (!routing_value(c, &r) || !argument_router(c, r, &current) || !text_argument(c, 1, &name))
        return false;
    struct slice_list values = router_params(&current, name);
    struct value *items = allocate(values.count * sizeof *items);
    for (uint32_t i = 0; i < values.count; ++i)
        items[i] = text_value(values.at[i]);
    return give_collection(c, collect(LIST, items, values.count), out);
}

bool call_search_param(struct call *c, struct value *out) {
    struct routes *r;
    struct route_entry entry;
    struct slice name;
    if (!routing_value(c, &r) || !argument_entry(c, r, &entry) || !text_argument(c, 1, &name)) return false;
    *out = text_value(location_search_param(&entry, name));
    return true;
}

bool call_fragment(struct call *c, struct value *out) {
    struct routes *r;
    struct route_entry entry;
    if (!routing_value(c, &r) || !argument_entry(c, r, &entry)) return false;
    *out = text_value(entry.fragment);
    return true;
}
