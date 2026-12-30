// engine/core-route/src/lib.rs
#include "core-route.h"

static bool core_route_routes_rewrite_redirect(struct core_route_routes *self, struct slice raw,
                                               struct slice_u16_option_pair *out,
                                               struct model_refusal *error);
static bool core_route_routes_open_initial(struct core_route_routes *self, struct slice location, bool rooted,
                                           struct plan_value *out, struct slice *error);
static struct plan_value_list core_route_collect_items(struct plan_value_list it);

// The arguments of a redirect rewrite, which the callbacks below read.
struct core_route_rewrite_call {
    struct core_route_routes *self;
    struct slice raw;
};

// The target pattern of a redirect's route name, as `redirect_table_rewrite` asks for it.
static bool core_route_routes_rewrite_pattern(void *context, struct slice name, struct slice *out,
                                              struct model_refusal *error) {
    struct core_route_rewrite_call *call = context;
    struct size_option index = checked_table_index_named(&call->self->tables->table, name);
    if (!index.some) {
        *error = declared_undeclared();
        return false;
    }
    *out = call->self->tables->table.table.routes.at[index.value].pattern;
    return true;
}

static bool core_route_routes_rewrite_rules(void *context, struct redirect_redirect_list rules,
                                            struct slice_u16_option_pair *out, struct model_refusal *error) {
    struct core_route_rewrite_call *call = context;
    return redirect_table_rewrite(rules, call->raw, core_route_routes_rewrite_pattern, call, out, error);
}

// The route index of a location's path (up to `#` or `?`), when it is a fast path that names one.
static struct size_option core_route_routes_match_url(struct core_route_routes *self, struct slice url) {
    uint32_t end = 0;
    while (end < url.length && url.at[end] != '#' && url.at[end] != '?')
        end++;
    struct slice path = slice_to(url, end);
    if (!core_route_is_fast_path(path))
        return (struct size_option){};
    return checked_table_matches_pattern_index(&self->tables->table, path);
}

// lib.rs:572-579
static bool core_route_routes_rewrite_redirect(struct core_route_routes *self, struct slice raw,
                                               struct slice_u16_option_pair *out,
                                               struct model_refusal *error) {
    struct core_route_rewrite_call call = {self, raw};
    return core_route_routes_with_redirects_slice_u16_option_pair_model_refusal_result(
        self, core_route_routes_rewrite_rules, &call, out, error);
}

// The arguments of one evaluation, which `eval_url` hands to the declared lookup.
struct core_route_eval_call {
    bool (*eval)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice, struct slice *out, struct model_refusal *error);
    void *context;
    struct slice url;
};

static bool core_route_eval_call_run(
    void *context,
    struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        args,
    struct slice *out, struct model_refusal *error) {
    struct core_route_eval_call *call = context;
    return call->eval(call->context, args, call->url, out, error);
}

// lib.rs:581-612
struct slice_size_x16_size_triple_option core_route_routes_fast_chain(struct core_route_routes *self,
                                                                             struct slice raw) {
    if (slice_contains(raw, TEXT("_context")) || slice_contains(raw, TEXT("_outlet.")))
        return (struct slice_size_x16_size_triple_option){};
    bool no_rd = self->tables->redirects.count == 0;
    struct route_route_list routes = self->tables->table.table.routes;
    struct size_option direct = core_route_routes_match_url(self, raw);
    bool direct_kept = direct.some && (no_rd || !routes.at[direct.value].allowed_values.some);
    struct slice candidate = raw;
    size_t index = direct.value;
    if (!direct_kept) {
        if (no_rd)
            return (struct slice_size_x16_size_triple_option){};
        struct slice_u16_option_pair rewritten = {};
        struct model_refusal refusal = {};
        if (!core_route_routes_rewrite_redirect(self, raw, &rewritten, &refusal))
            return (struct slice_size_x16_size_triple_option){};
        struct size_option matched = core_route_routes_match_url(self, rewritten.first);
        if (!matched.some)
            return (struct slice_size_x16_size_triple_option){};
        candidate = rewritten.first;
        index = matched.value;
    }
    struct size_x16 chain = {};
    size_t len = 0;
    struct size_option cur = {true, index};
    while (cur.some) {
        if (len == 16)
            return (struct slice_size_x16_size_triple_option){};
        chain.at[len++] = cur.value;
        cur = routes.at[cur.value].parent;
    }
    struct size_list order = {chain.at, (uint32_t)len, (uint32_t)len};
    REVERSE(&order);
    return (struct slice_size_x16_size_triple_option){true, {candidate, chain, len}};
}

