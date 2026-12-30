// engine/core-route/src/lib.rs
#include "core-route.h"

static struct slice_slice_pair_list core_route_parse_param_map(struct slice raw);
static struct slice_list_list core_route_enum_lists(const struct plan *plan);
static bool core_route_routes_with_index(const struct plan *p, bool indexed, struct core_route_routes *out,
                                         struct slice *error);
static bool core_route_undeclared(struct model_refusal *error);
static bool core_route_field_ty(const struct plan *plan, uint32_t ty, struct slice name, uint32_t *out);
static enum stack_presentation core_route_presentation(enum route_presentation presentation);
static bool core_route_path_has_param(struct slice pattern, struct slice name);
static bool core_route_plain_chain(const struct route_table *table, struct bool_list plain, size_t i);
static int core_route_param_order(void *context, const void *a, const void *b);
static int core_route_typed_order(const void *a, const void *b);
static struct redirect_redirect_list core_route_routes_redirect_rules(struct core_route_routes *self);
static bool core_route_declared_names(void *context, struct slice_list names, struct slice *out,
                                      struct model_refusal *error);
static bool core_route_declared_queries(void *context, struct slice_list queries, struct slice *out,
                                        struct model_refusal *error);
static bool core_route_declared_policies(void *context, struct window_policy_list pol, struct slice *out,
                                         struct model_refusal *error);
static bool core_route_declared_redirects(void *context, struct redirect_redirect_list rd, struct slice *out,
                                          struct model_refusal *error);

// lib.rs:36-94
bool core_route_canonical_url(const struct plan *plan, struct slice_option raw, struct slice *out,
                              struct model_refusal *error) {
    if (!plan->router.some)
        return core_route_undeclared(error);
    uint32_t ty = plan_slot(plan, plan->router.value)->ty;
    static const struct slice SECTIONS[] = {TEXT("tabs"), TEXT("stack"), TEXT("params")};
    for (size_t i = 0; i < sizeof SECTIONS / sizeof SECTIONS[0]; i++) {
        struct slice name = SECTIONS[i];
        if (!core_route_field_ty(plan, ty, name, &ty))
            return core_route_undeclared(error);
        if (!slice_equal(name, TEXT("params"))) {
            if (!plan_type(plan, ty)->elem.some)
                return core_route_undeclared(error);
            ty = plan_type(plan, ty)->elem.value;
        }
    }
    struct slice_list params = {};
    struct fields_range fields = plan_type(plan, ty)->fields;
    for (uint32_t id = fields.start; id < fields.start + fields.len; id++)
        PUSH(&params, plan_str(plan, plan_field(plan, id)->name));
    struct slice_list queries = {};
    EACH (q, plan->query_params)
        PUSH(&queries, plan_str(plan, q->name));
    struct declared_declared_list rows = {};
    EACH (r, plan->routes) {
        struct size_option parent = {};
        if (r->parent.some)
            parent = (struct size_option){true, r->parent.value};
        struct slice_list_option pages = plan_route_static_pages(plan, r);
        PUSH(&rows, (struct declared_declared){
                        .name = plan_str(plan, r->name),
                        .pattern = plan_str(plan, r->pattern),
                        .parent = parent,
                        .tab = r->tab,
                        .notfound = r->notfound,
                        .pages = pages.some ? (struct static_pages_option){true, static_pages_new(pages.value)}
                                            : (struct static_pages_option){},
                    });
    }
    struct slice_list_list enums = core_route_enum_lists(plan);
    struct declared_param_list typed = core_route_typed_params(plan, enums);
    struct redirect_redirect_list redirects = {};
    EACH (r, plan->redirects) {
        if (r->to_route >= plan->routes.count)
            continue;
        PUSH(&redirects, (struct redirect_redirect){
                             .from_pattern = plan_str(plan, r->from_pattern),
                             .to_route = plan_str(plan, plan->routes.at[r->to_route].name),
                             .param_map = core_route_parse_param_map(plan_str(plan, r->param_map)),
                             .status = (uint16_t)r->status,
                         });
    }
    return declared_canonical_resolved(rows, params, queries, typed, redirects, true, raw, out, error);
}

