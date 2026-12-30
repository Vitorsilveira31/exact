// location/src/entity.rs
#include "location.h"

// What the closure of canonical_window_target reads from its caller.
struct window_target {
    struct declared_declared_list rows;
    struct redirect_redirect_list redirects;
    struct declared_param_list typed_params;
    struct window_policy_list policies;
    struct window_policy_option policy_override;
    struct slice_option webpage_origin;
    struct slice raw;
};

// The first typed parameter declared for a route row under `name`.
static const struct declared_param *entity_typed_param(struct declared_param_list typed_params,
                                                       size_t route_index, struct slice name) {
    EACH (p, typed_params)
        if (p->route_index == route_index && slice_equal(p->name, name))
            return p;
    return nullptr;
}

// Whether a route pattern has a capture named `name`.
static bool entity_pattern_captures(struct slice pattern, struct slice name) {
    EACH (part, model_parts(pattern)) {
        struct slice rest = {};
        if (slice_strip_prefix(*part, TEXT(":"), &rest) && slice_equal(rest, name))
            return true;
    }
    return false;
}

// Whether a parameter of the opened location stays in its identity: a path parameter, or an identity
// query parameter that is not at its default.
static bool entity_keeps_param(struct slice pattern, struct declared_param_list typed_params,
                               size_t route_index, const struct slice_model_parameter_map_entry *entry,
                               struct u8_x24 *buf) {
    if (entity_pattern_captures(pattern, entry->key))
        return true;
    const struct declared_param *d = entity_typed_param(typed_params, route_index, entry->key);
    return d && d->identity
           && !(d->default_value.some
                && slice_equal(d->default_value.value, model_parameter_as_str(&entry->value, buf)));
}

// entity.rs:95-165 (the closure of canonical_window_target)
static bool entity_target(void *context, const struct model_routes *table,
                          struct location_model_param_list_list param_defs,
                          struct window_policy_slice_option_pair *out, struct model_refusal *error) {
    (void)param_defs;
    const struct window_target *c = context;
    struct redirect_table redirect_table = {};
    bool has_redirects = c->redirects.count > 0;
    if (has_redirects && !redirect_table_new(table, c->redirects, &redirect_table, error))
        return false;
    struct slice base = c->raw;
    struct slice before = {};
    if (slice_split_once(c->raw, TEXT("#"), &before, nullptr))
        base = before;
    struct model_location opened = {};
    if (has_redirects) {
        struct resolved_redirect resolved = {};
        struct model_refusal refusal = {};
        if (redirect_table_resolve(&redirect_table, base, &resolved, &refusal)) {
            opened = resolved.location;
        } else if (refusal.reason == REASON_UNKNOWN_ROUTE) {
            if (!model_routes_open(table, base, &opened, error))
                return false;
        } else {
            *error = refusal;
            return false;
        }
    } else if (!model_routes_open(table, base, &opened, error)) {
        return false;
    }
    size_t route_idx = 0;
    while (route_idx < c->rows.count
           && (c->rows.at[route_idx].notfound
               || !slice_equal(c->rows.at[route_idx].name, opened.destination.route)))
        route_idx++;
    if (route_idx == c->rows.count) {
        *error = model_refuse(REASON_UNKNOWN_ROUTE, opened.destination.route,
                              TEXT("no route matches this location"));
        return false;
    }
    const struct declared_declared *row = &c->rows.at[route_idx];
    enum window_policy policy = WINDOW_POLICY_CURRENT;
    if (c->policy_override.some)
        policy = c->policy_override.value;
    else if (route_idx < c->policies.count)
        policy = c->policies.at[route_idx];
    struct slice_option key = {};
    switch (policy) {
    case WINDOW_POLICY_CURRENT:
    case WINDOW_POLICY_NEW:
        break;
    case WINDOW_POLICY_SINGLE:
        key = (struct slice_option){true, format("exact:route:{}", row->name)};
        break;
    case WINDOW_POLICY_REUSE: {
        struct u8_x24 buf = {};
        RETAIN(entry, &opened.destination.params,
               entity_keeps_param(row->pattern, c->typed_params, route_idx, entry, &buf));
        opened.context = (struct model_destination_option){};
        opened.outlets.count = 0;
        opened.fragment = (struct slice_option){};
        struct slice spelled = {};
        if (!model_routes_url(table, &opened, &spelled, error))
            return false;
        struct slice origin = {};
        bool has_origin = false;
        if (c->webpage_origin.some) {
            struct slice trimmed = slice_trim(c->webpage_origin.value);
            if (trimmed.length) {
                has_origin = true;
                origin = slice_trim_end_of(trimmed, TEXT("/"));
            }
        }
        if (has_origin)
            key = (struct slice_option){true, format("{}{}", origin, spelled)};
        else
            key = (struct slice_option){true, format("exact:entity:{}:{}", row->name, spelled)};
        break;
    }
    }
    out->first = policy;
    out->second = key;
    return true;
}

// entity.rs:41-63
bool entity_canonical_entity_key(struct declared_declared_list rows, struct slice_list params,
                                 struct slice_list queries, struct declared_param_list typed_params,
                                 struct redirect_redirect_list redirects, struct window_policy_list policies,
                                 struct slice_option webpage_origin, struct slice raw,
                                 struct slice_option *out, struct model_refusal *error) {
    struct window_policy_slice_option_pair target = {};
    if (!entity_canonical_window_target(rows, params, queries, typed_params, redirects, policies,
                                        (struct window_policy_option){}, webpage_origin, raw, &target, error))
        return false;
    *out = target.second;
    return true;
}

// entity.rs:68-90
bool entity_canonical_entity_key_for_policy(struct declared_declared_list rows, struct slice_list params,
                                            struct slice_list queries,
                                            struct declared_param_list typed_params,
                                            struct redirect_redirect_list redirects,
                                            enum window_policy policy_override,
                                            struct slice_option webpage_origin, struct slice raw,
                                            struct slice_option *out, struct model_refusal *error) {
    struct window_policy_slice_option_pair target = {};
    if (!entity_canonical_window_target(
            rows, params, queries, typed_params, redirects, (struct window_policy_list){},
            (struct window_policy_option){true, policy_override}, webpage_origin, raw, &target, error))
        return false;
    *out = target.second;
    return true;
}

// entity.rs:95-165
bool entity_canonical_window_target(struct declared_declared_list rows, struct slice_list params,
                                    struct slice_list queries, struct declared_param_list typed_params,
                                    struct redirect_redirect_list redirects,
                                    struct window_policy_list policies,
                                    struct window_policy_option policy_override,
                                    struct slice_option webpage_origin, struct slice raw,
                                    struct window_policy_slice_option_pair *out,
                                    struct model_refusal *error) {
    struct window_target c = {rows, redirects, typed_params, policies, policy_override, webpage_origin, raw};
    return declared_with_table_typed_window_policy_slice_option_pair(rows, params, queries, typed_params,
                                                                     entity_target, &c, out, error);
}