// lib.rs:614-634
bool core_route_routes_eval_url(
    struct core_route_routes *self, struct slice raw,
    bool (*eval)(
        void *context,
        struct
        declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple,
        struct slice, struct slice *out, struct model_refusal *error),
    void *context, struct slice *out, struct slice *error) {
    if (self->location_valid) {
        struct slice_size_x16_size_triple_option chain = core_route_routes_fast_chain(self, raw);
        if (chain.some) {
            struct slice url = chain.value.first;
            struct size_list subset = {chain.value.second.at, (uint32_t)chain.value.third,
                                       (uint32_t)chain.value.third};
            struct core_route_eval_call call = {eval, context, url};
            struct slice value = {};
            struct model_refusal ignored = {};
            if (core_route_routes_with_declared(self, (struct size_list_option){true, subset},
                                                slice_contains(url, TEXT("?")), core_route_eval_call_run,
                                                &call, &value, &ignored)) {
                *out = value;
                return true;
            }
        }
    }
    // The first successful full lookup also validates the declarations. A
    // refused URL alone tells us nothing about the rest of the table.
    struct core_route_eval_call call = {eval, context, raw};
    struct slice value = {};
    struct model_refusal refusal = {};
    if (!core_route_routes_with_declared(self, (struct size_list_option){}, true, core_route_eval_call_run,
                                         &call, &value, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    self->location_valid = true;
    *out = value;
    return true;
}

// The canonical spelling of a URL, as the declared table resolves it.
static bool core_route_routes_canonical_resolve(
    void *context,
    struct
    declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple
        args,
    struct slice url, struct slice *out, struct model_refusal *error) {
    (void)context;
    return declared_canonical_resolved(args.first, args.second, args.third, args.fourth, args.fifth, true,
                                       (struct slice_option){true, url}, out, error);
}

// lib.rs:637-644
bool core_route_routes_canonical_url(struct core_route_routes *self, struct slice raw, struct slice *out,
                                     struct slice *error) {
    if (core_route_routes_fast_plain(self, raw).some) {
        *out = raw;
        return true;
    }
    return core_route_routes_eval_url(self, raw, core_route_routes_canonical_resolve, nullptr, out, error);
}

// lib.rs:696-698
struct slice_list core_route_routes_identity_queries(struct core_route_routes *self) {
    return self->tables->identity_queries;
}

// lib.rs:702-707
// Resolve single-hop static redirects through `exact_location::RedirectTable` (decoding, `.`/`..`
// refusal, escaping, and typed canonicalization; LLP 1212 D1).
struct slice core_route_routes_resolve_redirect(struct core_route_routes *self, struct slice raw) {
    if (self->tables->redirects.count == 0)
        return raw;
    struct slice out = {};
    struct slice error = {};
    return core_route_routes_canonical_url(self, raw, &out, &error) ? out : raw;
}

// The record type `id` has the name and the field names `keys`, as `check_shape` needs them.
static bool core_route_record(const struct plan *p, uint32_t id, struct slice name, struct slice_list keys,
                              struct fields_range *out) {
    const struct types_row *row = plan_type(p, id);
    if (row->kind != TYPE_KIND_RECORD || !slice_equal(plan_str(p, row->name), name)
        || row->fields.len != keys.count)
        return false;
    for (uint32_t i = 0; i < row->fields.len; i++)
        if (!slice_equal(plan_str(p, plan_field(p, row->fields.start + i)->name), keys.at[i]))
            return false;
    *out = row->fields;
    return true;
}

// The element type of the list type `id`.
static bool core_route_list_elem(const struct plan *p, uint32_t id, uint32_t *elem) {
    const struct types_row *row = plan_type(p, id);
    if (row->kind != TYPE_KIND_LIST || !row->elem.some)
        return false;
    *elem = row->elem.value;
    return true;
}

// The type of field `i` of a record's field run.
static uint32_t core_route_field_type(const struct plan *p, struct fields_range run, uint32_t i) {
    return plan_field(p, run.start + i)->ty;
}

static bool core_route_is_text(const struct plan *p, uint32_t ty) {
    return plan_type(p, ty)->kind == TYPE_KIND_STRING;
}

// The shapes `check_shape` requires of the router slot, as far as `check_shape` reads them.
static bool core_route_shape_ok(struct core_route_routes *self, const struct plan *p) {
    if (!p->router.some)
        return false;
    struct fields_range router = {}, tab = {}, entry = {}, params = {};
    uint32_t tab_list = 0, entry_list = 0;
    if (!core_route_record(p, plan_slot(p, p->router.value)->ty, TEXT("Router"),
                           LIST_OF(struct slice_list, TEXT("tab"), TEXT("tabs"), TEXT("next")), &router))
        return false;
    if (!core_route_list_elem(p, core_route_field_type(p, router, 1), &tab_list)
        || !core_route_record(p, tab_list, TEXT("Tab"),
                              LIST_OF(struct slice_list, TEXT("name"), TEXT("stack")), &tab))
        return false;
    if (!core_route_list_elem(p, core_route_field_type(p, tab, 1), &entry_list)
        || !core_route_record(p, entry_list, TEXT("Entry"),
                              LIST_OF(struct slice_list, TEXT("id"), TEXT("name"), TEXT("url"), TEXT("tab"),
                                      TEXT("params"), TEXT("fragment")),
                              &entry))
        return false;
    if (!core_route_record(p, core_route_field_type(p, entry, 4), TEXT("Params"), self->tables->names,
                           &params))
        return false;
    if (plan_type(p, core_route_field_type(p, router, 2))->kind != TYPE_KIND_NUMBER
        || plan_type(p, core_route_field_type(p, entry, 0))->kind != TYPE_KIND_NUMBER)
        return false;
    for (uint32_t i = 0; i < params.len; i++)
        if (!core_route_is_text(p, core_route_field_type(p, params, i)))
            return false;
    return core_route_is_text(p, core_route_field_type(p, router, 0))
           && core_route_is_text(p, core_route_field_type(p, tab, 0))
           && core_route_is_text(p, core_route_field_type(p, entry, 1))
           && core_route_is_text(p, core_route_field_type(p, entry, 2))
           && core_route_is_text(p, core_route_field_type(p, entry, 3))
           && core_route_is_text(p, core_route_field_type(p, entry, 5));
}

// lib.rs:708-753
bool core_route_routes_check_shape(struct core_route_routes *self, const struct plan *p,
                                   struct slice *error) {
    if (core_route_shape_ok(self, p))
        return true;
    *error = TEXT("router slot requires the declared Router, Tab, Entry and Params shapes");
    return false;
}

// lib.rs:755-757
// A refused location boots `/` and is journaled, as the runner does.
bool core_route_routes_from_launch(const struct plan *p, struct slice location,
                                                           struct core_route_routes_plan_value_pair *out,
                                                           struct slice *error) {
    return core_route_routes_boot(p, location, false, out, error);
}

// lib.rs:764-768
// Read visits under the same stack rules as the window that owns them.
bool core_route_routes_for_window(const struct plan *p, bool rooted, struct core_route_routes *out,
                                         struct slice *error) {
    if (!core_route_routes_new(p, out, error))
        return false;
    out->rooted = rooted;
    return true;
}

// lib.rs:769-776
bool core_route_routes_boot(const struct plan *p, struct slice location, bool rooted,
                            struct core_route_routes_plan_value_pair *out, struct slice *error) {
    struct core_route_routes routes = {};
    if (!core_route_routes_for_window(p, rooted, &routes, error))
        return false;
    struct plan_value initial = {};
    struct slice message = {};
    if (!core_route_routes_open_initial(&routes, location, rooted, &initial, &message)) {
        routes.refused = (struct slice_option){true, format("router launch refused: {}", message)};
        TRY(core_route_routes_open_initial(&routes, TEXT("/"), rooted, &initial, error));
    }
    out->first = routes;
    out->second = initial;
    return true;
}

// lib.rs:786-793
static bool core_route_routes_open_initial(struct core_route_routes *self, struct slice location, bool rooted,
                                           struct plan_value *out, struct slice *error) {
    struct slice resolved = core_route_routes_resolve_redirect(self, location);
    struct router_route_refusal_option_pair launch =
        checked_table_launch(&self->tables->table, resolved, rooted);
    if (launch.second.some) {
        *error = launch.second.value.message;
        return false;
    }
    *out = core_route_routes_value(self, &launch.first);
    return true;
}

// lib.rs:794-804
struct plan_value core_route_routes_value(struct core_route_routes *self, const struct router *r) {
    struct plan_value_list tabs = {};
    EACH (tab, r->tabs) {
        struct plan_value_list stack = {};
        EACH (entry, tab->stack)
            PUSH(&stack, core_route_routes_entry_value(self, entry));
        PUSH(&tabs, plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(tab->name),
                                              plan_value_list(core_route_collect_items(stack)))));
    }
    return plan_value_record(LIST_OF(
        struct plan_value_list, plan_value_str(r->tab), plan_value_list(core_route_collect_items(tabs)),
        (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)r->next}));
}