// lib.rs:96-108
struct model_kind core_route_param_kind(enum route_param_kind kind, struct slice_list variants) {
    switch (kind) {
    case ROUTE_PARAM_KIND_TEXT:
        return (struct model_kind){MODEL_KIND_TEXT};
    case ROUTE_PARAM_KIND_SAFE_UINT:
        return (struct model_kind){MODEL_KIND_SAFE_UINT};
    case ROUTE_PARAM_KIND_SAFE_INT:
        return (struct model_kind){MODEL_KIND_SAFE_INT};
    case ROUTE_PARAM_KIND_BOOL:
        return (struct model_kind){MODEL_KIND_BOOL};
    case ROUTE_PARAM_KIND_ENUM:
        return (struct model_kind){.kind = MODEL_KIND_ENUM, .enum_ = variants};
    }
    UNREACHABLE("route parameter kind");
}

// lib.rs:110-114
static struct slice_slice_pair_list core_route_parse_param_map(struct slice raw) {
    struct slice_slice_pair_list pairs = {};
    struct slice_list parts = slice_split(raw, TEXT(","));
    EACH (part, parts) {
        struct slice key, value;
        if (part->length && slice_split_once(*part, TEXT("="), &key, &value))
            PUSH(&pairs, (struct slice_slice_pair){key, value});
    }
    return pairs;
}

// lib.rs:116-124
static struct slice_list_list core_route_enum_lists(const struct plan *plan) {
    struct slice_list_list lists = {};
    EACH (p, plan->route_params) {
        struct slice raw = plan_str(plan, p->enum_values);
        struct slice_list values = {};
        if (raw.length)
            values = slice_split(raw, TEXT(","));
        PUSH(&lists, values);
    }
    return lists;
}

// lib.rs:126-141
struct declared_param_list core_route_typed_params(const struct plan *plan, struct slice_list_list enums) {
    struct declared_param_list out = {};
    for (uint32_t i = 0; i < plan->route_params.count && i < enums.count; i++) {
        const struct route_params_row *p = &plan->route_params.at[i];
        struct slice def = plan_str(plan, p->default_value);
        PUSH(&out,
             (struct declared_param){
                 .route_index = p->route,
                 .name = plan_str(plan, p->name),
                 .kind = core_route_param_kind(p->kind, enums.at[i]),
                 .required = p->required,
                 .identity = p->identity,
                 .default_value = def.length ? (struct slice_option){true, def} : (struct slice_option){},
             });
    }
    return out;
}

// lib.rs:146-169
bool core_route_check_open_patterns(const struct plan *plan, bool *out, struct model_refusal *error) {
    struct slice_list_list enums = core_route_enum_lists(plan);
    struct location_model_param_list *params = allocate(plan->routes.count * sizeof *params);
    struct declared_param_list typed = core_route_typed_params(plan, enums);
    for (uint32_t i = 0; i < typed.count; i++) {
        const struct declared_param *p = &typed.at[i];
        if (p->route_index >= plan->routes.count)
            return core_route_undeclared(error);
        PUSH(&params[p->route_index], (struct location_model_param){p->name, p->kind, p->required});
    }
    struct path_pattern_list patterns = {};
    for (uint32_t i = 0; i < plan->routes.count; i++) {
        const struct routes_row *r = &plan->routes.at[i];
        if (r->notfound || slice_equal(plan_str(plan, r->pages), STATIC_PAGES))
            continue;
        PUSH(&patterns,
             (struct path_pattern){plan_str(plan, r->name), plan_str(plan, r->pattern), params[i]});
    }
    return model_check_path_patterns(patterns, out, error);
}

// lib.rs:171-185
bool core_route_with_buf_slice_32_slice_model_refusal_result(
    struct slice_list iter, struct slice fill,
    bool (*f)(void *context, struct slice_list, struct slice *out, struct model_refusal *error),
    void *context, struct slice *out, struct model_refusal *error) {
    uint32_t n = iter.count;
    if (n > 32)
        return f(context, iter, out, error);
    struct slice a[32];
    for (uint32_t i = 0; i < 32; i++)
        a[i] = fill;
    for (uint32_t i = 0; i < n; i++)
        a[i] = iter.at[i];
    return f(context, (struct slice_list){.at = a, .count = n}, out, error);
}

