// loader/src/launch.rs
#include "loader.h"

static void launch_push_hex(struct builder *out, uint8_t b, bool upper);
struct api_work_unit_option launch_resolve_with(const struct plan *plan, const struct launch_row_slice *row,
                                                const struct route_entry *entry, struct slice_list params,
                                                struct size_option route_idx);
static bool launch_admitted_by_route_guards(const struct plan *plan, size_t route, struct slice resource);
static struct plan_value_option launch_eval(const struct launch_set_launch *t,
                                            const struct route_entry *entry, struct slice_list params);
static bool launch_write_fields_json(struct slice_launch_set_launch_pair_list fields,
                                     const struct route_entry *entry, struct slice_list params,
                                     struct builder *out);
static bool launch_write_launch_json(const struct launch_set_launch *t, const struct route_entry *entry,
                                     struct slice_list params, struct builder *out);
static void launch_write_json_string(struct slice s, struct builder *out);

// launch.rs:14-19
static void launch_push_hex(struct builder *out, uint8_t b, bool upper) {
    uint8_t alpha = upper ? 'A' - 10 : 'a' - 10;
    uint8_t high = b >> 4, low = b & 0xF;
    put_byte(out, (char)(high < 10 ? '0' + high : alpha + high));
    put_byte(out, (char)(low < 10 ? '0' + low : alpha + low));
}

// launch.rs:31-56
struct api_work_unit_u32_pair_list launch_requests_with(struct u8_list plan_bytes, struct slice url) {
    struct plan plan = {};
    struct plan_error error = {};
    if (!plan_decode(plan_bytes, &plan, &error))
        return (struct api_work_unit_u32_pair_list){};
    struct launch_set_slice set = launch_set_slice_derive(&plan);
    struct slice path = url;
    uint32_t scheme = slice_find(url, TEXT("://"), 0);
    if (scheme != NONE) {
        uint32_t slash = slice_find(url, TEXT("/"), scheme + 3);
        path = slash == NONE ? TEXT("/") : slice_from(url, slash);
    }
    if (!set.rows.count)
        return (struct api_work_unit_u32_pair_list){};
    struct route_entry_option_slice_list_size_option_triple_option top = launch_top(&plan, path);
    if (!top.some)
        return (struct api_work_unit_u32_pair_list){};
    const struct route_entry *entry = top.value.first.some ? &top.value.first.value : nullptr;
    struct api_work_unit_u32_pair_list out = {};
    EACH (row, set.rows) {
        struct api_work_unit_option request =
            launch_resolve_with(&plan, row, entry, top.value.second, top.value.third);
        if (!request.some)
            continue;
        struct u32_option timeout = plan_timeout_named(&plan, row->source);
        struct api_work_unit_u32_pair pair = {request.value, timeout.some ? timeout.value : 0};
        PUSH(&out, pair);
    }
    return out;
}

// launch.rs:67-72
struct u32_option launch_resource_id(const struct plan *plan, struct slice name) {
    for (uint32_t i = 0; i < plan->resources.count; i++)
        if (slice_equal(plan_str(plan, plan->resources.at[i].name), name))
            return (struct u32_option){true, i};
    return (struct u32_option){};
}