// lib.rs:805-819
struct plan_value core_route_routes_entry_value(struct core_route_routes *self,
                                                       const struct route_entry *e) {
    struct plan_value_list params = {};
    EACH (name, self->tables->names) {
        struct slice_option found = route_params_get(&e->params, *name);
        PUSH(&params, plan_value_str(found.some ? found.value : TEXT("")));
    }
    return plan_value_record(LIST_OF(
        struct plan_value_list, (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)e->id},
        plan_value_str(e->name), plan_value_str(e->url), plan_value_str(e->tab),
        plan_value_record(core_route_collect_items(params)), plan_value_str(e->fragment)));
}

// lib.rs:820-840
struct route_entry_option core_route_routes_entry(struct core_route_routes *self,
                                                  const struct plan_value *value) {
    struct plan_value_list_option fields = core_route_fields(value);
    if (!fields.some || fields.value.count != 6)
        return (struct route_entry_option){};
    const struct plan_value *id = &fields.value.at[0], *name = &fields.value.at[1],
                            *url = &fields.value.at[2], *tab = &fields.value.at[3],
                            *params_value = &fields.value.at[4], *fragment = &fields.value.at[5];
    struct plan_value_list_option values = core_route_fields(params_value);
    if (!values.some || values.value.count != self->tables->names.count)
        return (struct route_entry_option){};
    struct route_params params = route_params_new();
    EACH (index, self->tables->param_order) {
        struct slice_option text = plan_value_as_str(&values.value.at[*index]);
        if (!text.some)
            return (struct route_entry_option){};
        route_params_insert(&params, self->tables->names.at[*index], text.value);
    }
    struct u64_option entry_id = core_route_integer(id);
    struct slice_option entry_name = plan_value_as_str(name);
    struct slice_option entry_url = plan_value_as_str(url);
    struct slice_option entry_tab = plan_value_as_str(tab);
    struct slice_option entry_fragment = plan_value_as_str(fragment);
    if (!entry_id.some || !entry_name.some || !entry_url.some || !entry_tab.some || !entry_fragment.some)
        return (struct route_entry_option){};
    return (struct route_entry_option){
        true,
        {entry_id.value, entry_name.value, entry_url.value, entry_tab.value, params, entry_fragment.value}};
}

