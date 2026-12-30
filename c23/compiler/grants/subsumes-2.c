// grants/src/subsumes.rs
#include "grants.h"

static const struct slice_x2 HTTP_SCHEMES = {{TEXT("http"), TEXT("https")}};

static bool subsumes_is_local_domain_suffix(struct slice host);
static struct fetch_target_ref_option subsumes_ws_target_of(const struct grant *grant);
static bool subsumes_grant_covers_fetch_method(const struct grant *wider, struct fetch_target_ref target,
                                               enum http_method method);
static bool subsumes_set_covers_fetch_method(const struct grant_set *wider, struct fetch_target_ref target,
                                             enum http_method method);

// subsumes.rs:25-31
static bool subsumes_is_local_domain_suffix(struct slice host) {
    if (subsumes_host_has_empty_label(host))
        return false;
    struct slice trimmed = host;
    struct slice rest;
    if (slice_strip_suffix(host, TEXT("."), &rest))
        trimmed = rest;
    return slice_is(trimmed, "local") || slice_ends(trimmed, TEXT(".local"));
}

// subsumes.rs:43-52
struct fetch_target_ref fetch_target_ref_from_fetch_target_ref(const struct fetch_target *target) {
    switch (target->kind) {
    case FETCH_TARGET_ORIGIN:
        return (struct fetch_target_ref){.kind = FETCH_TARGET_REF_ORIGIN, .origin = &target->origin};
    case FETCH_TARGET_SUBDOMAINS:
        return (struct fetch_target_ref){.kind = FETCH_TARGET_REF_SUBDOMAINS,
                                         .subdomains = &target->subdomains};
    case FETCH_TARGET_SCHEME:
        return (struct fetch_target_ref){.kind = FETCH_TARGET_REF_SCHEME, .scheme = target->scheme};
    case FETCH_TARGET_LOCAL_NETWORK:
        return (struct fetch_target_ref){
            .kind = FETCH_TARGET_REF_LOCAL_NETWORK,
            .local_network.loopback = target->local_network.loopback,
        };
    }
    UNREACHABLE("fetch target kind");
}

// subsumes.rs:57-89
bool subsumes_target_subsumes(struct fetch_target_ref wider, struct fetch_target_ref narrower,
                              struct slice_x2 local_schemes) {
    switch (wider.kind) {
    case FETCH_TARGET_REF_ORIGIN:
        return narrower.kind == FETCH_TARGET_REF_ORIGIN && grants_origin_equal(wider.origin, narrower.origin);
    case FETCH_TARGET_REF_SUBDOMAINS: {
        const struct grants_origin *w = wider.subdomains;
        if (narrower.kind == FETCH_TARGET_REF_ORIGIN) {
            const struct grants_origin *n = narrower.origin;
            return slice_equal(n->scheme, w->scheme) && n->port == w->port
                   && subsumes_host_strictly_under(n->host, w->host);
        }
        if (narrower.kind == FETCH_TARGET_REF_SUBDOMAINS) {
            const struct grants_origin *n = narrower.subdomains;
            return slice_equal(n->scheme, w->scheme) && n->port == w->port
                   && (slice_equal(n->host, w->host) || subsumes_host_strictly_under(n->host, w->host));
        }
        return false;
    }
    case FETCH_TARGET_REF_SCHEME:
        // A scheme grant covers every origin and subdomain of its scheme; it does not cover a local network.
        if (narrower.kind == FETCH_TARGET_REF_ORIGIN)
            return slice_equal(narrower.origin->scheme, wider.scheme);
        if (narrower.kind == FETCH_TARGET_REF_SUBDOMAINS)
            return slice_equal(narrower.subdomains->scheme, wider.scheme);
        if (narrower.kind == FETCH_TARGET_REF_SCHEME)
            return slice_equal(wider.scheme, narrower.scheme);
        return false;
    case FETCH_TARGET_REF_LOCAL_NETWORK:
        // A local network grant covers both schemes in its family.
        if (narrower.kind == FETCH_TARGET_REF_ORIGIN) {
            const struct grants_origin *n = narrower.origin;
            return (slice_equal(n->scheme, local_schemes.at[0])
                    || slice_equal(n->scheme, local_schemes.at[1]))
                   && local_is_local_network(n->host, wider.local_network.loopback);
        }
        if (narrower.kind == FETCH_TARGET_REF_SUBDOMAINS) {
            const struct grants_origin *n = narrower.subdomains;
            return (slice_equal(n->scheme, local_schemes.at[0])
                    || slice_equal(n->scheme, local_schemes.at[1]))
                   && subsumes_is_local_domain_suffix(n->host);
        }
        if (narrower.kind == FETCH_TARGET_REF_LOCAL_NETWORK)
            return wider.local_network.loopback || !narrower.local_network.loopback;
        return false;
    }
    UNREACHABLE("fetch target ref kind");
}

