// engine/core-route/src/lib.rs
#include "core-route.h"

bool core_route_routes_eval_url_slice_option(
    struct core_route_routes *self, struct slice raw,
    bool (*eval)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice, struct slice_option *out, struct model_refusal *error),
    void *context, struct slice_option *out, struct slice *error);

// lib.rs:171-185
bool core_route_with_buf_slice_32_slice_option_model_refusal_result(
    struct slice_list iter, struct slice fill,
    bool (*f)(void *context, struct slice_list, struct slice_option *out, struct model_refusal *error),
    void *context, struct slice_option *out, struct model_refusal *error) {
    if (iter.count > 32)
        return f(context, iter, out, error);
    struct slice a[32];
    for (uint32_t i = 0; i < 32; i++)
        a[i] = fill;
    for (uint32_t i = 0; i < iter.count; i++)
        a[i] = iter.at[i];
    return f(context, (struct slice_list){a, iter.count, iter.count}, out, error);
}

// lib.rs:171-185
bool core_route_with_buf_window_policy_16_slice_option_model_refusal_result(
    struct window_policy_list iter, enum window_policy fill,
    bool (*f)(void *context, struct window_policy_list, struct slice_option *out,
              struct model_refusal *error),
    void *context, struct slice_option *out, struct model_refusal *error) {
    if (iter.count > 16)
        return f(context, iter, out, error);
    enum window_policy a[16];
    for (uint32_t i = 0; i < 16; i++)
        a[i] = fill;
    for (uint32_t i = 0; i < iter.count; i++)
        a[i] = iter.at[i];
    return f(context, (struct window_policy_list){a, iter.count, iter.count}, out, error);
}

// lib.rs:438-443
void core_route_routes_choose_width(struct core_route_routes *self, size_t index, uint32_t width) {
    if (!self->chosen.some)
        self->chosen = (struct split_spec_list_option){true, split_spec_list_clone(self->tables->splits)};
    if (index >= self->chosen.value.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->chosen.value.count,
                     index));
    self->chosen.value.at[index].width = width;
}

// lib.rs:464-489
bool core_route_routes_with_redirects_slice_option_model_refusal_result(
    struct core_route_routes *self,
    bool (*f)(void *context, struct redirect_redirect_list, struct slice_option *out,
              struct model_refusal *error),
    void *context, struct slice_option *out, struct model_refusal *error) {
    if (!self->tables->redirects.count)
        return f(context, (struct redirect_redirect_list){}, out, error);
    struct slice_slice_pair_list pairs = {};
    EACH (r, self->tables->redirects)
        EXTEND(&pairs, r->param_map);
    struct redirect_redirect_list rules = {};
    uint32_t cur = 0;
    EACH (r, self->tables->redirects) {
        uint32_t start = cur;
        cur += r->param_map.count;
        PUSH(&rules, ((struct redirect_redirect){r->from_pattern, r->to_route, SUBLIST(pairs, start, cur),
                                                 r->status}));
    }
    return f(context, rules, out, error);
}

typedef struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        declared_args;

// The slice form of `with_declared` returns its result as text, so this carries the option through it.
struct declared_option_call {
    bool (*f)(void *context, declared_args args, struct slice_option *out, struct model_refusal *error);
    void *context;
    struct slice_option value;
};

static bool declared_option_run(void *context, declared_args args, struct slice *out,
                                struct model_refusal *error) {
    struct declared_option_call *call = context;
    (void)out;
    return call->f(call->context, args, &call->value, error);
}

// lib.rs:491-552
bool core_route_routes_with_declared_slice_option_model_refusal_result(
    struct core_route_routes *self, struct size_list_option subset, bool with_queries,
    bool (*f)(void *context, declared_args args, struct slice_option *out, struct model_refusal *error),
    void *context, struct slice_option *out, struct model_refusal *error) {
    struct declared_option_call call = {f, context, {}};
    struct slice ignored = {};
    if (!core_route_routes_with_declared(self, subset, with_queries, declared_option_run, &call, &ignored,
                                         error))
        return false;
    *out = call.value;
    return true;
}

// The eval callback of `eval_url` with the url of the lookup it runs for.
struct core_route_option_eval_call {
    bool (*eval)(void *context, declared_args args, struct slice url, struct slice_option *out,
                 struct model_refusal *error);
    void *context;
    struct slice url;
};

static bool core_route_option_eval_run(void *context, declared_args args, struct slice_option *out,
                                       struct model_refusal *error) {
    struct core_route_option_eval_call *call = context;
    return call->eval(call->context, args, call->url, out, error);
}