// launch.rs:120-192
struct api_work_unit_option launch_resolve_with(const struct plan *plan, const struct launch_row_slice *row,
                                                const struct route_entry *entry, struct slice_list params,
                                                struct size_option route_idx) {
    if (route_idx.some && !launch_admitted_by_route_guards(plan, route_idx.value, row->resource))
        return (struct api_work_unit_option){};
    struct plan_value_option gate = launch_eval(&row->gate, entry, params);
    if (!gate.some || gate.value.kind != PLAN_VALUE_BOOL || !gate.value.bool_)
        return (struct api_work_unit_option){};
    struct builder out = {};
    struct slice rest = row->url;
    for (;;) {
        uint32_t open = slice_find(rest, TEXT("{"), 0);
        if (open == NONE)
            break;
        uint32_t close = slice_find(rest, TEXT("}"), open);
        if (close == NONE)
            return (struct api_work_unit_option){};
        struct slice name = slice_range(rest, open + 1, close);
        struct launch_set_launch *arg = nullptr;
        EACH (pair, row->args)
            if (slice_equal(pair->first, name)) {
                arg = &pair->second;
                break;
            }
        if (!arg)
            return (struct api_work_unit_option){};
        put(&out, slice_to(rest, open));
        struct plan_value_option val = launch_eval(arg, entry, params);
        if (!val.some)
            return (struct api_work_unit_option){};
        struct builder scratch = {};
        struct slice text = {};
        switch (val.value.kind) {
        case PLAN_VALUE_NUMBER:
            js_push_js(val.value.number, &scratch);
            text = built(&scratch);
            break;
        case PLAN_VALUE_BOOL:
            text = val.value.bool_ ? TEXT("true") : TEXT("false");
            break;
        default: {
            struct slice_option s = plan_value_as_str(&val.value);
            if (!s.some)
                return (struct api_work_unit_option){};
            text = s.value;
        }
        }
        // RFC 6570 simple expansion: every byte but the unreserved, as `%XX`.
        for (uint32_t k = 0; k < text.length; k++) {
            uint8_t b = (uint8_t)text.at[k];
            if (is_ascii_alphanumeric(b) || b == '-' || b == '.' || b == '_' || b == '~') {
                put_byte(&out, (char)b);
            } else {
                put_byte(&out, '%');
                launch_push_hex(&out, b, true);
            }
        }
        rest = slice_from(rest, close + 1);
    }
    put(&out, rest);
    struct builder buf = {};
    switch (row->body.kind) {
    case LAUNCH_BODY_SLICE_EMPTY:
        break;
    case LAUNCH_BODY_SLICE_JSON:
        if (!launch_write_fields_json(row->args, entry, params, &buf))
            return (struct api_work_unit_option){};
        break;
    case LAUNCH_BODY_SLICE_GRAPHQL:
        put(&buf, TEXT("{\"query\":"));
        launch_write_json_string(row->body.graphql, &buf);
        put(&buf, TEXT(",\"variables\":"));
        if (!launch_write_fields_json(row->args, entry, params, &buf))
            return (struct api_work_unit_option){};
        put_byte(&buf, '}');
        break;
    }
    struct u8_list body = bytes_of_text(built(&buf));
    bool get = slice_is(row->method, "GET") && !body.count;
    bool post = slice_is(row->method, "POST") && row->body.kind == LAUNCH_BODY_SLICE_GRAPHQL;
    return (struct api_work_unit_option){true,
                                         {
                                             .target = row->resource,
                                             .method = row->method,
                                             .url = built(&out),
                                             .headers = slice_slice_pair_list_clone(row->headers),
                                             .body = body,
                                             .forced = false,
                                             .cacheable = get || post,
                                         }};
}

// launch.rs:196-219
// Route-guard Hold suppression matching `CoreEngine::open` and `web/src/route_requests.rs:76-97`.
static bool launch_admitted_by_route_guards(const struct plan *plan, size_t route, struct slice resource) {
    if (!plan->route_guards.count)
        return true;
    struct u32_option res = launch_resource_id(plan, resource);
    bool guarded = false;
    struct size_option cursor = {true, route};
    while (cursor.some) {
        size_t r_idx = cursor.value;
        EACH (g, plan->route_guards) {
            if (g->route != r_idx)
                continue;
            guarded = true;
            struct u32_list ids = plan_route_guard_resource_ids(plan, g);
            EACH (id, ids)
                if (res.some && *id == res.value)
                    return true;
        }
        cursor = (struct size_option){};
        if (r_idx < plan->routes.count && plan->routes.at[r_idx].parent.some)
            cursor = (struct size_option){true, plan->routes.at[r_idx].parent.value};
    }
    return !guarded;
}

