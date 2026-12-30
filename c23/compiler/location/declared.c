// location/src/declared.rs
#include "location.h"

static const struct model_place MAIN_ONLY_1[] = {{.kind = MODEL_PLACE_MAIN}};
static const struct model_place_list MAIN_ONLY = {(void *)MAIN_ONLY_1, 1, 0};
static const struct model_place MAIN_AND_CONTEXT_1[] = {{.kind = MODEL_PLACE_MAIN},
                                                        {.kind = MODEL_PLACE_CONTEXT}};
static const struct model_place_list MAIN_AND_CONTEXT = {(void *)MAIN_AND_CONTEXT_1, 2, 0};

static struct slice_option declared_ancestor_tab(struct declared_declared_list rows, size_t start,
                                                 struct slice_list tabs);
static void declared_add(struct location_model_param_list *defs, struct slice name, struct model_kind kind,
                         bool required);
static bool declared_spell(const struct model_routes *table, bool allow_fragment, struct slice input,
                           struct slice *out, struct model_refusal *error);
bool declared_spell_url(const struct model_routes *table, struct declared_declared_list rows,
                               struct location_model_param_list_list param_defs, bool allow_fragment,
                               struct slice url, struct slice *out, struct model_refusal *error);

// declared.rs:23-33
static struct slice_option declared_ancestor_tab(struct declared_declared_list rows, size_t start,
                                                 struct slice_list tabs) {
    if (start >= rows.count)
        return (struct slice_option){};
    struct size_option cur = rows.at[start].parent;
    for (uint32_t i = 0; i < rows.count; i++) {
        if (!cur.some || cur.value >= rows.count)
            return (struct slice_option){};
        const struct declared_declared *row = &rows.at[cur.value];
        if (row->tab && slice_list_has(tabs, row->name))
            return (struct slice_option){true, row->name};
        cur = row->parent;
    }
    const struct slice *first = FIRST(tabs);
    return first ? (struct slice_option){true, *first} : (struct slice_option){};
}

// declared.rs:56-63
static void declared_add(struct location_model_param_list *defs, struct slice name, struct model_kind kind,
                         bool required) {
    EACH (e, *defs)
        if (slice_equal(e->name, name))
            return;
    PUSH(defs, {name, kind, required});
}

// declared.rs:46-129
bool declared_with_table_typed(struct declared_declared_list rows, struct slice_list params,
                               struct slice_list queries, struct declared_param_list typed_params,
                               bool (*f)(void *context, const struct model_routes *,
                                         struct location_model_param_list_list, struct slice *out,
                                         struct model_refusal *error),
                               void *context, struct slice *out, struct model_refusal *error) {
    struct location_model_param_list_list param_defs = {};
    for (uint32_t row_idx = 0; row_idx < rows.count; row_idx++) {
        const struct declared_declared *r = &rows.at[row_idx];
        struct location_model_param_list defs = {};
        EACH (segment, slice_split(r->pattern, TEXT("/"))) {
            struct slice name;
            if (!slice_strip_prefix(*segment, TEXT(":"), &name) || !slice_list_has(params, name))
                continue;
            struct model_kind kind = {.kind = MODEL_KIND_TEXT};
            EACH (p, typed_params)
                if (p->route_index == row_idx && slice_equal(p->name, name)) {
                    kind = p->kind;
                    break;
                }
            declared_add(&defs, name, kind, true);
        }
        EACH (p, typed_params)
            if (p->route_index == row_idx)
                declared_add(&defs, p->name, p->kind, p->required);
        EACH (q, queries)
            declared_add(&defs, *q, (struct model_kind){.kind = MODEL_KIND_TEXT}, false);
        PUSH(&param_defs, defs);
    }
    struct slice_list tab_contexts = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        bool required = false;
        EACH (p, param_defs.at[i])
            required |= p->required;
        if (!rows.at[i].notfound && rows.at[i].tab && !required)
            PUSH(&tab_contexts, rows.at[i].name);
    }
    bool has_tab_contexts = tab_contexts.count >= 2;
    struct model_route_list routes = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        const struct declared_declared *r = &rows.at[i];
        if (r->notfound)
            continue;
        bool is_context_tab = has_tab_contexts && r->tab && slice_list_has(tab_contexts, r->name);
        bool allows_context = has_tab_contexts && !r->tab;
        struct slice_option parent = {};
        // A parent index past the rows names no row, which the table refuses.
        if (r->parent.some)
            parent = (struct slice_option){true, r->parent.value < rows.count ? rows.at[r->parent.value].name
                                                                              : (struct slice){}};
        struct model_route route = {
            .name = r->name,
            .pattern = r->pattern,
            .params = param_defs.at[i],
            .places = is_context_tab ? MAIN_AND_CONTEXT : MAIN_ONLY,
            .contexts = allows_context ? tab_contexts : (struct slice_list){},
            .default_context =
                allows_context ? declared_ancestor_tab(rows, i, tab_contexts) : (struct slice_option){},
            .parent = parent,
            .presentation = MODEL_PRESENTATION_COLUMN,
        };
        PUSH(&routes, route);
    }
    struct slice_static_pages_pair_list pages = {};
    EACH (r, rows)
        if (r->pages.some)
            PUSH(&pages, {r->name, static_pages_clone(&r->pages.value)});
    struct model_routes table = {};
    if (!model_routes_with_static_pages(routes, pages, &table, error))
        return false;
    return f(context, &table, param_defs, out, error);
}

