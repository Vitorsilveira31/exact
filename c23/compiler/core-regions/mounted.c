// engine/core-regions/src/mounted.rs
#include "core-regions.h"

#if CORE_REGIONS_APP_MODULES
static bool mounted_named_event(const struct plan *p, uint32_t site, const struct json *event,
                                bool (*evaluate)(void *context, struct args_range,
                                                 struct plan_value_list *out, struct event_error *error),
                                void *context, struct u32_plan_value_list_pair *out,
                                struct event_error *error);
#endif

// The arguments of an invocation: the sites and the plan it runs in, the scope the handler reads, and
// the lowered run of one argument's body.
struct invocation_context {
    struct mounted_sites *self;
    const struct plan *p;
    struct core_eval_scope *scope;
    bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                struct plan_value *out, struct trap *error);
};

static struct trap mounted_malformed(void) {
    return (struct trap){.kind = TRAP_MALFORMED, .malformed = {0}};
}

#if CORE_REGIONS_APP_MODULES
static struct event_error mounted_bad_payload(struct slice name) {
    return (struct event_error){.kind = EVENT_ERROR_VIEW_PAYLOAD,
                                .view_payload = format("event {} does not match its declaration", name)};
}
#endif

// The input types whose controls take no payload.
static bool mounted_is_typed_control(const struct plan *plan, struct str_id id) {
    static const struct slice TYPES[] = {TEXT("checkbox"), TEXT("radio"), TEXT("file"),
                                         TEXT("date"),     TEXT("time"),  TEXT("datetime-local")};
    struct slice text = plan_str(plan, id);
    for (size_t i = 0; i < sizeof TYPES / sizeof TYPES[0]; i++)
        if (slice_equal_ignore_case(text, TYPES[i]))
            return true;
    return false;
}

// mounted.rs:18-22
uint64_t mounted_body_hash(struct u8_list bytes) {
    uint64_t h = 0xcbf29ce484222325u;
    EACH (b, bytes)
        h = (h ^ *b) * 0x0100000001b3u;
    return h;
}

// mounted.rs:41-46
struct mounted_bodies mounted_bodies_new(bool (*lower)(struct u8_list, struct core_eval_step_list *out,
                                                       struct slice *error)) {
    return (struct mounted_bodies){.lower = lower};
}

// mounted.rs:48-97
bool mounted_bodies_resolve(struct mounted_bodies *self, const struct plan *plan, struct plan_code code,
                            struct core_eval_step_list *out, struct slice *error) {
    struct u32_u32_pair key = {code.offset, code.len};
    struct core_eval_step_list *cached = u32_u32_pair_core_eval_step_list_map_get(self->cache.by_span, key);
    if (cached) {
        *out = *cached;
        return true;
    }
    struct u8_list bytes = plan_code_at(plan, code);
    uint64_t hash = mounted_body_hash(bytes);
    struct core_eval_step_list steps = {};
    bool shared = false;
    const struct u32_u32_pair *span = u64_u32_u32_pair_map_get(self->cache.by_hash, hash);
    if (span && span->second == code.len) {
        struct u8_list other = plan_code_at(plan, (struct plan_code){span->first, span->second});
        if (u8_list_equal(other, bytes)) {
            shared = true;
            steps = *u32_u32_pair_core_eval_step_list_map_get(self->cache.by_span, *span);
        }
    }
    if (!shared) {
        if (!self->lower) {
            *error = TEXT("missing body lowerer");
            return false;
        }
        if (!self->lower(bytes, &steps, error))
            return false;
    }
    if (steps.count > BODY_CACHE_STEP_LIMIT) {
        *out = steps;
        return true;
    }
    cached = u32_u32_pair_core_eval_step_list_map_get(self->cache.by_span, key);
    if (cached) {
        *out = *cached;
        return true;
    }
    struct body_cache *cache = &self->cache;
    while (cache->order.count >= BODY_CACHE_LIMIT || cache->steps + steps.count > BODY_CACHE_STEP_LIMIT) {
        struct u32_u32_pair_u64_pair *front = POP_FRONT(&cache->order);
        struct u32_u32_pair span_key = front->first;
        uint64_t digest = front->second;
        struct core_eval_step_list removed = {};
        u32_u32_pair_core_eval_step_list_map_remove(&cache->by_span, span_key, &removed);
        cache->steps -= removed.count;
        const struct u32_u32_pair *indexed = u64_u32_u32_pair_map_get(cache->by_hash, digest);
        if (indexed && indexed->first == span_key.first && indexed->second == span_key.second)
            u64_u32_u32_pair_map_remove(&cache->by_hash, digest, nullptr);
    }
    u32_u32_pair_core_eval_step_list_map_put(&cache->by_span, key, steps);
    if (!u64_u32_u32_pair_map_has(cache->by_hash, hash))
        u64_u32_u32_pair_map_put(&cache->by_hash, hash, key);
    PUSH(&cache->order, ((struct u32_u32_pair_u64_pair){key, hash}));
    cache->steps += steps.count;
    *out = steps;
    return true;
}