// lib.rs:171-185
bool core_route_with_buf_window_policy_16_slice_model_refusal_result(
    struct window_policy_list iter, enum window_policy fill,
    bool (*f)(void *context, struct window_policy_list, struct slice *out, struct model_refusal *error),
    void *context, struct slice *out, struct model_refusal *error) {
    uint32_t n = iter.count;
    if (n > 16)
        return f(context, iter, out, error);
    enum window_policy a[16];
    for (uint32_t i = 0; i < 16; i++)
        a[i] = fill;
    for (uint32_t i = 0; i < n; i++)
        a[i] = iter.at[i];
    return f(context, (struct window_policy_list){.at = a, .count = n}, out, error);
}

// lib.rs:261-263
bool core_route_same(const struct plan_value *a, const struct plan_value *b) {
    return a->kind == PLAN_VALUE_RECORD && b->kind == PLAN_VALUE_RECORD && a->record.at
           && a->record.at == b->record.at && a->record.count == b->record.count;
}

// lib.rs:264-279
struct route_table core_route_route_table(const struct plan *p) {
    struct route_table table = {};
    EACH (r, p->routes) {
        PUSH(&table.routes, (struct route_route){
                                .name = plan_str(p, r->name),
                                .pattern = plan_str(p, r->pattern),
                                .parent = r->parent.some ? (struct size_option){true, r->parent.value}
                                                         : (struct size_option){},
                                .tab = r->tab,
                                .notfound = r->notfound,
                                .allowed_values = plan_route_static_pages(p, r),
                            });
    }
    return table;
}

// lib.rs:283-285
const struct route_tables *core_route_routes_deref(struct core_route_routes *self) {
    return self->tables;
}

// lib.rs:289-291
bool core_route_routes_new(const struct plan *p, struct core_route_routes *out, struct slice *error) {
    return core_route_routes_with_index(p, p->routes.count > 4, out, error);
}

// lib.rs:294-303
struct core_route_routes core_route_routes_sharing(struct route_tables *tables) {
    return (struct core_route_routes){.tables = tables, .location_valid = false};
}

// lib.rs:309-426
static bool core_route_routes_with_index(const struct plan *p, bool indexed, struct core_route_routes *out,
                                         struct slice *error) {
    struct checked_table table = {};
    struct check_error check = {};
    if (!checked_table_new(core_route_route_table(p), indexed, &table, &check)) {
        *error = check.message;
        return false;
    }
    struct slice_list names = route_table_param_names(&table.table);
    struct size_list param_order = {};
    for (size_t i = 0; i < names.count; i++)
        PUSH(&param_order, i);
    SORT_WITH(&param_order, core_route_param_order, &names);
    struct slice_list queries = {};
    EACH (q, p->query_params)
        PUSH(&queries, plan_str(p, q->name));

    // A plain spelling already matches the location codec. Every ancestor
    // must also accept the path without typing it or requiring a query.
    struct bool_list node_plain = {};
    EACH (r, table.table.routes)
        PUSH(&node_plain, !r->notfound && !r->allowed_values.some);
    struct stored_typed_param_list typed_params = {};
    struct slice_list identity_queries = {};
    EACH (rp, p->route_params) {
        struct slice raw_enum = plan_str(p, rp->enum_values);
        struct slice raw_default = plan_str(p, rp->default_value);
        struct slice name = plan_str(p, rp->name);
        size_t ri = rp->route;
        if (ri < table.table.routes.count) {
            bool in_path = core_route_path_has_param(table.table.routes.at[ri].pattern, name);
            if ((in_path && rp->kind != ROUTE_PARAM_KIND_TEXT) || (!in_path && rp->required))
                node_plain.at[ri] = false;
        }
        if (rp->is_query && rp->identity && !slice_list_has(identity_queries, name))
            PUSH(&identity_queries, name);
        struct slice_list enum_values = {};
        if (raw_enum.length)
            enum_values = slice_split(raw_enum, TEXT(","));
        PUSH(&typed_params, (struct stored_typed_param){
                                .route_index = ri,
                                .name = name,
                                .kind = rp->kind,
                                .enum_values = enum_values,
                                .required = rp->required,
                                .identity = rp->identity,
                                .default_value = raw_default.length ? (struct slice_option){true, raw_default}
                                                                    : (struct slice_option){},
                            });
    }
    SORT(&typed_params, core_route_typed_order);

    struct stack_presentation_list presentations = {};
    struct slice_list detents = {};
    EACH (r, p->routes) {
        PUSH(&presentations, core_route_presentation(r->presentation));
        PUSH(&detents, plan_str(p, r->detents));
    }
    struct split_spec_list splits = {};
    EACH (s, p->route_splits)
        PUSH(&splits, (struct split_spec){
                          .route = s->route,
                          .width = s->width,
                          .min_width = s->min_width,
                          .min_pane = s->min_pane,
                          .max_pane = s->max_pane,
                      });
    struct window_policy_list window_policies = {};
    for (uint32_t i = 0; i < p->routes.count; i++)
        PUSH(&window_policies, WINDOW_POLICY_CURRENT);
    EACH (w, p->route_windows) {
        if (w->route < window_policies.count)
            window_policies.at[w->route] = window_policy_from_u32(w->policy);
    }
    struct stored_redirect_list redirects = {};
    EACH (rd, p->redirects) {
        if (rd->to_route >= p->routes.count)
            continue;
        PUSH(&redirects, (struct stored_redirect){
                             .from_pattern = plan_str(p, rd->from_pattern),
                             .to_route = plan_str(p, p->routes.at[rd->to_route].name),
                             .param_map = core_route_parse_param_map(plan_str(p, rd->param_map)),
                             .status = (uint16_t)rd->status,
                         });
    }
    struct bool_list plain_routes = {};
    for (size_t i = 0; i < table.table.routes.count; i++)
        PUSH(&plain_routes, core_route_plain_chain(&table.table, node_plain, i));

    struct route_tables value = {
        .table = table,
        .names = names,
        .param_order = param_order,
        .queries = queries,
        .typed_params = typed_params,
        .presentations = presentations,
        .splits = splits,
        .window_policies = window_policies,
        .detents = detents,
        .identity_queries = identity_queries,
        .redirects = redirects,
        .plain_routes = plain_routes,
    };
    struct core_route_routes routes = core_route_routes_sharing(BOX(value));
    if (!core_route_routes_check_shape(&routes, p, error))
        return false;
    *out = routes;
    return true;
}

