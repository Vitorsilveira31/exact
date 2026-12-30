// location/src/declared.rs
#include "location.h"

static const struct model_place MAIN_ONLY_1[] = {{.kind = MODEL_PLACE_MAIN}};
static const struct model_place_list MAIN_ONLY = {(void *)MAIN_ONLY_1, 1, 0};
static const struct model_place MAIN_AND_CONTEXT_1[] = {{.kind = MODEL_PLACE_MAIN},
                                                        {.kind = MODEL_PLACE_CONTEXT}};
static const struct model_place_list MAIN_AND_CONTEXT = {(void *)MAIN_AND_CONTEXT_1, 2, 0};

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

// The first typed parameter declared for a route row under `name`.
static const struct declared_param *declared_typed_param(struct declared_param_list typed_params,
                                                         size_t route_index, struct slice name) {
    EACH (p, typed_params)
        if (p->route_index == route_index && slice_equal(p->name, name))
            return p;
    return nullptr;
}

// declared.rs:56-63
static void declared_add(struct location_model_param_list *out, struct slice name, struct model_kind kind,
                         bool required) {
    EACH (e, *out)
        if (slice_equal(e->name, name))
            return;
    PUSH(out, ((struct location_model_param){name, kind, required}));
}

static bool declared_any_required(struct location_model_param_list params) {
    EACH (p, params)
        if (p->required)
            return true;
    return false;
}

// declared.rs:46-129
bool declared_with_table_typed_window_policy_slice_option_pair(
    struct declared_declared_list rows, struct slice_list params, struct slice_list queries,
    struct declared_param_list typed_params,
    bool (*f)(void *context, const struct model_routes *, struct location_model_param_list_list,
              struct window_policy_slice_option_pair *out, struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error) {
    struct location_model_param_list_list param_defs = {};
    EACH (r, rows) {
        size_t row_idx = (size_t)(r - rows.at);
        struct location_model_param_list defs = {};
        EACH (seg, slice_split(r->pattern, TEXT("/"))) {
            struct slice name = {};
            if (slice_strip_prefix(*seg, TEXT(":"), &name) && slice_list_has(params, name)) {
                const struct declared_param *typed = declared_typed_param(typed_params, row_idx, name);
                struct model_kind kind = typed ? typed->kind : (struct model_kind){.kind = MODEL_KIND_TEXT};
                declared_add(&defs, name, kind, true);
            }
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
        const struct declared_declared *r = &rows.at[i];
        if (!r->notfound && r->tab && !declared_any_required(param_defs.at[i]))
            PUSH(&tab_contexts, r->name);
    }
    bool has_tab_contexts = tab_contexts.count >= 2;
    struct model_route_list routes = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        const struct declared_declared *r = &rows.at[i];
        if (r->notfound)
            continue;
        bool is_context_tab = has_tab_contexts && r->tab && slice_list_has(tab_contexts, r->name);
        bool allows_context = has_tab_contexts && !r->tab;
        // A parent index past the rows names no row, which the table refuses.
        struct slice_option parent = {};
        if (r->parent.some)
            parent = (struct slice_option){true, r->parent.value < rows.count ? rows.at[r->parent.value].name
                                                                              : TEXT("")};
        PUSH(&routes,
             ((struct model_route){
                 .name = r->name,
                 .pattern = r->pattern,
                 .params = param_defs.at[i],
                 .places = is_context_tab ? MAIN_AND_CONTEXT : MAIN_ONLY,
                 .contexts = allows_context ? tab_contexts : (struct slice_list){},
                 .default_context = allows_context ? declared_ancestor_tab(rows, (size_t)i, tab_contexts)
                                                   : (struct slice_option){},
                 .parent = parent,
                 .presentation = MODEL_PRESENTATION_COLUMN,
             }));
    }
    struct slice_static_pages_pair_list pages = {};
    for (uint32_t i = 0; i < rows.count; i++)
        if (rows.at[i].pages.some)
            PUSH(&pages, ((struct slice_static_pages_pair){rows.at[i].name,
                                                           static_pages_clone(&rows.at[i].pages.value)}));
    struct model_routes table = {};
    if (!model_routes_with_static_pages(routes, pages, &table, error))
        return false;
    return f(context, &table, param_defs, out, error);
}