// mounted.rs:117-122
bool mounted_sites_new(const struct plan *_p,
                       bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                       struct mounted_sites *out, struct slice *error) {
    (void)_p;
    (void)error;
    *out = mounted_sites_default();
    out->arguments = mounted_bodies_new(lower);
    return true;
}

// mounted.rs:123-137
bool mounted_sites_mount(struct mounted_sites *self, const struct plan *plan, struct slot_id id, uint32_t row,
                         struct str_id_option control, struct core_fault *error) {
    if (!scene_names_names_show(&self->names, id, false, error))
        return false;
    struct str_id_option typed = {};
    if (control.some && mounted_is_typed_control(plan, control.value))
        typed = control;
    return paged_column_u32_str_id_option_pair_insert(&self->nodes, id,
                                                      (struct u32_str_id_option_pair){row, typed}, error);
}

// mounted.rs:139-141
struct u32_option mounted_sites_node(struct mounted_sites *self, struct slot_id id) {
    struct u32_str_id_option_pair_option entry = paged_column_u32_str_id_option_pair_get(&self->nodes, id);
    if (!entry.some)
        return (struct u32_option){};
    return (struct u32_option){true, entry.value.first};
}

// mounted.rs:142-163
bool mounted_sites_handler(struct mounted_sites *self, const struct plan *p, struct slot_id target,
                           struct u32_option occurrence, enum event_kind kind, struct handlers_row *out,
                           struct event_error *error) {
    struct u32_option row = occurrence.some ? occurrence : mounted_sites_node(self, target);
    // A virtual list inserts layout wrappers between a link and its navigation handler. These slots have no
    // declaration in the plan.
    if (!row.some || row.value >= p->nodes.count) {
        *error = (struct event_error){.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = target};
        return false;
    }
    struct u32_list ids = handlers_range_iter(p->nodes.at[row.value].handlers);
    EACH (id, ids) {
        const struct handlers_row *h = plan_handler(p, *id);
        if (h->event == kind) {
            *out = *h;
            return true;
        }
    }
    *error = (struct event_error){.kind = EVENT_ERROR_MISSING_HANDLER, .missing_handler = kind};
    return false;
}

// The evaluation of an invocation's bound arguments, in order; the first failure stops it.
static bool invocation_evaluate(void *context, struct args_range bound, struct plan_value_list *out,
                                struct event_error *error) {
    const struct invocation_context *c = context;
    if (!c->run) {
        *error = (struct event_error){.kind = EVENT_ERROR_ARGUMENT, .argument = mounted_malformed()};
        return false;
    }
    *out = (struct plan_value_list){};
    struct u32_list ids = args_range_iter(bound);
    EACH (id, ids) {
        struct core_eval_step_list steps = {};
        struct slice ignored;
        if (!mounted_bodies_resolve(&c->self->arguments, c->p, plan_arg(c->p, *id)->expr, &steps, &ignored)) {
            *error = (struct event_error){.kind = EVENT_ERROR_ARGUMENT, .argument = mounted_malformed()};
            return false;
        }
        struct plan_value value = {};
        struct trap trap = {};
        if (!c->run(steps, c->p, c->scope, &value, &trap)) {
            *error = (struct event_error){.kind = EVENT_ERROR_ARGUMENT, .argument = trap};
            return false;
        }
        PUSH(out, value);
    }
    return true;
}