// launch.rs:223-278
struct route_entry_option_slice_list_size_option_triple_option launch_top(const struct plan *plan,
                                                                          struct slice url) {
    if (!plan->router.some) {
        if (!slice_is(url, "/"))
            return (struct route_entry_option_slice_list_size_option_triple_option){};
        return (struct route_entry_option_slice_list_size_option_triple_option){true, {}};
    }
    struct route_table table = {};
    EACH (r, plan->routes)
        PUSH(&table.routes, (struct route_route){
                                .name = plan_str(plan, r->name),
                                .pattern = plan_str(plan, r->pattern),
                                .parent = r->parent.some ? (struct size_option){true, r->parent.value}
                                                         : (struct size_option){},
                                .tab = r->tab,
                                .notfound = r->notfound,
                                .allowed_values = plan_route_static_pages(plan, r),
                            });
    struct declared_declared_list declared = {};
    EACH (r, table.routes)
        PUSH(&declared,
             (struct declared_declared){
                 .name = r->name,
                 .pattern = r->pattern,
                 .parent = r->parent,
                 .tab = r->tab,
                 .notfound = r->notfound,
                 .pages = r->allowed_values.some
                              ? (struct static_pages_option){true, static_pages_new(r->allowed_values.value)}
                              : (struct static_pages_option){},
             });
    struct slice_list names = route_table_param_names(&table);
    struct slice_list queries = {};
    EACH (q, plan->query_params)
        PUSH(&queries, plan_str(plan, q->name));
    struct slice location = {};
    struct model_refusal refusal = {};
    if (!declared_canonical(declared, names, queries, (struct slice_option){true, url}, &location, &refusal))
        return (struct route_entry_option_slice_list_size_option_triple_option){};
    struct router_route_refusal_option_pair rooted = router_launch_rooted(&table, location);
    struct router router = rooted.first;
    if (rooted.second.some)
        router = router_launch_rooted(&table, TEXT("/")).first;
    const struct route_entry *entry = router_top(&router);
    if (!entry)
        return (struct route_entry_option_slice_list_size_option_triple_option){};
    struct size_option route_idx = {};
    for (uint32_t i = 0; i < plan->routes.count; i++)
        if (!plan->routes.at[i].notfound
            && slice_equal(plan_str(plan, plan->routes.at[i].name), entry->name)) {
            route_idx = (struct size_option){true, i};
            break;
        }
    struct slice_list params = {};
    EACH (n, names) {
        struct slice_option v = route_params_get(&entry->params, *n);
        PUSH(&params, v.some ? v.value : (struct slice){});
    }
    return (struct route_entry_option_slice_list_size_option_triple_option){
        true, {{true, route_entry_clone(entry)}, params, route_idx}};
}

// launch.rs:282-306
// What `t` is at the top entry `entry` with the parameter record `params`.
static struct plan_value_option launch_eval(const struct launch_set_launch *t,
                                            const struct route_entry *entry, struct slice_list params) {
    switch (t->kind) {
    case LAUNCH_SET_LAUNCH_LITERAL:
        return (struct plan_value_option){true, t->literal};
    case LAUNCH_SET_LAUNCH_ROUTE_NAME:
        if (!entry)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_str(entry->name)};
    case LAUNCH_SET_LAUNCH_PARAM:
        if (t->param >= params.count)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_str(params.at[t->param])};
    case LAUNCH_SET_LAUNCH_QUERY:
        if (!entry)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_str(location_search_param(entry, t->query))};
    case LAUNCH_SET_LAUNCH_EQ: {
        struct plan_value_option a = launch_eval(t->eq.left, entry, params);
        if (!a.some)
            return (struct plan_value_option){};
        struct plan_value_option b = launch_eval(t->eq.right, entry, params);
        if (!b.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){
            true, {.kind = PLAN_VALUE_BOOL, .bool_ = plan_value_equal(&a.value, &b.value)}};
    }
    case LAUNCH_SET_LAUNCH_NOT: {
        struct plan_value_option a = launch_eval(t->not, entry, params);
        if (!a.some || a.value.kind != PLAN_VALUE_BOOL)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = !a.value.bool_}};
    }
    case LAUNCH_SET_LAUNCH_IF: {
        struct plan_value_option c = launch_eval(t->if_.condition, entry, params);
        if (!c.some || c.value.kind != PLAN_VALUE_BOOL)
            return (struct plan_value_option){};
        return launch_eval(c.value.bool_ ? t->if_.yes : t->if_.no, entry, params);
    }
    case LAUNCH_SET_LAUNCH_RECORD: {
        struct plan_value_list items = {};
        EACH (f, t->record) {
            struct plan_value_option v = launch_eval(&f->second, entry, params);
            if (!v.some)
                return (struct plan_value_option){};
            PUSH(&items, v.value);
        }
        return (struct plan_value_option){true, plan_value_record(items)};
    }
    case LAUNCH_SET_LAUNCH_OPT_SOME: {
        struct plan_value_option v = launch_eval(t->opt_some, entry, params);
        if (!v.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, plan_value_some(v.value)};
    }
    }
    UNREACHABLE("launch kind");
}