// lib.rs:841-856
struct router *core_route_routes_router_rc(struct core_route_routes *self,
                                                  const struct plan_value *value) {
    if (self->last.some && core_route_same(&self->last.value.value, value))
        return self->last.value.router;
    struct router_option read = core_route_routes_read(self, value);
    struct router *router = nullptr;
    if (read.some)
        router = BOX(read.value);
    if (value->kind == PLAN_VALUE_RECORD)
        self->last = (struct core_route_read_option){true, {plan_value_clone(value), router, {}}};
    return router;
}

// lib.rs:857-859
struct router_option core_route_routes_router(struct core_route_routes *self,
                                              const struct plan_value *value) {
    struct router *router = core_route_routes_router_rc(self, value);
    if (!router)
        return (struct router_option){};
    return (struct router_option){true, router_clone(router)};
}

// lib.rs:892-897
struct plan_value_list_option core_route_routes_current_stack(const struct plan_value *value) {
    struct slice_plan_value_list_plan_value_ref_triple_option router = core_route_router_fields(value);
    if (!router.some)
        return (struct plan_value_list_option){};
    EACH (tab, router.value.second) {
        struct slice_plan_value_list_pair_option tab_fields = core_route_tab_fields(tab);
        if (tab_fields.some && slice_equal(tab_fields.value.first, router.value.first))
            return (struct plan_value_list_option){true, tab_fields.value.second};
    }
    return (struct plan_value_list_option){};
}