// lib.rs:429-431
struct stack_presentation_list core_route_routes_presentations(struct core_route_routes *self) {
    return self->tables->presentations;
}

// lib.rs:434-436
struct split_spec_list core_route_routes_splits(struct core_route_routes *self) {
    return self->chosen.some ? self->chosen.value : self->tables->splits;
}

// lib.rs:450-454
struct stored_typed_param_list core_route_routes_typed_for(struct core_route_routes *self, size_t r) {
    struct stored_typed_param_list all = self->tables->typed_params;
    uint32_t lo = 0;
    while (lo < all.count && all.at[lo].route_index < r)
        lo++;
    uint32_t hi = 0;
    while (lo + hi < all.count && all.at[lo + hi].route_index == r)
        hi++;
    return SUBLIST(all, lo, lo + hi);
}

// lib.rs:456-462
struct size_option core_route_routes_fast_plain(struct core_route_routes *self, struct slice raw) {
    if (!self->location_valid || !core_route_is_fast_path(raw))
        return (struct size_option){};
    struct size_option idx = checked_table_matches_pattern_index(&self->tables->table, raw);
    if (!idx.some || idx.value >= self->tables->plain_routes.count
        || !self->tables->plain_routes.at[idx.value])
        return (struct size_option){};
    return idx;
}

// lib.rs:464-489
bool core_route_routes_with_redirects_slice_model_refusal_result(
    struct core_route_routes *self,
    bool (*f)(void *context, struct redirect_redirect_list, struct slice *out, struct model_refusal *error),
    void *context, struct slice *out, struct model_refusal *error) {
    return f(context, core_route_routes_redirect_rules(self), out, error);
}

// lib.rs:464-489
bool core_route_routes_with_redirects_slice_u16_option_pair_model_refusal_result(
    struct core_route_routes *self,
    bool (*f)(void *context, struct redirect_redirect_list, struct slice_u16_option_pair *out,
              struct model_refusal *error),
    void *context, struct slice_u16_option_pair *out, struct model_refusal *error) {
    return f(context, core_route_routes_redirect_rules(self), out, error);
}

// lib.rs:491-552
typedef struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        declared_args;