// Orders the indices of `fields` by name. The sort is stable, so equal names keep their order.
static int launch_field_order(void *context, const void *a, const void *b) {
    const struct slice_launch_set_launch_pair_list *fields = context;
    size_t x = *(const size_t *)a, y = *(const size_t *)b;
    return slice_compare(fields->at[x].first, fields->at[y].first);
}

// launch.rs:309-345
static bool launch_write_fields_json(struct slice_launch_set_launch_pair_list fields,
                                     const struct route_entry *entry, struct slice_list params,
                                     struct builder *out) {
    put_byte(out, '{');
    bool ordered = true;
    for (uint32_t k = 1; k < fields.count && ordered; k++)
        ordered = slice_compare(fields.at[k - 1].first, fields.at[k].first) < 0;
    struct size_list idx = {};
    if (!ordered) {
        for (uint32_t k = 0; k < fields.count; k++)
            PUSH(&idx, (size_t)k);
        SORT_WITH(&idx, launch_field_order, &fields);
    }
    bool first = true;
    for (uint32_t pos = 0; pos < fields.count; pos++) {
        uint32_t i = ordered ? pos : (uint32_t)idx.at[pos];
        bool duplicate = !ordered && pos + 1 < fields.count
                         && slice_equal(fields.at[idx.at[pos + 1]].first, fields.at[i].first);
        if (duplicate) {
            // Only the last value is sent, but a bad earlier value still refuses the row.
            struct builder discarded = {};
            if (!launch_write_launch_json(&fields.at[i].second, entry, params, &discarded))
                return false;
            continue;
        }
        if (!first)
            put_byte(out, ',');
        first = false;
        launch_write_json_string(fields.at[i].first, out);
        put_byte(out, ':');
        if (!launch_write_launch_json(&fields.at[i].second, entry, params, out))
            return false;
    }
    put_byte(out, '}');
    return true;
}

// launch.rs:348-378
static bool launch_write_launch_json(const struct launch_set_launch *t, const struct route_entry *entry,
                                     struct slice_list params, struct builder *out) {
    switch (t->kind) {
    case LAUNCH_SET_LAUNCH_RECORD:
        return launch_write_fields_json(t->record, entry, params, out);
    case LAUNCH_SET_LAUNCH_OPT_SOME:
        return launch_write_launch_json(t->opt_some, entry, params, out);
    case LAUNCH_SET_LAUNCH_IF: {
        struct plan_value_option c = launch_eval(t->if_.condition, entry, params);
        if (!c.some || c.value.kind != PLAN_VALUE_BOOL)
            return false;
        return launch_write_launch_json(c.value.bool_ ? t->if_.yes : t->if_.no, entry, params, out);
    }
    default: {
        struct plan_value_option val = launch_eval(t, entry, params);
        if (!val.some)
            return false;
        const struct plan_value *cur = &val.value;
        while (cur->kind == PLAN_VALUE_OPTION && cur->option)
            cur = cur->option;
        if (cur->kind == PLAN_VALUE_OPTION)
            put(out, TEXT("null"));
        else if (cur->kind == PLAN_VALUE_BOOL)
            put(out, cur->bool_ ? TEXT("true") : TEXT("false"));
        else if (cur->kind == PLAN_VALUE_NUMBER && isfinite(cur->number))
            js_push_js(cur->number, out);
        else {
            struct slice_option s = plan_value_as_str(cur);
            if (!s.some)
                return false;
            launch_write_json_string(s.value, out);
        }
        return true;
    }
    }
}

// launch.rs:381-406
static void launch_write_json_string(struct slice s, struct builder *out) {
    put_byte(out, '"');
    uint32_t start = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = (uint8_t)s.at[i];
        if (b >= 0x20 && b != '"' && b != '\\')
            continue;
        put(out, slice_range(s, start, i));
        switch (b) {
        case '"':
            put(out, TEXT("\\\""));
            break;
        case '\\':
            put(out, TEXT("\\\\"));
            break;
        case 0x08:
            put(out, TEXT("\\b"));
            break;
        case 0x0C:
            put(out, TEXT("\\f"));
            break;
        case '\n':
            put(out, TEXT("\\n"));
            break;
        case '\r':
            put(out, TEXT("\\r"));
            break;
        case '\t':
            put(out, TEXT("\\t"));
            break;
        default:
            put(out, TEXT("\\u00"));
            launch_push_hex(out, b, false);
        }
        start = i + 1;
    }
    put(out, slice_from(s, start));
    put_byte(out, '"');
}