struct canonical_context {
    struct declared_declared_list rows;
    struct redirect_redirect_list redirects;
    bool allow_fragment;
    struct slice_option raw;
};

// declared.rs:142-163
static bool declared_canonical_callback(void *context, const struct model_routes *table,
                                        struct location_model_param_list_list param_defs, struct slice *out,
                                        struct model_refusal *error) {
    const struct canonical_context *c = context;
    struct redirect_table redirect = {};
    if (c->redirects.count && !redirect_table_new(table, c->redirects, &redirect, error))
        return false;
    if (!c->raw.some) {
        *out = (struct slice){};
        return true;
    }
    struct slice url = c->raw.value;
    if (!c->allow_fragment && slice_contains(url, TEXT("#"))) {
        *error = model_refuse(REASON_SYNTAX, TEXT("fragment"),
                              TEXT("use an origin-relative path without a fragment or backslash"));
        return false;
    }
    if (c->redirects.count) {
        struct resolved_redirect resolved;
        struct model_refusal refusal;
        if (redirect_table_resolve(&redirect, url, &resolved, &refusal)) {
            *out = resolved.url;
            return true;
        }
        if (refusal.reason != REASON_UNKNOWN_ROUTE) {
            *error = refusal;
            return false;
        }
    }
    return declared_spell_url(table, c->rows, param_defs, c->allow_fragment, url, out, error);
}

// declared.rs:133-165
bool declared_canonical_resolved(struct declared_declared_list rows, struct slice_list params,
                                 struct slice_list queries, struct declared_param_list typed_params,
                                 struct redirect_redirect_list redirects, bool allow_fragment,
                                 struct slice_option raw, struct slice *out, struct model_refusal *error) {
    struct canonical_context context = {rows, redirects, allow_fragment, raw};
    return declared_with_table_typed(rows, params, queries, typed_params, declared_canonical_callback,
                                     &context, out, error);
}

// declared.rs:168-180
static bool declared_spell(const struct model_routes *table, bool allow_fragment, struct slice input,
                           struct slice *out, struct model_refusal *error) {
    struct model_location location;
    if (allow_fragment)
        return model_routes_open_with_fragment(table, input, &location, error)
               && model_routes_url_with_fragment(table, &location, out, error);
    return model_routes_open(table, input, &location, error)
           && model_routes_url(table, &location, out, error);
}

// declared.rs:167-219
bool declared_spell_url(const struct model_routes *table, struct declared_declared_list rows,
                               struct location_model_param_list_list param_defs, bool allow_fragment,
                               struct slice url, struct slice *out, struct model_refusal *error) {
    struct model_refusal refusal;
    if (declared_spell(table, allow_fragment, url, out, &refusal))
        return true;
    if (refusal.reason != REASON_UNKNOWN_ROUTE) {
        *error = refusal;
        return false;
    }
    uint32_t i = 0;
    while (i < rows.count && !rows.at[i].notfound)
        i++;
    if (i == rows.count) {
        *error = refusal;
        return false;
    }
    if (!model_routes_rows(table).count) {
        *error = declared_undeclared();
        return false;
    }
    struct model_route fallback_route = {
        .name = TEXT("notfound"),
        .pattern = TEXT("/"),
        .params = param_defs.at[i],
        .places = MAIN_ONLY,
        .presentation = MODEL_PRESENTATION_COLUMN,
    };
    struct model_route_list fallback = {&fallback_route, 1, 0};
    struct model_routes fallback_table = {};
    if (!model_routes_new(fallback, &fallback_table, error))
        return false;
    struct slice base = url;
    struct slice frag = {};
    bool has_frag = false;
    struct slice before, after;
    if (allow_fragment && slice_split_once(url, TEXT("#"), &before, &after)) {
        base = before;
        frag = after;
        has_frag = true;
    }
    struct slice spelled;
    if (!model_routes_unmatched_url(&fallback_table, base, &spelled, error))
        return false;
    if (has_frag) {
        struct slice encoded = url_encode_fragment(frag);
        if (encoded.length) {
            struct builder text = {};
            put(&text, spelled);
            put_byte(&text, '#');
            put(&text, encoded);
            spelled = built(&text);
        }
    }
    // A canonical spelling can reopen on a declared route, whose rules then win.
    if (declared_spell(table, allow_fragment, spelled, out, &refusal))
        return true;
    if (refusal.reason != REASON_UNKNOWN_ROUTE) {
        *error = refusal;
        return false;
    }
    *out = spelled;
    return true;
}

// declared.rs:301-307
struct model_refusal declared_undeclared(void) {
    return model_refuse(REASON_TABLE, TEXT("router parameter declaration"),
                        TEXT("supply the router's typed Params record"));
}