// The state the steps of `with_declared` share: the rows and typed parameters, the buffered
// names and queries, and the closure that receives the declared arguments.
struct declared_scope {
    struct core_route_routes *self;
    struct declared_declared_list rows;
    struct declared_param_list typed;
    struct slice_list queries_view;
    bool subset;
    struct window_policy_list pols;
    struct slice_list names;
    struct slice_list queries;
    bool (*f)(void *context, declared_args args, struct slice *out, struct model_refusal *error);
    void *context;
};

bool core_route_routes_with_declared(
    struct core_route_routes *self, struct size_list_option subset, bool with_queries,
    bool (*f)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice *out, struct model_refusal *error),
    void *context, struct slice *out, struct model_refusal *error) {
    struct size_list indices = {};
    if (subset.some) {
        indices = subset.value;
    } else {
        for (size_t i = 0; i < self->tables->table.table.routes.count; i++)
            PUSH(&indices, i);
    }
    struct slice_list enums = {};
    for (uint32_t i = 0; i < indices.count; i++) {
        struct stored_typed_param_list here = core_route_routes_typed_for(self, indices.at[i]);
        EACH (tp, here)
            EXTEND(&enums, tp->enum_values);
    }
    struct declared_param_list typed = {};
    size_t cur = 0;
    for (uint32_t pos = 0; pos < indices.count; pos++) {
        struct stored_typed_param_list here = core_route_routes_typed_for(self, indices.at[pos]);
        EACH (tp, here) {
            size_t end = cur + tp->enum_values.count;
            PUSH(&typed, (struct declared_param){
                             .route_index = pos,
                             .name = tp->name,
                             .kind = core_route_param_kind(tp->kind, SUBLIST(enums, cur, end)),
                             .required = tp->required,
                             .identity = tp->identity,
                             .default_value = tp->default_value,
                         });
            cur = end;
        }
    }
    struct declared_declared_list rows = {};
    for (uint32_t i = 0; i < indices.count; i++) {
        const struct route_route *r = &self->tables->table.table.routes.at[indices.at[i]];
        struct size_option parent = {};
        if (r->parent.some) {
            if (!subset.some) {
                parent = (struct size_option){true, r->parent.value};
            } else {
                for (uint32_t k = 0; k < subset.value.count; k++) {
                    if (subset.value.at[k] == r->parent.value) {
                        parent = (struct size_option){true, k};
                        break;
                    }
                }
            }
        }
        PUSH(&rows, (struct declared_declared){
                        .name = r->name,
                        .pattern = r->pattern,
                        .parent = parent,
                        .tab = r->tab,
                        .notfound = r->notfound,
                        .pages = r->allowed_values.some
                                     ? (struct static_pages_option){true, static_pages_new(COPY(r->allowed_values.value))}
                                     : (struct static_pages_option){},
                    });
    }
    size_t q_len = with_queries ? self->tables->queries.count : 0;
    struct window_policy_list pols = {};
    if (subset.some) {
        for (uint32_t i = 0; i < subset.value.count; i++) {
            size_t route = subset.value.at[i];
            PUSH(&pols, route < self->tables->window_policies.count ? self->tables->window_policies.at[route]
                                                                    : WINDOW_POLICY_CURRENT);
        }
    }
    struct declared_scope scope = {
        .self = self,
        .rows = rows,
        .typed = typed,
        .queries_view = SUBLIST(self->tables->queries, 0, q_len),
        .subset = subset.some,
        .pols = pols,
        .f = f,
        .context = context,
    };
    return core_route_with_buf_slice_32_slice_model_refusal_result(
        self->tables->names, TEXT(""), core_route_declared_names, &scope, out, error);
}

// Undeclared plan: the refusal of `declared_undeclared`.
static bool core_route_undeclared(struct model_refusal *error) {
    *error = declared_undeclared();
    return false;
}

// The type of the field `name` of the record type `ty`.
static bool core_route_field_ty(const struct plan *plan, uint32_t ty, struct slice name, uint32_t *out) {
    struct fields_range fields = plan_type(plan, ty)->fields;
    for (uint32_t id = fields.start; id < fields.start + fields.len; id++) {
        const struct fields_row *field = plan_field(plan, id);
        if (slice_equal(plan_str(plan, field->name), name)) {
            *out = field->ty;
            return true;
        }
    }
    return false;
}

