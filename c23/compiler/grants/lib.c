// grants/src/lib.rs
#include "grants.h"

static const enum http_method HTTP_METHOD_ALL_1[] = {
    HTTP_METHOD_GET,   HTTP_METHOD_HEAD,   HTTP_METHOD_POST,    HTTP_METHOD_PUT,
    HTTP_METHOD_PATCH, HTTP_METHOD_DELETE, HTTP_METHOD_OPTIONS,
};
const struct http_method_list HTTP_METHOD_ALL = {(void *)HTTP_METHOD_ALL_1, 7, 0};

static struct slice_list_option grants_portable_components(struct slice path);
static bool fetch_target_admits_origin(const struct fetch_target *self, const struct grants_origin *origin);

// Whether `origin` is strictly under `suffix`: the same scheme and port, and a host under its host.
static bool origin_under(const struct grants_origin *origin, const struct grants_origin *suffix) {
    return slice_equal(origin->scheme, suffix->scheme) && origin->port == suffix->port
           && subsumes_host_strictly_under(origin->host, suffix->host);
}

// The origin of a `fetch` operation, with or without an HTTP method.
static const struct grants_origin *fetch_operation_origin(const struct grants_operation *operation) {
    if (operation->kind == GRANTS_OPERATION_FETCH)
        return &operation->fetch.origin;
    if (operation->kind == GRANTS_OPERATION_FETCH_METHOD)
        return &operation->fetch_method.origin;
    return nullptr;
}

// Whether `prefix` matches the first components of `list`.
static bool list_starts_with(struct slice_list list, struct slice_list prefix) {
    if (prefix.count > list.count)
        return false;
    for (uint32_t i = 0; i < prefix.count; i++)
        if (!slice_equal(list.at[i], prefix.at[i]))
            return false;
    return true;
}

// Whether `text` holds a backslash or a NUL byte.
static bool has_backslash_or_nul(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\\' || text.at[i] == '\0')
            return true;
    return false;
}

// lib.rs:51-59
struct grants_origin grants_origin_new(struct slice scheme, struct slice host, uint16_t port) {
    // Scheme and host are case-insensitive per RFC 3986, so both are lowercased once here.
    return (struct grants_origin){slice_ascii_lower(scheme), slice_ascii_lower(host), port};
}

// lib.rs:77-96
static struct slice_list_option grants_portable_components(struct slice path) {
    struct slice namespace = {};
    struct slice rest = path;
    if (!slice_starts(path, TEXT("/"))) {
        if (!slice_split_once(path, TEXT("/"), &namespace, &rest))
            return (struct slice_list_option){};
        if (!slice_in(namespace, "app:", "doc:", "home:", "bundle:"))
            return (struct slice_list_option){};
        if (slice_is(namespace, "doc:") && (has_backslash_or_nul(rest) || slice_contains(rest, TEXT("//"))))
            return (struct slice_list_option){};
    }
    // Even a suffix beyond the granted prefix must be fully resolved.
    struct slice_list pieces = slice_split(rest, TEXT("/"));
    RETAIN(part, &pieces, part->length > 0);
    if (slice_find(rest, TEXT("."), 0) != NONE) {
        EACH (part, pieces)
            if (slice_in(*part, ".", ".."))
                return (struct slice_list_option){};
    }
    struct slice_list parts = LIST_OF(struct slice_list, namespace);
    EXTEND(&parts, pieces);
    return (struct slice_list_option){true, parts};
}

// lib.rs:104-111
struct path_prefix_option path_prefix_new(struct slice path) {
    struct slice_list_option parts = grants_portable_components(path);
    if (parts.some)
        return (struct path_prefix_option){true, {parts.value}};
    struct windows_path windows = {};
    struct file_error error = {};
    if (!windows_path_parse(path, false, &windows, &error))
        return (struct path_prefix_option){};
    return (struct path_prefix_option){true, {windows_path_grant_components(windows)}};
}

// lib.rs:118-128
bool path_prefix_covers(const struct path_prefix *self, struct slice path) {
    if (slice_starts(self->value.at[0], TEXT("win:"))) {
        struct windows_path windows = {};
        struct file_error error = {};
        return windows_path_parse(path, false, &windows, &error)
               && list_starts_with(windows_path_grant_components(windows), self->value);
    }
    struct slice_list_option parts = grants_portable_components(path);
    if (!parts.some)
        return false;
    for (uint32_t i = 0; i < self->value.count; i++)
        if (i >= parts.value.count || !slice_equal(self->value.at[i], parts.value.at[i]))
            return false;
    return true;
}

// lib.rs:132-134
struct slice_list path_prefix_components(const struct path_prefix *self) {
    return self->value;
}

