// engine/core-route/src/lib.rs
#include "core-route.h"

static bool core_route_with_buf_slice_32_window_policy_slice_option_pair_model_refusal_result(
    struct slice_list iter, struct slice fill,
    bool (*f)(void *context, struct slice_list, struct window_policy_slice_option_pair *out,
              struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error);
static bool core_route_with_buf_window_policy_16_window_policy_slice_option_pair_model_refusal_result(
    struct window_policy_list iter, enum window_policy fill,
    bool (*f)(void *context, struct window_policy_list, struct window_policy_slice_option_pair *out,
              struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error);

typedef struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        declared_args;

// The arguments of one evaluation, which `eval_url` hands to the declared lookup.
struct core_route_window_eval_call {
    bool (*eval)(void *context, declared_args args, struct slice url,
                 struct window_policy_slice_option_pair *out, struct model_refusal *error);
    void *context;
    struct slice url;
};

// The state the steps of `with_declared` share: the rows and typed parameters, the buffered names and
// queries, and the closure that receives the declared arguments.
struct core_route_window_scope {
    struct core_route_routes *self;
    struct declared_declared_list rows;
    struct declared_param_list typed;
    struct slice_list queries_view;
    bool subset;
    struct window_policy_list pols;
    struct slice_list names;
    struct slice_list queries;
    bool (*f)(void *context, declared_args args, struct window_policy_slice_option_pair *out,
              struct model_refusal *error);
    void *context;
};

// lib.rs:171-185
static bool core_route_with_buf_slice_32_window_policy_slice_option_pair_model_refusal_result(
    struct slice_list iter, struct slice fill,
    bool (*f)(void *context, struct slice_list, struct window_policy_slice_option_pair *out,
              struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error) {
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
static bool core_route_with_buf_window_policy_16_window_policy_slice_option_pair_model_refusal_result(
    struct window_policy_list iter, enum window_policy fill,
    bool (*f)(void *context, struct window_policy_list, struct window_policy_slice_option_pair *out,
              struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error) {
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

// lib.rs:464-489
bool core_route_routes_with_redirects_window_policy_slice_option_pair_model_refusal_result(
    struct core_route_routes *self,
    bool (*f)(void *context, struct redirect_redirect_list, struct window_policy_slice_option_pair *out,
              struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error) {
    if (self->tables->redirects.count == 0)
        return f(context, (struct redirect_redirect_list){}, out, error);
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
    return f(context, rules, out, error);
}

// The declared arguments with the names, queries and policies of a subset of the routes.
static bool core_route_window_declared_policies(void *context, struct window_policy_list pol,
                                                struct window_policy_slice_option_pair *out,
                                                struct model_refusal *error) {
    struct core_route_window_scope *s = context;
    declared_args args = {s->rows, s->names, s->queries, s->typed, {}, pol};
    return s->f(s->context, args, out, error);
}

// The declared arguments with the redirect rules and the policies of the whole table.
static bool core_route_window_declared_redirects(void *context, struct redirect_redirect_list rd,
                                                 struct window_policy_slice_option_pair *out,
                                                 struct model_refusal *error) {
    struct core_route_window_scope *s = context;
    declared_args args = {s->rows, s->names, s->queries, s->typed, rd, s->self->tables->window_policies};
    return s->f(s->context, args, out, error);
}

static bool core_route_window_declared_queries(void *context, struct slice_list queries,
                                               struct window_policy_slice_option_pair *out,
                                               struct model_refusal *error) {
    struct core_route_window_scope *s = context;
    s->queries = queries;
    if (s->subset)
        return core_route_with_buf_window_policy_16_window_policy_slice_option_pair_model_refusal_result(
            s->pols, WINDOW_POLICY_CURRENT, core_route_window_declared_policies, s, out, error);
    return core_route_routes_with_redirects_window_policy_slice_option_pair_model_refusal_result(
        s->self, core_route_window_declared_redirects, s, out, error);
}

static bool core_route_window_declared_names(void *context, struct slice_list names,
                                             struct window_policy_slice_option_pair *out,
                                             struct model_refusal *error) {
    struct core_route_window_scope *s = context;
    s->names = names;
    return core_route_with_buf_slice_32_window_policy_slice_option_pair_model_refusal_result(
        s->queries_view, TEXT(""), core_route_window_declared_queries, s, out, error);
}

// lib.rs:491-552
bool core_route_routes_with_declared_window_policy_slice_option_pair_model_refusal_result(
    struct core_route_routes *self, struct size_list_option subset, bool with_queries,
    bool (*f)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct window_policy_slice_option_pair *out, struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct model_refusal *error) {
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
            struct model_kind kind = core_route_param_kind(tp->kind, SUBLIST(enums, cur, end));
            PUSH(&typed, (struct declared_param){
                             .route_index = pos,
                             .name = tp->name,
                             .kind = kind,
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
        PUSH(&rows,
             (struct declared_declared){
                 .name = r->name,
                 .pattern = r->pattern,
                 .parent = parent,
                 .tab = r->tab,
                 .notfound = r->notfound,
                 .pages =
                     r->allowed_values.some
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
    struct core_route_window_scope scope = {
        .self = self,
        .rows = rows,
        .typed = typed,
        .queries_view = SUBLIST(self->tables->queries, 0, q_len),
        .subset = subset.some,
        .pols = pols,
        .f = f,
        .context = context,
    };
    return core_route_with_buf_slice_32_window_policy_slice_option_pair_model_refusal_result(
        self->tables->names, TEXT(""), core_route_window_declared_names, &scope, out, error);
}

// The eval callback of `eval_url` with the url of the lookup it runs for.
static bool core_route_window_eval_run(void *context, declared_args args,
                                       struct window_policy_slice_option_pair *out,
                                       struct model_refusal *error) {
    struct core_route_window_eval_call *call = context;
    return call->eval(call->context, args, call->url, out, error);
}

// lib.rs:614-634
bool core_route_routes_eval_url_window_policy_slice_option_pair(
    struct core_route_routes *self, struct slice raw,
    bool (*eval)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice, struct window_policy_slice_option_pair *out, struct model_refusal *error),
    void *context, struct window_policy_slice_option_pair *out, struct slice *error) {
    if (self->location_valid) {
        struct slice_size_x16_size_triple_option chain = core_route_routes_fast_chain(self, raw);
        if (chain.some) {
            struct slice url = chain.value.first;
            struct size_list subset = {chain.value.second.at, (uint32_t)chain.value.third,
                                       (uint32_t)chain.value.third};
            struct core_route_window_eval_call call = {eval, context, url};
            struct window_policy_slice_option_pair value = {};
            struct model_refusal ignored = {};
            if (core_route_routes_with_declared_window_policy_slice_option_pair_model_refusal_result(
                    self, (struct size_list_option){true, subset}, slice_contains(url, TEXT("?")),
                    core_route_window_eval_run, &call, &value, &ignored)) {
                *out = value;
                return true;
            }
        }
    }
    // The first successful full lookup also validates the declarations. A
    // refused URL alone tells us nothing about the rest of the table.
    struct core_route_window_eval_call call = {eval, context, raw};
    struct window_policy_slice_option_pair value = {};
    struct model_refusal refusal = {};
    if (!core_route_routes_with_declared_window_policy_slice_option_pair_model_refusal_result(
            self, (struct size_list_option){}, true, core_route_window_eval_run, &call, &value, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    self->location_valid = true;
    *out = value;
    return true;
}

// The window target of the declared arguments, with no policy override and no webpage origin.
static bool core_route_window_target_eval(void *context, declared_args args, struct slice url,
                                          struct window_policy_slice_option_pair *out,
                                          struct model_refusal *error) {
    (void)context;
    return entity_canonical_window_target(args.first, args.second, args.third, args.fourth, args.fifth,
                                          args.sixth, (struct window_policy_option){},
                                          (struct slice_option){}, url, out, error);
}

// lib.rs:646-650
bool core_route_routes_window_target(struct core_route_routes *self, struct slice raw,
                                     struct window_policy_slice_option_pair *out, struct slice *error) {
    return core_route_routes_eval_url_window_policy_slice_option_pair(
        self, raw, core_route_window_target_eval, nullptr, out, error);
}

// lib.rs:949-952
struct u64_option core_route_routes_back_top_visit(struct core_route_routes *self,
                                                   const struct plan_value *value) {
    (void)self;
    struct plan_value_list_option stack = core_route_routes_current_stack(value);
    if (!stack.some || stack.value.count <= 1)
        return (struct u64_option){};
    return core_route_visit_id(LAST(stack.value));
}

// lib.rs:956-969
struct u64_list core_route_routes_back_popped_visits(struct core_route_routes *self,
                                                     const struct plan_value *value,
                                                     struct u64_option dismiss_root) {
    (void)self;
    struct u64_list popped = {};
    struct plan_value_list_option stack_option = core_route_routes_current_stack(value);
    if (!stack_option.some)
        return popped;
    struct plan_value_list stack = stack_option.value;
    uint32_t start = 0;
    if (dismiss_root.some) {
        bool found = false;
        uint32_t pos = 0;
        for (uint32_t i = stack.count; i > 0; i--) {
            struct u64_option id = core_route_visit_id(&stack.at[i - 1]);
            if (id.some && id.value == dismiss_root.value) {
                pos = i - 1;
                found = true;
                break;
            }
        }
        if (!found || pos == 0)
            return popped;
        start = pos;
    } else if (stack.count > 1) {
        start = stack.count - 1;
    } else {
        return popped;
    }
    for (uint32_t i = start; i < stack.count; i++) {
        struct u64_option id = core_route_visit_id(&stack.at[i]);
        if (id.some)
            PUSH(&popped, id.value);
    }
    return popped;
}