// lib.rs:614-634
bool core_route_routes_eval_url_slice_option(
    struct core_route_routes *self, struct slice raw,
    bool (*eval)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice, struct slice_option *out, struct model_refusal *error),
    void *context, struct slice_option *out, struct slice *error) {
    if (self->location_valid) {
        struct slice_size_x16_size_triple_option chain = core_route_routes_fast_chain(self, raw);
        if (chain.some) {
            struct slice url = chain.value.first;
            struct size_list subset = {chain.value.second.at, (uint32_t)chain.value.third,
                                       (uint32_t)chain.value.third};
            struct core_route_option_eval_call call = {eval, context, url};
            struct slice_option value = {};
            struct model_refusal ignored = {};
            if (core_route_routes_with_declared_slice_option_model_refusal_result(
                    self, (struct size_list_option){true, subset}, slice_contains(url, TEXT("?")),
                    core_route_option_eval_run, &call, &value, &ignored)) {
                *out = value;
                return true;
            }
        }
    }
    // The first successful full lookup also validates the declarations. A
    // refused URL alone tells us nothing about the rest of the table.
    struct core_route_option_eval_call call = {eval, context, raw};
    struct slice_option value = {};
    struct model_refusal refusal = {};
    if (!core_route_routes_with_declared_slice_option_model_refusal_result(
            self, (struct size_list_option){}, true, core_route_option_eval_run, &call, &value, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    self->location_valid = true;
    *out = value;
    return true;
}

// The reuse override and the webpage origin that the canonical key of a slow lookup reads.
struct entity_key_call {
    struct bool_option reuse_override;
    struct slice_option webpage_origin;
};

// lib.rs:680-687
static bool entity_key_canonical(
    void *context,
    struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        args,
    struct slice url, struct slice_option *out, struct model_refusal *error) {
    const struct entity_key_call *call = context;
    if (call->reuse_override.some && call->reuse_override.value)
        return entity_canonical_entity_key_for_policy(args.first, args.second, args.third, args.fourth,
                                                      args.fifth, WINDOW_POLICY_REUSE, call->webpage_origin,
                                                      url, out, error);
    return entity_canonical_entity_key(args.first, args.second, args.third, args.fourth, args.fifth,
                                       args.sixth, call->webpage_origin, url, out, error);
}

// lib.rs:654-688
bool core_route_routes_entity_key(struct core_route_routes *self, struct slice raw,
                                  struct bool_option reuse_override, struct slice_option webpage_origin,
                                  struct slice_option *out, struct slice *error) {
    if (reuse_override.some && !reuse_override.value) {
        *out = (struct slice_option){};
        return true;
    }
    struct size_option idx = core_route_routes_fast_plain(self, raw);
    if (idx.some) {
        enum window_policy policy = WINDOW_POLICY_CURRENT;
        if (reuse_override.some && reuse_override.value)
            policy = WINDOW_POLICY_REUSE;
        else if (idx.value < self->tables->window_policies.count)
            policy = self->tables->window_policies.at[idx.value];
        struct slice name = self->tables->table.table.routes.at[idx.value].name;
        struct slice_option origin = {};
        if (webpage_origin.some) {
            struct slice trimmed = slice_trim(webpage_origin.value);
            if (trimmed.length)
                origin = (struct slice_option){true, trimmed};
        }
        if (policy == WINDOW_POLICY_CURRENT || policy == WINDOW_POLICY_NEW)
            *out = (struct slice_option){};
        else if (policy == WINDOW_POLICY_SINGLE)
            *out = (struct slice_option){true, format("exact:route:{}", name)};
        else if (origin.some)
            *out =
                (struct slice_option){true, format("{}{}", slice_trim_end_of(origin.value, TEXT("/")), raw)};
        else
            *out = (struct slice_option){true, format("exact:entity:{}:{}", name, raw)};
        return true;
    }
    struct entity_key_call call = {reuse_override, webpage_origin};
    return core_route_routes_eval_url_slice_option(self, raw, entity_key_canonical, &call, out, error);
}

// lib.rs:760-762
bool core_route_routes_from_launch_rooted(const struct plan *p, struct slice location,
                                          struct core_route_routes_plan_value_pair *out,
                                          struct slice *error) {
    return core_route_routes_boot(p, location, true, out, error);
}

// lib.rs:777-779
struct slice_option core_route_routes_launch_refusal(struct core_route_routes *self) {
    return self->refused;
}

// lib.rs:862-878
struct core_route_selected_option core_route_routes_selected(struct core_route_routes *self,
                                                             const struct plan_value *value,
                                                             void (*read)(void *context), void *context) {
    struct slice_plan_value_list_plan_value_ref_triple_option router = core_route_router_fields(value);
    if (!router.some)
        return (struct core_route_selected_option){};
    struct slice tab = router.value.first;
    bool declared = false;
    EACH (route, self->tables->table.table.routes) {
        read(context);
        if (route->tab && slice_equal(route->name, tab)) {
            declared = true;
            break;
        }
    }
    if (!declared)
        return (struct core_route_selected_option){};
    size_t before = 0;
    EACH (held, router.value.second) {
        struct slice_plan_value_list_pair_option fields = core_route_tab_fields(held);
        if (!fields.some)
            return (struct core_route_selected_option){};
        if (slice_equal(fields.value.first, tab))
            return (struct core_route_selected_option){true, {before, fields.value.second}};
        before += fields.value.second.count;
    }
    return (struct core_route_selected_option){};
}

static void core_route_routes_tab_return_no_read(void *context) {
    (void)context;
}

// lib.rs:880-890
struct u64_slice_pair_option core_route_routes_tab_return(struct core_route_routes *self,
                                                          const struct plan_value *value) {
    if (self->rooted)
        return (struct u64_slice_pair_option){};
    const struct route_route *first = nullptr;
    EACH (route, self->tables->table.table.routes) {
        if (route->tab) {
            first = route;
            break;
        }
    }
    if (!first)
        return (struct u64_slice_pair_option){};
    struct core_route_selected_option selected =
        core_route_routes_selected(self, value, core_route_routes_tab_return_no_read, nullptr);
    if (!selected.some || selected.value.stack.count != 1)
        return (struct u64_slice_pair_option){};
    struct plan_value_list_option only = core_route_fields(&selected.value.stack.at[0]);
    if (!only.some || only.value.count < 4)
        return (struct u64_slice_pair_option){};
    struct u64_option id = core_route_integer(&only.value.at[0]);
    struct slice_option name = plan_value_as_str(&only.value.at[1]);
    struct slice_option tab = plan_value_as_str(&only.value.at[3]);
    if (!id.some || !name.some || !tab.some || !slice_equal(name.value, tab.value)
        || slice_equal(tab.value, first->name))
        return (struct u64_slice_pair_option){};
    return (struct u64_slice_pair_option){true, {id.value, first->name}};
}

// lib.rs:922-945
struct u64_list core_route_routes_shown_visits(struct core_route_routes *self, const struct plan_value *value,
                                               struct stack_presentation_option (*requested)(void *context,
                                                                                             uint64_t),
                                               void *context) {
    struct u64_list shown = {};
    bool is_open = true;
    struct plan_value_list_option stack = core_route_routes_current_stack(value);
    if (!stack.some)
        return shown;
    EACH_BACK (entry, stack.value) {
        struct u64_option visit = core_route_visit_id(entry);
        if (is_open && visit.some)
            PUSH(&shown, visit.value);
        struct slice_option name = {};
        struct plan_value_list_option fields = core_route_fields(entry);
        if (fields.some && fields.value.count > 1)
            name = plan_value_as_str(&fields.value.at[1]);
        bool found = false;
        uint32_t route = 0;
        if (name.some) {
            for (uint32_t r = 0; r < self->tables->table.table.routes.count; r++) {
                if (slice_equal(self->tables->table.table.routes.at[r].name, name.value)) {
                    route = r;
                    found = true;
                    break;
                }
            }
        }
        struct stack_presentation_option presentation = {};
        if (visit.some)
            presentation = requested(context, visit.value);
        if (!presentation.some && found)
            presentation = (struct stack_presentation_option){true, self->tables->presentations.at[route]};
        is_open = presentation.some && presentation.value != STACK_PRESENTATION_PUSH;
    }
    return shown;
}

// lib.rs:973-993
struct slice_option_option core_route_routes_spelled(
    struct core_route_routes *self, const struct plan_value *value,
    struct slice_option (*spell)(void *context, const struct router *), void *context) {
    if (self->last.some && core_route_same(&self->last.value.value, value)) {
        struct core_route_read *prior = &self->last.value;
        if (prior->spelling.some)
            return prior->spelling;
        if (!prior->router)
            return (struct slice_option_option){};
    }
    struct router *router = core_route_routes_router_rc(self, value);
    if (!router)
        return (struct slice_option_option){};
    struct slice_option spelling = spell(context, router);
    if (self->last.some && core_route_same(&self->last.value.value, value))
        self->last.value.spelling = (struct slice_option_option){true, spelling};
    return (struct slice_option_option){true, spelling};
}
