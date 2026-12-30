// grants/src/lib.rs
#include "grants.h"

// The prefix with the path it names realized by `resolve`. A prefix that names a scheme or a Windows
// path is kept; so is one whose realized text is no path.
static struct path_prefix grant_set_map_fs_prefix(const struct path_prefix *prefix,
                                                  struct slice (*resolve)(void *context, struct slice),
                                                  void *context) {
    if (prefix->value.count
        && (slice_ends(prefix->value.at[0], TEXT(":")) || slice_starts(prefix->value.at[0], TEXT("win:"))))
        return path_prefix_clone(prefix);
    struct slice rest = slice_join(SUBLIST(prefix->value, 1, prefix->value.count), TEXT("/"));
    struct slice spelt = format("/{}", rest);
    struct slice real = resolve(context, spelt);
    struct path_prefix_option mapped = path_prefix_new(real);
    return mapped.some ? mapped.value : path_prefix_clone(prefix);
}

// lib.rs:139-155
void path_prefix_put(struct builder *b, const struct path_prefix *self) {
    struct slice first = self->value.at[0];
    bool windows = slice_starts(first, TEXT("win:"));
    struct slice namespace = windows ? slice_from(first, 4) : first;
    struct slice separator = windows ? TEXT(":/") : TEXT("/");
    struct slice rest = slice_join(SUBLIST(self->value, 1, self->value.count), TEXT("/"));
    struct slice path = format("{}{}{}", namespace, separator, rest);
    for (uint32_t i = 0; i < path.length;) {
        uint32_t c = next_code_point(path, &i);
        if (is_whitespace(c) || is_control(c) || c == '"' || c == '\\') {
            put(b, json_string(path));
            return;
        }
    }
    put(b, path);
}

// lib.rs:183-187
struct http_method_option http_method_parse(struct slice token) {
    EACH (method, HTTP_METHOD_ALL)
        if (slice_equal_ignore_case(token, http_method_as_str(*method)))
            return (struct http_method_option){true, *method};
    return (struct http_method_option){};
}

// lib.rs:190-200
struct slice http_method_as_str(enum http_method self) {
    switch (self) {
    case HTTP_METHOD_GET:
        return TEXT("GET");
    case HTTP_METHOD_HEAD:
        return TEXT("HEAD");
    case HTTP_METHOD_POST:
        return TEXT("POST");
    case HTTP_METHOD_PUT:
        return TEXT("PUT");
    case HTTP_METHOD_PATCH:
        return TEXT("PATCH");
    case HTTP_METHOD_DELETE:
        return TEXT("DELETE");
    case HTTP_METHOD_OPTIONS:
        return TEXT("OPTIONS");
    }
    UNREACHABLE("http method");
}

// lib.rs:376-395
struct slice grant_family_name(const struct grant *self) {
    switch (self->kind) {
    case GRANT_FETCH:
    case GRANT_FETCH_SUBDOMAINS:
    case GRANT_FETCH_SCHEME:
    case GRANT_FETCH_LOCAL_NETWORK:
    case GRANT_FETCH_METHODS:
        return TEXT("net.fetch");
    case GRANT_WEB_SOCKET:
    case GRANT_WEB_SOCKET_SUBDOMAINS:
    case GRANT_WEB_SOCKET_SCHEME:
    case GRANT_WEB_SOCKET_LOCAL_NETWORK:
        return TEXT("net.websocket");
    case GRANT_FS_READ:
        return TEXT("fs.read");
    case GRANT_FS_WRITE:
        return TEXT("fs.write");
    case GRANT_ENV_READ:
        return TEXT("env.read");
    case GRANT_SQLITE_OPEN:
        return TEXT("sqlite.open");
    case GRANT_SECRET_KEEP:
        return TEXT("secret.keep");
    case GRANT_STORAGE_KV:
        return TEXT("storage.kv");
    case GRANT_NATIVE_MODULE:
        return TEXT("native.module");
    }
    UNREACHABLE("grant kind");
}

// lib.rs:429-454
struct grant_set grant_set_map_fs(const struct grant_set *self,
                                  struct slice (*resolve)(void *context, struct slice), void *context) {
    struct grant_set out = {};
    EACH (grant, self->grants) {
        struct grant mapped = grant_clone(grant);
        switch (grant->kind) {
        case GRANT_FS_READ:
            mapped.fs_read = grant_set_map_fs_prefix(&grant->fs_read, resolve, context);
            break;
        case GRANT_FS_WRITE:
            mapped.fs_write = grant_set_map_fs_prefix(&grant->fs_write, resolve, context);
            break;
        case GRANT_SQLITE_OPEN:
            mapped.sqlite_open = grant_set_map_fs_prefix(&grant->sqlite_open, resolve, context);
            break;
        default:
            break;
        }
        grant_set_items_add(&out.grants, mapped);
    }
    return out;
}

// lib.rs:497-499
bool grant_set_is_empty(const struct grant_set *self) {
    return self->grants.count == 0;
}

// lib.rs:503-505
struct grant_ref_list grant_set_iter(const struct grant_set *self) {
    struct grant_ref_list out = {};
    EACH (grant, self->grants)
        PUSH(&out, grant);
    return out;
}

// lib.rs:508-510
bool grant_set_subsumes(const struct grant_set *self, const struct grant_set *narrower) {
    return subsumes_grant_set_subsumes(self, narrower);
}

// lib.rs:515-553
struct slice_set grant_set_capability_specifiers(const struct grant_set *self) {
    struct slice_set out = {};
    EACH (grant, self->grants) {
        switch (grant->kind) {
        case GRANT_FETCH:
        case GRANT_FETCH_SUBDOMAINS:
        case GRANT_FETCH_SCHEME:
        case GRANT_FETCH_LOCAL_NETWORK:
        case GRANT_FETCH_METHODS:
            slice_set_add(&out, TEXT("exact:http"));
            break;
        case GRANT_WEB_SOCKET:
        case GRANT_WEB_SOCKET_SUBDOMAINS:
        case GRANT_WEB_SOCKET_SCHEME:
        case GRANT_WEB_SOCKET_LOCAL_NETWORK:
            slice_set_add(&out, TEXT("exact:ws"));
            break;
        case GRANT_FS_READ:
        case GRANT_FS_WRITE:
            slice_set_add(&out, TEXT("exact:fs"));
            break;
        case GRANT_SQLITE_OPEN:
            slice_set_add(&out, TEXT("exact:sqlite"));
            break;
        case GRANT_STORAGE_KV:
            slice_set_add(&out, TEXT("exact:kv"));
            break;
        case GRANT_SECRET_KEEP:
            slice_set_add(&out, TEXT("exact:secrets"));
            break;
        case GRANT_ENV_READ:
            slice_set_add(&out, TEXT("exact:env"));
            break;
        case GRANT_NATIVE_MODULE:
            slice_set_add(&out, format("exact:mod/{}", grant->native_module.module));
            break;
        }
    }
    return out;
}