// subsumes.rs:96-106
static struct fetch_target_ref_option subsumes_ws_target_of(const struct grant *grant) {
    switch (grant->kind) {
    case GRANT_WEB_SOCKET:
        return (struct fetch_target_ref_option){
            true, {.kind = FETCH_TARGET_REF_ORIGIN, .origin = &grant->web_socket}};
    case GRANT_WEB_SOCKET_SUBDOMAINS:
        return (struct fetch_target_ref_option){
            true, {.kind = FETCH_TARGET_REF_SUBDOMAINS, .subdomains = &grant->web_socket_subdomains}};
    case GRANT_WEB_SOCKET_SCHEME:
        return (struct fetch_target_ref_option){
            true, {.kind = FETCH_TARGET_REF_SCHEME, .scheme = grant->web_socket_scheme}};
    case GRANT_WEB_SOCKET_LOCAL_NETWORK:
        return (struct fetch_target_ref_option){
            true,
            {.kind = FETCH_TARGET_REF_LOCAL_NETWORK,
             .local_network.loopback = grant->web_socket_local_network.loopback},
        };
    default:
        return (struct fetch_target_ref_option){};
    }
}

// subsumes.rs:108-127
struct fetch_target_ref_http_method_set_option_pair_option subsumes_fetch_parts(const struct grant *grant) {
    struct fetch_target_ref target;
    struct http_method_set_option methods = {};
    switch (grant->kind) {
    case GRANT_FETCH:
        target = (struct fetch_target_ref){.kind = FETCH_TARGET_REF_ORIGIN, .origin = &grant->fetch};
        break;
    case GRANT_FETCH_SUBDOMAINS:
        target = (struct fetch_target_ref){.kind = FETCH_TARGET_REF_SUBDOMAINS,
                                           .subdomains = &grant->fetch_subdomains};
        break;
    case GRANT_FETCH_SCHEME:
        target = (struct fetch_target_ref){.kind = FETCH_TARGET_REF_SCHEME, .scheme = grant->fetch_scheme};
        break;
    case GRANT_FETCH_LOCAL_NETWORK:
        target = (struct fetch_target_ref){
            .kind = FETCH_TARGET_REF_LOCAL_NETWORK,
            .local_network.loopback = grant->fetch_local_network.loopback,
        };
        break;
    case GRANT_FETCH_METHODS:
        target = fetch_target_ref_from_fetch_target_ref(&grant->fetch_methods.target);
        methods = (struct http_method_set_option){true, grant->fetch_methods.methods};
        break;
    default:
        return (struct fetch_target_ref_http_method_set_option_pair_option){};
    }
    return (struct fetch_target_ref_http_method_set_option_pair_option){true, {target, methods}};
}

// subsumes.rs:129-144
static bool subsumes_grant_covers_fetch_method(const struct grant *wider, struct fetch_target_ref target,
                                               enum http_method method) {
    struct fetch_target_ref_http_method_set_option_pair_option parts = subsumes_fetch_parts(wider);
    if (!parts.some)
        return false;
    if (!subsumes_target_subsumes(parts.value.first, target, HTTP_SCHEMES))
        return false;
    if (!parts.value.second.some)
        return true;
    return http_method_set_has(parts.value.second.value, method);
}

// subsumes.rs:146-171
static bool subsumes_set_covers_fetch_method(const struct grant_set *wider, struct fetch_target_ref target,
                                             enum http_method method) {
    EACH (g, wider->grants) {
        if (subsumes_grant_covers_fetch_method(g, target, method))
            return true;
    }
    // `LocalNetwork` spans `http` and `https`; two scheme grants covering both schemes for `method`
    // subsume `LocalNetwork` for `method`.
    if (target.kind == FETCH_TARGET_REF_LOCAL_NETWORK) {
        struct fetch_target_ref http = {.kind = FETCH_TARGET_REF_SCHEME, .scheme = TEXT("http")};
        struct fetch_target_ref https = {.kind = FETCH_TARGET_REF_SCHEME, .scheme = TEXT("https")};
        bool covers_http = false, covers_https = false;
        EACH (g, wider->grants) {
            if (!covers_http && subsumes_grant_covers_fetch_method(g, http, method))
                covers_http = true;
            if (!covers_https && subsumes_grant_covers_fetch_method(g, https, method))
                covers_https = true;
        }
        return covers_http && covers_https;
    }
    return false;
}

// Whether the path components of `narrower` start with those of `wider`.
static bool subsumes_components_start_with(const struct path_prefix *narrower,
                                           const struct path_prefix *wider) {
    struct slice_list n = path_prefix_components(narrower);
    struct slice_list w = path_prefix_components(wider);
    if (n.count < w.count)
        return false;
    for (uint32_t i = 0; i < w.count; i++) {
        if (!slice_equal(n.at[i], w.at[i]))
            return false;
    }
    return true;
}