static enum stack_presentation core_route_presentation(enum route_presentation presentation) {
    switch (presentation) {
    case ROUTE_PRESENTATION_PUSH:
        return STACK_PRESENTATION_PUSH;
    case ROUTE_PRESENTATION_SHEET:
        return STACK_PRESENTATION_SHEET;
    case ROUTE_PRESENTATION_FULL_SCREEN:
        return STACK_PRESENTATION_FULL_SCREEN;
    case ROUTE_PRESENTATION_MODAL_ON_COMPACT:
        return STACK_PRESENTATION_MODAL_ON_COMPACT;
    }
    UNREACHABLE("route presentation");
}

// Whether a route pattern has the segment `:name`.
static bool core_route_path_has_param(struct slice pattern, struct slice name) {
    struct slice_list segments = slice_split(pattern, TEXT("/"));
    EACH (s, segments) {
        struct slice rest;
        if (slice_strip_prefix(*s, TEXT(":"), &rest) && slice_equal(rest, name))
            return true;
    }
    return false;
}

// Whether route `i` and its ancestors are all plain, at most sixteen of them, and the chain ends there.
static bool core_route_plain_chain(const struct route_table *table, struct bool_list plain, size_t i) {
    struct size_option node = {true, i};
    for (uint32_t taken = 0; taken < 16 && node.some; taken++) {
        if (!plain.at[node.value])
            return false;
        node = table->routes.at[node.value].parent;
    }
    return !node.some;
}

static int core_route_param_order(void *context, const void *a, const void *b) {
    const struct slice_list *names = context;
    return slice_compare(names->at[*(const size_t *)a], names->at[*(const size_t *)b]);
}

static int core_route_typed_order(const void *a, const void *b) {
    size_t x = ((const struct stored_typed_param *)a)->route_index;
    size_t y = ((const struct stored_typed_param *)b)->route_index;
    return (x > y) - (x < y);
}

// The redirect rules of the table. Each rule's param map is a slice of one list of all the pairs, so
// the pairs are gathered before any slice is taken.
static struct redirect_redirect_list core_route_routes_redirect_rules(struct core_route_routes *self) {
    struct slice_slice_pair_list pairs = {};
    EACH (r, self->tables->redirects)
        EXTEND(&pairs, r->param_map);
    struct redirect_redirect_list rules = {};
    uint32_t start = 0;
    EACH (r, self->tables->redirects) {
        uint32_t end = start + r->param_map.count;
        PUSH(&rules, (struct redirect_redirect){
                         .from_pattern = r->from_pattern,
                         .to_route = r->to_route,
                         .param_map = SUBLIST(pairs, start, end),
                         .status = r->status,
                     });
        start = end;
    }
    return rules;
}

static bool core_route_declared_names(void *context, struct slice_list names, struct slice *out,
                                      struct model_refusal *error) {
    struct declared_scope *s = context;
    s->names = names;
    return core_route_with_buf_slice_32_slice_model_refusal_result(
        s->queries_view, TEXT(""), core_route_declared_queries, s, out, error);
}

static bool core_route_declared_queries(void *context, struct slice_list queries, struct slice *out,
                                        struct model_refusal *error) {
    struct declared_scope *s = context;
    s->queries = queries;
    if (s->subset)
        return core_route_with_buf_window_policy_16_slice_model_refusal_result(
            s->pols, WINDOW_POLICY_CURRENT, core_route_declared_policies, s, out, error);
    return core_route_routes_with_redirects_slice_model_refusal_result(s->self, core_route_declared_redirects,
                                                                       s, out, error);
}

static bool core_route_declared_policies(void *context, struct window_policy_list pol, struct slice *out,
                                         struct model_refusal *error) {
    struct declared_scope *s = context;
    declared_args args = {s->rows, s->names, s->queries, s->typed, {}, pol};
    return s->f(s->context, args, out, error);
}

static bool core_route_declared_redirects(void *context, struct redirect_redirect_list rd, struct slice *out,
                                          struct model_refusal *error) {
    struct declared_scope *s = context;
    declared_args args = {s->rows, s->names, s->queries, s->typed, rd, s->self->tables->window_policies};
    return s->f(s->context, args, out, error);
}