// mounted.rs:164-245
bool mounted_sites_invocation(struct mounted_sites *self, const struct plan *p, struct slot_id target,
                              struct u32_option occurrence, enum event_kind kind,
                              struct plan_value_option payload, struct core_eval_scope *scope,
                              bool (*run)(struct core_eval_step_list, const struct plan *,
                                          struct core_eval_scope *, struct plan_value *out,
                                          struct trap *error),
                              struct u32_plan_value_list_pair *out, struct event_error *error) {
    struct handlers_row handler = {};
    if (!mounted_sites_handler(self, p, target, occurrence, kind, &handler, error))
        return false;
    struct u32_str_id_option_pair_option node = paged_column_u32_str_id_option_pair_get(&self->nodes, target);
    if (node.some && node.value.second.some && payload.some) {
        *error = (struct event_error){.kind = EVENT_ERROR_CONTROL_PAYLOAD,
                                      .control_payload = plan_str(p, node.value.second.value)};
        return false;
    }
    struct invocation_context context = {self, p, scope, run};
#if CORE_REGIONS_APP_MODULES
    if (kind == EVENT_KIND_MESSAGE) {
        // The handler lookup above found this row, so it is in range.
        uint32_t site = occurrence.some ? occurrence.value : mounted_sites_node(self, target).value;
        bool typed = plan_view_event_name(p, &handler).some;
        bool declared = false;
        struct u32_list ids = handlers_range_iter(p->nodes.at[site].handlers);
        EACH (id, ids) {
            if (plan_view_event_name(p, plan_handler(p, *id)).some) {
                declared = true;
                break;
            }
        }
        if (typed || declared) {
            // A raw listener can precede the declared events on the same mount.
            struct slice_option text =
                payload.some ? plan_value_as_str(&payload.value) : (struct slice_option){};
            struct json event = {};
            struct slice ignored;
            bool parsed = text.some && json_parse(text.value, &event, &ignored);
            bool marked = parsed && json_get(&event, TEXT("exact:event")) != nullptr;
            if (typed || marked)
                return mounted_named_event(p, site, parsed ? &event : nullptr, invocation_evaluate, &context,
                                           out, error);
        }
    }
#endif
    struct plan_value_list params = {};
    if (!invocation_evaluate(&context, handler.args, &params, error))
        return false;
    // Only append optional host records when the action takes another argument.
    uint32_t takes = handler.action < p->actions.count ? p->actions.at[handler.action].params.len : 0;
    bool host_record = kind == EVENT_KIND_NAVIGATE || kind == EVENT_KIND_TOGGLE
                       || kind == EVENT_KIND_KEYBOARDGEOMETRYCHANGE || kind == EVENT_KIND_DRAGENTER
                       || kind == EVENT_KIND_DRAGOVER || kind == EVENT_KIND_DRAGLEAVE
                       || kind == EVENT_KIND_DRAGEND || kind == EVENT_KIND_DROP || kind == EVENT_KIND_PASTE;
    if (!host_record || params.count < takes) {
        if (payload.some)
            PUSH(&params, payload.value);
    }
    out->first = handler.action;
    out->second = params;
    return true;
}

#if CORE_REGIONS_APP_MODULES
// Decode only the handler declared on this mount. The marker occupies an argument row in the plan
// but is never a parameter of the authored action.
// mounted.rs:251-283
static bool mounted_named_event(const struct plan *p, uint32_t site, const struct json *event,
                                bool (*evaluate)(void *context, struct args_range,
                                                 struct plan_value_list *out, struct event_error *error),
                                void *context, struct u32_plan_value_list_pair *out,
                                struct event_error *error) {
    struct slice name = TEXT("?");
    if (event) {
        const struct json *value = json_get(event, TEXT("exact:event"));
        struct slice text;
        if (value && json_is_text(value, &text))
            name = text;
    }
    if (!event) {
        *error = mounted_bad_payload(name);
        return false;
    }
    const struct json *args_value = json_get(event, TEXT("args"));
    const struct json_list *args = args_value ? json_is_array(args_value) : nullptr;
    if (!args) {
        *error = mounted_bad_payload(name);
        return false;
    }
    uint32_t action = 0;
    struct args_range bound = {};
    bool found = false;
    struct u32_list ids = handlers_range_iter(p->nodes.at[site].handlers);
    EACH (id, ids) {
        const struct handlers_row *h = plan_handler(p, *id);
        struct slice_args_range_pair_option view = plan_view_event(p, h);
        if (view.some && slice_equal(view.value.first, name)) {
            action = h->action;
            bound = view.value.second;
            found = true;
            break;
        }
    }
    if (!found) {
        *error =
            (struct event_error){.kind = EVENT_ERROR_MISSING_HANDLER, .missing_handler = EVENT_KIND_MESSAGE};
        return false;
    }
    struct params_range params = plan_action(p, action)->params;
    if ((size_t)params.len != (size_t)bound.len + args->count) {
        *error = mounted_bad_payload(name);
        return false;
    }
    struct plan_value_list values = {};
    if (!evaluate(context, bound, &values, error))
        return false;
    struct plan_shapes shapes = plan_shapes_new(p);
    struct u32_list param_ids = params_range_iter(params);
    for (size_t i = 0; i < args->count; i++) {
        struct js_value_shape ty = {};
        struct slice ignored;
        if (!plan_shapes_shape(&shapes, plan_param(p, param_ids.at[bound.len + i])->ty, &ty, &ignored)) {
            *error = mounted_bad_payload(name);
            return false;
        }
        struct plan_value value = {};
        if (!js_value_from_json(&args->at[i], &ty, &value, &ignored)) {
            *error = mounted_bad_payload(name);
            return false;
        }
        PUSH(&values, value);
    }
    out->first = action;
    out->second = values;
    return true;
}
#endif