// subsumes.rs:174-220
bool subsumes_grant_subsumes(const struct grant *wider, const struct grant *narrower) {
    struct fetch_target_ref_http_method_set_option_pair_option wp = subsumes_fetch_parts(wider);
    struct fetch_target_ref_http_method_set_option_pair_option np = subsumes_fetch_parts(narrower);
    if (wp.some && np.some) {
        if (!subsumes_target_subsumes(wp.value.first, np.value.first, HTTP_SCHEMES))
            return false;
        struct http_method_set_option wm = wp.value.second;
        struct http_method_set_option nm = np.value.second;
        if (!wm.some)
            return true;
        // `Grant::FetchMethods` fails closed for methodless `Operation::Fetch`,
        // so even all 7 HTTP methods never subsume unconstrained `Grant::Fetch*`.
        if (!nm.some)
            return false;
        EACH (m, nm.value) {
            if (!http_method_set_has(wm.value, *m))
                return false;
        }
        return true;
    }
    struct fetch_target_ref_option ww = subsumes_ws_target_of(wider);
    struct fetch_target_ref_option nw = subsumes_ws_target_of(narrower);
    if (ww.some && nw.some)
        return subsumes_target_subsumes(ww.value, nw.value, (struct slice_x2){{TEXT("ws"), TEXT("wss")}});
    if (wider->kind != narrower->kind)
        return false;
    switch (wider->kind) {
    case GRANT_FS_READ:
        return subsumes_components_start_with(&narrower->fs_read, &wider->fs_read);
    case GRANT_FS_WRITE:
        return subsumes_components_start_with(&narrower->fs_write, &wider->fs_write);
    case GRANT_SQLITE_OPEN:
        return subsumes_components_start_with(&narrower->sqlite_open, &wider->sqlite_open);
    case GRANT_ENV_READ:
        return slice_equal(wider->env_read, narrower->env_read);
    case GRANT_SECRET_KEEP:
        return slice_equal(wider->secret_keep, narrower->secret_keep);
    case GRANT_STORAGE_KV:
        return slice_equal(wider->storage_kv, narrower->storage_kv);
    case GRANT_NATIVE_MODULE: {
        if (!slice_equal(wider->native_module.module, narrower->native_module.module))
            return false;
        struct slice_set_option wo = wider->native_module.ops;
        struct slice_set_option no = narrower->native_module.ops;
        if (!wo.some)
            return true;
        if (!no.some)
            return false;
        EACH (op, no.value) {
            if (!slice_set_has(wo.value, *op))
                return false;
        }
        return true;
    }
    default:
        return false;
    }
}

// subsumes.rs:223-225
bool subsumes_grant_set_subsumes(const struct grant_set *wider, const struct grant_set *narrower) {
    EACH (n, narrower->grants) {
        if (!subsumes_set_subsumes_grant(wider, n))
            return false;
    }
    return true;
}

// Whether `wider` holds a `net.fetch` scheme grant (`fetch`) or a `net.websocket` scheme grant for `scheme`.
static bool subsumes_set_has_scheme(const struct grant_set *wider, bool fetch, const char *scheme) {
    EACH (g, wider->grants) {
        if (fetch && g->kind == GRANT_FETCH_SCHEME && slice_is(g->fetch_scheme, scheme))
            return true;
        if (!fetch && g->kind == GRANT_WEB_SOCKET_SCHEME && slice_is(g->web_socket_scheme, scheme))
            return true;
    }
    return false;
}

// subsumes.rs:228-278
bool subsumes_set_subsumes_grant(const struct grant_set *wider, const struct grant *narrower) {
    if (grant_set_items_has(wider->grants, *narrower))
        return true;
    EACH (w, wider->grants) {
        if (subsumes_grant_subsumes(w, narrower))
            return true;
    }
    // Decompose finite disjunctions cleanly:
    struct fetch_target_ref_http_method_set_option_pair_option parts = subsumes_fetch_parts(narrower);
    if (parts.some) {
        struct fetch_target_ref target = parts.value.first;
        struct http_method_set_option methods = parts.value.second;
        if (methods.some) {
            EACH (method, methods.value) {
                if (!subsumes_set_covers_fetch_method(wider, target, *method))
                    return false;
            }
            return true;
        }
        // Unconstrained `Grant::Fetch*` admits methodless `Operation::Fetch`, which
        // method-restricted grants refuse; only unconstrained `Grant::Fetch*` (or a
        // scheme pair covering `LocalNetwork`) can subsume it.
        return target.kind == FETCH_TARGET_REF_LOCAL_NETWORK && subsumes_set_has_scheme(wider, true, "http")
               && subsumes_set_has_scheme(wider, true, "https");
    }
    if (narrower->kind == GRANT_WEB_SOCKET_LOCAL_NETWORK)
        return subsumes_set_has_scheme(wider, false, "ws") && subsumes_set_has_scheme(wider, false, "wss");
    if (narrower->kind == GRANT_NATIVE_MODULE && narrower->native_module.ops.some) {
        EACH (op, narrower->native_module.ops.value) {
            bool found = false;
            EACH (g, wider->grants) {
                if (g->kind == GRANT_NATIVE_MODULE
                    && slice_equal(g->native_module.module, narrower->native_module.module)
                    && (!g->native_module.ops.some || slice_set_has(g->native_module.ops.value, *op))) {
                    found = true;
                    break;
                }
            }
            if (!found)
                return false;
        }
        return true;
    }
    return false;
}