// lib.rs:220-234
// True when `origin` matches this `net.fetch` target predicate.
static bool fetch_target_admits_origin(const struct fetch_target *self, const struct grants_origin *origin) {
    switch (self->kind) {
    case FETCH_TARGET_ORIGIN:
        return grants_origin_equal(&self->origin, origin);
    case FETCH_TARGET_SUBDOMAINS:
        return origin_under(origin, &self->subdomains);
    case FETCH_TARGET_SCHEME:
        return slice_equal(origin->scheme, self->scheme);
    case FETCH_TARGET_LOCAL_NETWORK:
        return slice_in(origin->scheme, "http", "https")
               && local_is_local_network(origin->host, self->local_network.loopback);
    }
    UNREACHABLE("fetch target kind");
}

// lib.rs:316-373
bool grant_admits(const struct grant *self, const struct grants_operation *operation) {
    const struct grants_origin *fetched = fetch_operation_origin(operation);
    switch (self->kind) {
    case GRANT_FETCH:
        return fetched && grants_origin_equal(&self->fetch, fetched);
    case GRANT_FETCH_SUBDOMAINS:
        return fetched && origin_under(fetched, &self->fetch_subdomains);
    case GRANT_FETCH_SCHEME:
        return fetched && slice_equal(fetched->scheme, self->fetch_scheme);
    case GRANT_WEB_SOCKET:
        return operation->kind == GRANTS_OPERATION_WEB_SOCKET
               && grants_origin_equal(&self->web_socket, &operation->web_socket.origin);
    case GRANT_WEB_SOCKET_SUBDOMAINS:
        return operation->kind == GRANTS_OPERATION_WEB_SOCKET
               && origin_under(&operation->web_socket.origin, &self->web_socket_subdomains);
    case GRANT_WEB_SOCKET_SCHEME:
        return operation->kind == GRANTS_OPERATION_WEB_SOCKET
               && slice_equal(operation->web_socket.origin.scheme, self->web_socket_scheme);
    case GRANT_FETCH_LOCAL_NETWORK:
        return fetched && slice_in(fetched->scheme, "http", "https")
               && local_is_local_network(fetched->host, self->fetch_local_network.loopback);
    case GRANT_WEB_SOCKET_LOCAL_NETWORK:
        return operation->kind == GRANTS_OPERATION_WEB_SOCKET
               && slice_in(operation->web_socket.origin.scheme, "ws", "wss")
               && local_is_local_network(operation->web_socket.origin.host,
                                         self->web_socket_local_network.loopback);
    case GRANT_FETCH_METHODS:
        // Method-restricted fetch grants fail closed for methodless `Operation::Fetch`.
        return operation->kind == GRANTS_OPERATION_FETCH_METHOD
               && fetch_target_admits_origin(&self->fetch_methods.target, &operation->fetch_method.origin)
               && http_method_set_has(self->fetch_methods.methods, operation->fetch_method.method);
    case GRANT_FS_READ:
        return operation->kind == GRANTS_OPERATION_FS_READ
               && path_prefix_covers(&self->fs_read, operation->fs_read.path);
    case GRANT_FS_WRITE:
        return operation->kind == GRANTS_OPERATION_FS_WRITE
               && path_prefix_covers(&self->fs_write, operation->fs_write.path);
    case GRANT_ENV_READ:
        return operation->kind == GRANTS_OPERATION_ENV_READ
               && slice_equal(self->env_read, operation->env_read.name);
    case GRANT_SQLITE_OPEN:
        return operation->kind == GRANTS_OPERATION_SQLITE_OPEN
               && path_prefix_covers(&self->sqlite_open, operation->sqlite_open.path);
    case GRANT_SECRET_KEEP:
        return operation->kind == GRANTS_OPERATION_SECRET_KEEP
               && slice_equal(self->secret_keep, operation->secret_keep.name);
    case GRANT_STORAGE_KV:
        return operation->kind == GRANTS_OPERATION_STORAGE_KV
               && slice_equal(self->storage_kv, operation->storage_kv.scope);
    case GRANT_NATIVE_MODULE:
        return operation->kind == GRANTS_OPERATION_NATIVE_MODULE
               && slice_equal(self->native_module.module, operation->native_module.module)
               && (!self->native_module.ops.some
                   || slice_set_has(self->native_module.ops.value, operation->native_module.op));
    }
    UNREACHABLE("grant kind");
}

// lib.rs:411-413
struct grant_set grant_set_none(void) {
    return (struct grant_set){};
}

// lib.rs:415-418
struct grant_set grant_set_with(struct grant_set self, struct grant grant) {
    grant_set_items_add(&self.grants, grant);
    return self;
}

// lib.rs:493-495
bool grant_set_permits(const struct grant_set *self, const struct grants_operation *operation) {
    EACH (grant, self->grants)
        if (grant_admits(grant, operation))
            return true;
    return false;
}