// lib.rs:899-901
// The entry that can issue a result-bearing navigation.
const struct plan_value *core_route_routes_top_entry(struct core_route_routes *self,
                                                                             const struct plan_value *value) {
    (void)self;
    struct plan_value_list_option stack = core_route_routes_current_stack(value);
    if (!stack.some)
        return nullptr;
    return LAST(stack.value);
}

// lib.rs:904-912
// Adjacent visits still on the same stack, including retained tabs.
struct u64_u64_pair_set core_route_routes_visit_pairs(
    struct core_route_routes *self, const struct plan_value *value) {
    (void)self;
    struct u64_u64_pair_set pairs = {};
    struct slice_plan_value_list_plan_value_ref_triple_option router = core_route_router_fields(value);
    if (!router.some)
        return pairs;
    EACH (tab, router.value.second) {
        struct slice_plan_value_list_pair_option tab_fields = core_route_tab_fields(tab);
        if (!tab_fields.some)
            continue;
        struct plan_value_list stack = tab_fields.value.second;
        for (uint32_t i = 0; i + 1 < stack.count; i++) {
            struct u64_option before = core_route_visit_id(&stack.at[i]);
            struct u64_option after = core_route_visit_id(&stack.at[i + 1]);
            if (before.some && after.some)
                u64_u64_pair_set_add(&pairs, (struct u64_u64_pair){before.value, after.value});
        }
    }
    return pairs;
}

// lib.rs:915-917
// Read the selected visit without cloning the router on every drag update.
struct u64_option core_route_routes_top_visit(struct core_route_routes *self,
                                                                      const struct plan_value *value) {
    (void)self;
    struct plan_value_list_option stack = core_route_routes_current_stack(value);
    if (!stack.some)
        return (struct u64_option){};
    const struct plan_value *last = LAST(stack.value);
    if (!last)
        return (struct u64_option){};
    return core_route_visit_id(last);
}

// lib.rs:994-1072
struct router_option core_route_routes_read(struct core_route_routes *self, const struct plan_value *value) {
    struct router_option none = {};
    struct slice_plan_value_list_plan_value_ref_triple_option router = core_route_router_fields(value);
    if (!router.some)
        return none;
    struct u64_option next = core_route_integer(router.value.third);
    if (!next.some)
        return none;
    struct slice_set tab_names = {};
    struct u64_set seen = {};
    size_t total = 0;
    struct tab_list tabs = {};
    EACH (raw_tab, router.value.second) {
        struct slice_plan_value_list_pair_option tab_fields = core_route_tab_fields(raw_tab);
        if (!tab_fields.some)
            return none;
        struct slice name = tab_fields.value.first;
        if (!slice_set_add(&tab_names, name))
            return none;
        struct route_entry_list stack = {};
        EACH (raw_entry, tab_fields.value.second) {
            struct plan_value_list_option fields = core_route_fields(raw_entry);
            if (!fields.some || fields.value.count != 6)
                return none;
            const struct plan_value *field = fields.value.at;
            struct u64_option id = core_route_integer(&field[0]);
            struct slice_option entry_tab = plan_value_as_str(&field[3]);
            if (!id.some || !entry_tab.some || !slice_equal(entry_tab.value, name) || id.value >= next.value)
                return none;
            if (total >= (size_t)1 << 31 || !u64_set_add(&seen, id.value))
                return none;
            total++;
            struct slice_option url_text = plan_value_as_str(&field[2]);
            struct plan_value_list_option values = core_route_fields(&field[4]);
            if (!url_text.some || !values.some)
                return none;
            struct slice url = url_text.value;
            if (values.value.count != self->tables->names.count
                || (!url_is_canonical(url) && !slice_equal(url_canonical(url), url)))
                return none;
            struct match_option matched = checked_table_matches_canonical(&self->tables->table, url);
            if (!matched.some)
                return none;
            struct slice_option entry_name = plan_value_as_str(&field[1]);
            if (!entry_name.some || !slice_equal(matched.value.name, entry_name.value)
                || route_params_len(&matched.value.params) != self->tables->names.count)
                return none;
            struct slice_slice_pair_list pairs = route_params_iter(&matched.value.params);
            for (uint32_t k = 0; k < pairs.count && k < self->tables->param_order.count; k++) {
                size_t index = self->tables->param_order.at[k];
                if (!slice_equal(pairs.at[k].first, self->tables->names.at[index]))
                    return none;
                struct slice_option value_text = plan_value_as_str(&values.value.at[index]);
                if (!value_text.some || !slice_equal(value_text.value, pairs.at[k].second))
                    return none;
            }
            struct slice_option fragment = plan_value_as_str(&field[5]);
            if (!fragment.some)
                return none;
            PUSH(&stack, ((struct route_entry){id.value, matched.value.name, url, name, matched.value.params,
                                               fragment.value}));
        }
        if (stack.count == 0 || !(slice_equal(stack.at[0].name, name) || self->rooted))
            return none;
        PUSH(&tabs, ((struct tab){name, stack}));
    }
    struct router r = {router.value.first, tabs, next.value};
    if (!router_top(&r))
        return none;
    return (struct router_option){true, r};
}

// lib.rs:1076-1084
bool core_route_is_fast_path(struct slice path) {
    if (!slice_starts(path, TEXT("/")) || slice_contains(path, TEXT("//")))
        return false;
    if (path.length != 1 && slice_ends(path, TEXT("/")))
        return false;
    EACH (segment, slice_split(path, TEXT("/")))
        if (slice_is(*segment, ".") || slice_is(*segment, ".."))
            return false;
    for (uint32_t i = 0; i < path.length; i++) {
        uint32_t byte = (unsigned char)path.at[i];
        if (!(is_ascii_alphanumeric(byte) || byte == '/' || byte == '-' || byte == '_' || byte == '.'
              || byte == '~'))
            return false;
    }
    return true;
}

// lib.rs:1085-1096
static struct plan_value_list core_route_collect_items(struct plan_value_list it) {
    return it;
}

// lib.rs:1097-1102
struct slice_plan_value_list_plan_value_ref_triple_option core_route_router_fields(
    const struct plan_value *value) {
    struct plan_value_list_option fields = core_route_fields(value);
    if (!fields.some || fields.value.count != 3 || fields.value.at[1].kind != PLAN_VALUE_LIST)
        return (struct slice_plan_value_list_plan_value_ref_triple_option){};
    struct slice_option name = plan_value_as_str(&fields.value.at[0]);
    if (!name.some)
        return (struct slice_plan_value_list_plan_value_ref_triple_option){};
    return (struct slice_plan_value_list_plan_value_ref_triple_option){
        true, {name.value, fields.value.at[1].list, &fields.value.at[2]}};
}

// lib.rs:1103-1108
struct slice_plan_value_list_pair_option core_route_tab_fields(const struct plan_value *value) {
    struct plan_value_list_option fields = core_route_fields(value);
    if (!fields.some || fields.value.count != 2 || fields.value.at[1].kind != PLAN_VALUE_LIST)
        return (struct slice_plan_value_list_pair_option){};
    struct slice_option name = plan_value_as_str(&fields.value.at[0]);
    if (!name.some)
        return (struct slice_plan_value_list_pair_option){};
    return (struct slice_plan_value_list_pair_option){true, {name.value, fields.value.at[1].list}};
}

// lib.rs:1110-1112
// The stable visit key of a routed entry.
struct u64_option core_route_visit_id(const struct plan_value *value) {
    struct plan_value_list_option fields = core_route_fields(value);
    if (!fields.some || fields.value.count == 0)
        return (struct u64_option){};
    return core_route_integer(&fields.value.at[0]);
}

// lib.rs:1113-1118
struct plan_value_list_option core_route_fields(const struct plan_value *value) {
    if (value->kind != PLAN_VALUE_RECORD)
        return (struct plan_value_list_option){};
    return (struct plan_value_list_option){true, value->record};
}

// lib.rs:1119-1122
struct u64_option core_route_integer(const struct plan_value *value) {
    struct f64_option number = plan_value_as_number(value);
    if (!number.some || !(number.value >= 0.0 && number.value <= 9007199254740991.0))
        return (struct u64_option){};
    uint64_t integer = (uint64_t)number.value;
    if ((double)integer != number.value)
        return (struct u64_option){};
    return (struct u64_option){true, integer};
}
