// Copies, equality and order of the types of grants.h.
#include "grants.h"

struct app_file_part app_file_part_clone(const struct app_file_part *x) {
    return *x;
}
bool app_file_part_equal(const struct app_file_part *a, const struct app_file_part *b) {
    return slice_equal(a->path, b->path) && a->start == b->start && u64_option_equal(a->end, b->end);
}
int app_file_part_compare(const struct app_file_part *a, const struct app_file_part *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    return order ? order : u64_option_compare(a->end, b->end);
}
struct grants_origin grants_origin_clone(const struct grants_origin *x) {
    return *x;
}
bool grants_origin_equal(const struct grants_origin *a, const struct grants_origin *b) {
    return slice_equal(a->scheme, b->scheme) && slice_equal(a->host, b->host) && a->port == b->port;
}
int grants_origin_compare(const struct grants_origin *a, const struct grants_origin *b) {
    int order = slice_compare(a->scheme, b->scheme);
    if (!order) order = slice_compare(a->host, b->host);
    return order ? order : (a->port > b->port) - (a->port < b->port);
}
struct path_prefix path_prefix_clone(const struct path_prefix *x) {
    struct path_prefix copy = *x;
    copy.value = slice_list_clone(copy.value);
    return copy;
}
bool path_prefix_equal(const struct path_prefix *a, const struct path_prefix *b) {
    return slice_list_equal(a->value, b->value);
}
int path_prefix_compare(const struct path_prefix *a, const struct path_prefix *b) {
    return slice_list_compare(a->value, b->value);
}
struct fetch_target fetch_target_clone(const struct fetch_target *x) {
    return *x;
}
bool fetch_target_equal(const struct fetch_target *a, const struct fetch_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FETCH_TARGET_ORIGIN:
        return grants_origin_equal(&a->origin, &b->origin);
    case FETCH_TARGET_SUBDOMAINS:
        return grants_origin_equal(&a->subdomains, &b->subdomains);
    case FETCH_TARGET_SCHEME:
        return slice_equal(a->scheme, b->scheme);
    case FETCH_TARGET_LOCAL_NETWORK:
        return a->local_network.loopback == b->local_network.loopback;
    default:
        return true;
    }
}
int fetch_target_compare(const struct fetch_target *a, const struct fetch_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FETCH_TARGET_ORIGIN: {
        return grants_origin_compare(&a->origin, &b->origin);
    }
    case FETCH_TARGET_SUBDOMAINS: {
        return grants_origin_compare(&a->subdomains, &b->subdomains);
    }
    case FETCH_TARGET_SCHEME: {
        return slice_compare(a->scheme, b->scheme);
    }
    case FETCH_TARGET_LOCAL_NETWORK: {
        return (a->local_network.loopback > b->local_network.loopback) - (a->local_network.loopback < b->local_network.loopback);
    }
    default:
        return 0;
    }
}
struct grants_operation grants_operation_clone(const struct grants_operation *x) {
    return *x;
}
bool grants_operation_equal(const struct grants_operation *a, const struct grants_operation *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRANTS_OPERATION_FETCH:
        return grants_origin_equal(&a->fetch.origin, &b->fetch.origin);
    case GRANTS_OPERATION_FETCH_METHOD:
        return grants_origin_equal(&a->fetch_method.origin, &b->fetch_method.origin) && a->fetch_method.method == b->fetch_method.method;
    case GRANTS_OPERATION_WEB_SOCKET:
        return grants_origin_equal(&a->web_socket.origin, &b->web_socket.origin);
    case GRANTS_OPERATION_FS_READ:
        return slice_equal(a->fs_read.path, b->fs_read.path);
    case GRANTS_OPERATION_FS_WRITE:
        return slice_equal(a->fs_write.path, b->fs_write.path);
    case GRANTS_OPERATION_ENV_READ:
        return slice_equal(a->env_read.name, b->env_read.name);
    case GRANTS_OPERATION_SQLITE_OPEN:
        return slice_equal(a->sqlite_open.path, b->sqlite_open.path);
    case GRANTS_OPERATION_SECRET_KEEP:
        return slice_equal(a->secret_keep.name, b->secret_keep.name);
    case GRANTS_OPERATION_STORAGE_KV:
        return slice_equal(a->storage_kv.scope, b->storage_kv.scope);
    case GRANTS_OPERATION_NATIVE_MODULE:
        return slice_equal(a->native_module.module, b->native_module.module) && slice_equal(a->native_module.op, b->native_module.op);
    default:
        return true;
    }
}
int grants_operation_compare(const struct grants_operation *a, const struct grants_operation *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRANTS_OPERATION_FETCH: {
        return grants_origin_compare(&a->fetch.origin, &b->fetch.origin);
    }
    case GRANTS_OPERATION_FETCH_METHOD: {
        int order = grants_origin_compare(&a->fetch_method.origin, &b->fetch_method.origin);
        return order ? order : (a->fetch_method.method > b->fetch_method.method) - (a->fetch_method.method < b->fetch_method.method);
    }
    case GRANTS_OPERATION_WEB_SOCKET: {
        return grants_origin_compare(&a->web_socket.origin, &b->web_socket.origin);
    }
    case GRANTS_OPERATION_FS_READ: {
        return slice_compare(a->fs_read.path, b->fs_read.path);
    }
    case GRANTS_OPERATION_FS_WRITE: {
        return slice_compare(a->fs_write.path, b->fs_write.path);
    }
    case GRANTS_OPERATION_ENV_READ: {
        return slice_compare(a->env_read.name, b->env_read.name);
    }
    case GRANTS_OPERATION_SQLITE_OPEN: {
        return slice_compare(a->sqlite_open.path, b->sqlite_open.path);
    }
    case GRANTS_OPERATION_SECRET_KEEP: {
        return slice_compare(a->secret_keep.name, b->secret_keep.name);
    }
    case GRANTS_OPERATION_STORAGE_KV: {
        return slice_compare(a->storage_kv.scope, b->storage_kv.scope);
    }
    case GRANTS_OPERATION_NATIVE_MODULE: {
        int order = slice_compare(a->native_module.module, b->native_module.module);
        return order ? order : slice_compare(a->native_module.op, b->native_module.op);
    }
    default:
        return 0;
    }
}
struct http_method_set http_method_set_clone(struct http_method_set x) {
    struct http_method_set copy = COPY(x);
    return copy;
}
bool http_method_set_equal(struct http_method_set a, struct http_method_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int http_method_set_compare(struct http_method_set a, struct http_method_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grant grant_clone(const struct grant *x) {
    struct grant copy = *x;
    switch (copy.kind) {
    case GRANT_FETCH_METHODS:
        copy.fetch_methods.methods = http_method_set_clone(copy.fetch_methods.methods);
        break;
    case GRANT_FS_READ:
        copy.fs_read = path_prefix_clone(&copy.fs_read);
        break;
    case GRANT_FS_WRITE:
        copy.fs_write = path_prefix_clone(&copy.fs_write);
        break;
    case GRANT_SQLITE_OPEN:
        copy.sqlite_open = path_prefix_clone(&copy.sqlite_open);
        break;
    case GRANT_NATIVE_MODULE:
        copy.native_module.ops = slice_set_option_clone(copy.native_module.ops);
        break;
    default:
        break;
    }
    return copy;
}
bool grant_equal(const struct grant *a, const struct grant *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRANT_FETCH:
        return grants_origin_equal(&a->fetch, &b->fetch);
    case GRANT_FETCH_SUBDOMAINS:
        return grants_origin_equal(&a->fetch_subdomains, &b->fetch_subdomains);
    case GRANT_FETCH_SCHEME:
        return slice_equal(a->fetch_scheme, b->fetch_scheme);
    case GRANT_WEB_SOCKET:
        return grants_origin_equal(&a->web_socket, &b->web_socket);
    case GRANT_WEB_SOCKET_SUBDOMAINS:
        return grants_origin_equal(&a->web_socket_subdomains, &b->web_socket_subdomains);
    case GRANT_WEB_SOCKET_SCHEME:
        return slice_equal(a->web_socket_scheme, b->web_socket_scheme);
    case GRANT_FETCH_LOCAL_NETWORK:
        return a->fetch_local_network.loopback == b->fetch_local_network.loopback;
    case GRANT_WEB_SOCKET_LOCAL_NETWORK:
        return a->web_socket_local_network.loopback == b->web_socket_local_network.loopback;
    case GRANT_FETCH_METHODS:
        return fetch_target_equal(&a->fetch_methods.target, &b->fetch_methods.target) && http_method_set_equal(a->fetch_methods.methods, b->fetch_methods.methods);
    case GRANT_FS_READ:
        return path_prefix_equal(&a->fs_read, &b->fs_read);
    case GRANT_FS_WRITE:
        return path_prefix_equal(&a->fs_write, &b->fs_write);
    case GRANT_ENV_READ:
        return slice_equal(a->env_read, b->env_read);
    case GRANT_SQLITE_OPEN:
        return path_prefix_equal(&a->sqlite_open, &b->sqlite_open);
    case GRANT_SECRET_KEEP:
        return slice_equal(a->secret_keep, b->secret_keep);
    case GRANT_STORAGE_KV:
        return slice_equal(a->storage_kv, b->storage_kv);
    case GRANT_NATIVE_MODULE:
        return slice_equal(a->native_module.module, b->native_module.module) && slice_set_option_equal(a->native_module.ops, b->native_module.ops);
    default:
        return true;
    }
}
int grant_compare(const struct grant *a, const struct grant *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRANT_FETCH: {
        return grants_origin_compare(&a->fetch, &b->fetch);
    }
    case GRANT_FETCH_SUBDOMAINS: {
        return grants_origin_compare(&a->fetch_subdomains, &b->fetch_subdomains);
    }
    case GRANT_FETCH_SCHEME: {
        return slice_compare(a->fetch_scheme, b->fetch_scheme);
    }
    case GRANT_WEB_SOCKET: {
        return grants_origin_compare(&a->web_socket, &b->web_socket);
    }
    case GRANT_WEB_SOCKET_SUBDOMAINS: {
        return grants_origin_compare(&a->web_socket_subdomains, &b->web_socket_subdomains);
    }
    case GRANT_WEB_SOCKET_SCHEME: {
        return slice_compare(a->web_socket_scheme, b->web_socket_scheme);
    }
    case GRANT_FETCH_LOCAL_NETWORK: {
        return (a->fetch_local_network.loopback > b->fetch_local_network.loopback) - (a->fetch_local_network.loopback < b->fetch_local_network.loopback);
    }
    case GRANT_WEB_SOCKET_LOCAL_NETWORK: {
        return (a->web_socket_local_network.loopback > b->web_socket_local_network.loopback) - (a->web_socket_local_network.loopback < b->web_socket_local_network.loopback);
    }
    case GRANT_FETCH_METHODS: {
        int order = fetch_target_compare(&a->fetch_methods.target, &b->fetch_methods.target);
        return order ? order : http_method_set_compare(a->fetch_methods.methods, b->fetch_methods.methods);
    }
    case GRANT_FS_READ: {
        return path_prefix_compare(&a->fs_read, &b->fs_read);
    }
    case GRANT_FS_WRITE: {
        return path_prefix_compare(&a->fs_write, &b->fs_write);
    }
    case GRANT_ENV_READ: {
        return slice_compare(a->env_read, b->env_read);
    }
    case GRANT_SQLITE_OPEN: {
        return path_prefix_compare(&a->sqlite_open, &b->sqlite_open);
    }
    case GRANT_SECRET_KEEP: {
        return slice_compare(a->secret_keep, b->secret_keep);
    }
    case GRANT_STORAGE_KV: {
        return slice_compare(a->storage_kv, b->storage_kv);
    }
    case GRANT_NATIVE_MODULE: {
        int order = slice_compare(a->native_module.module, b->native_module.module);
        return order ? order : slice_set_option_compare(a->native_module.ops, b->native_module.ops);
    }
    default:
        return 0;
    }
}
struct grant_set_items grant_set_items_clone(struct grant_set_items x) {
    struct grant_set_items copy = COPY(x);
    EACH (item, copy) *item = grant_clone(item);
    return copy;
}
bool grant_set_items_equal(struct grant_set_items a, struct grant_set_items b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grant_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grant_set_items_compare(struct grant_set_items a, struct grant_set_items b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grant_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grant_set grant_set_clone(const struct grant_set *x) {
    struct grant_set copy = *x;
    copy.grants = grant_set_items_clone(copy.grants);
    return copy;
}
bool grant_set_equal(const struct grant_set *a, const struct grant_set *b) {
    return grant_set_items_equal(a->grants, b->grants);
}
int grant_set_compare(const struct grant_set *a, const struct grant_set *b) {
    return grant_set_items_compare(a->grants, b->grants);
}
struct runner_entitlement runner_entitlement_clone(const struct runner_entitlement *x) {
    return *x;
}
bool runner_entitlement_equal(const struct runner_entitlement *a, const struct runner_entitlement *b) {
    return slice_equal(a->cap, b->cap) && slice_equal(a->target, b->target);
}
int runner_entitlement_compare(const struct runner_entitlement *a, const struct runner_entitlement *b) {
    int order = slice_compare(a->cap, b->cap);
    return order ? order : slice_compare(a->target, b->target);
}
struct carrier_budget_spec carrier_budget_spec_clone(const struct carrier_budget_spec *x) {
    return *x;
}
bool carrier_budget_spec_equal(const struct carrier_budget_spec *a, const struct carrier_budget_spec *b) {
    return u64_option_equal(a->max_calls, b->max_calls) && u64_option_equal(a->max_request_bytes, b->max_request_bytes) && u64_option_equal(a->max_response_bytes, b->max_response_bytes) && u64_option_equal(a->max_bytes_out, b->max_bytes_out) && u32_option_equal(a->max_concurrent, b->max_concurrent);
}
int carrier_budget_spec_compare(const struct carrier_budget_spec *a, const struct carrier_budget_spec *b) {
    int order = u64_option_compare(a->max_calls, b->max_calls);
    if (!order) order = u64_option_compare(a->max_request_bytes, b->max_request_bytes);
    if (!order) order = u64_option_compare(a->max_response_bytes, b->max_response_bytes);
    if (!order) order = u64_option_compare(a->max_bytes_out, b->max_bytes_out);
    return order ? order : u32_option_compare(a->max_concurrent, b->max_concurrent);
}
struct slice_carrier_budget_spec_map slice_carrier_budget_spec_map_clone(struct slice_carrier_budget_spec_map x) {
    struct slice_carrier_budget_spec_map copy = COPY(x);
    return copy;
}
bool slice_carrier_budget_spec_map_equal(struct slice_carrier_budget_spec_map a, struct slice_carrier_budget_spec_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && carrier_budget_spec_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_carrier_budget_spec_map_compare(struct slice_carrier_budget_spec_map a, struct slice_carrier_budget_spec_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = carrier_budget_spec_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct package_grant_config package_grant_config_clone(const struct package_grant_config *x) {
    struct package_grant_config copy = *x;
    copy.inject_globals = slice_set_clone(copy.inject_globals);
    copy.allow_importers = slice_set_clone(copy.allow_importers);
    copy.grants = grant_set_clone(&copy.grants);
    copy.limits = slice_carrier_budget_spec_map_clone(copy.limits);
    return copy;
}
bool package_grant_config_equal(const struct package_grant_config *a, const struct package_grant_config *b) {
    return slice_set_equal(a->inject_globals, b->inject_globals) && slice_set_equal(a->allow_importers, b->allow_importers) && grant_set_equal(&a->grants, &b->grants) && slice_carrier_budget_spec_map_equal(a->limits, b->limits);
}
int package_grant_config_compare(const struct package_grant_config *a, const struct package_grant_config *b) {
    int order = slice_set_compare(a->inject_globals, b->inject_globals);
    if (!order) order = slice_set_compare(a->allow_importers, b->allow_importers);
    if (!order) order = grant_set_compare(&a->grants, &b->grants);
    return order ? order : slice_carrier_budget_spec_map_compare(a->limits, b->limits);
}
struct slice_presence_map slice_presence_map_clone(struct slice_presence_map x) {
    struct slice_presence_map copy = COPY(x);
    EACH (item, copy) {
        item->value = presence_clone(&item->value);
    }
    return copy;
}
bool slice_presence_map_equal(struct slice_presence_map a, struct slice_presence_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && presence_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_presence_map_compare(struct slice_presence_map a, struct slice_presence_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = presence_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct runner_entitlement_set runner_entitlement_set_clone(struct runner_entitlement_set x) {
    struct runner_entitlement_set copy = COPY(x);
    return copy;
}
bool runner_entitlement_set_equal(struct runner_entitlement_set a, struct runner_entitlement_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(runner_entitlement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int runner_entitlement_set_compare(struct runner_entitlement_set a, struct runner_entitlement_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = runner_entitlement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_package_grant_config_map slice_package_grant_config_map_clone(struct slice_package_grant_config_map x) {
    struct slice_package_grant_config_map copy = COPY(x);
    EACH (item, copy) {
        item->value = package_grant_config_clone(&item->value);
    }
    return copy;
}
bool slice_package_grant_config_map_equal(struct slice_package_grant_config_map a, struct slice_package_grant_config_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && package_grant_config_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_package_grant_config_map_compare(struct slice_package_grant_config_map a, struct slice_package_grant_config_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = package_grant_config_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct app_grant_policy app_grant_policy_clone(const struct app_grant_policy *x) {
    struct app_grant_policy copy = *x;
    copy.app = grant_set_clone(&copy.app);
    copy.app_secret_presence = slice_presence_map_clone(copy.app_secret_presence);
    copy.runner_entitlements = runner_entitlement_set_clone(copy.runner_entitlements);
    copy.packages = slice_package_grant_config_map_clone(copy.packages);
    copy.limits = slice_carrier_budget_spec_map_clone(copy.limits);
    return copy;
}
bool app_grant_policy_equal(const struct app_grant_policy *a, const struct app_grant_policy *b) {
    return a->version == b->version && grant_set_equal(&a->app, &b->app) && slice_presence_map_equal(a->app_secret_presence, b->app_secret_presence) && runner_entitlement_set_equal(a->runner_entitlements, b->runner_entitlements) && slice_package_grant_config_map_equal(a->packages, b->packages) && slice_carrier_budget_spec_map_equal(a->limits, b->limits);
}
int app_grant_policy_compare(const struct app_grant_policy *a, const struct app_grant_policy *b) {
    int order = (a->version > b->version) - (a->version < b->version);
    if (!order) order = grant_set_compare(&a->app, &b->app);
    if (!order) order = slice_presence_map_compare(a->app_secret_presence, b->app_secret_presence);
    if (!order) order = runner_entitlement_set_compare(a->runner_entitlements, b->runner_entitlements);
    if (!order) order = slice_package_grant_config_map_compare(a->packages, b->packages);
    return order ? order : slice_carrier_budget_spec_map_compare(a->limits, b->limits);
}
struct module_graph_input module_graph_input_clone(const struct module_graph_input *x) {
    struct module_graph_input copy = *x;
    copy.packages = slice_slice_map_clone(copy.packages);
    copy.edges = slice_slice_set_map_clone(copy.edges);
    return copy;
}
bool module_graph_input_equal(const struct module_graph_input *a, const struct module_graph_input *b) {
    return slice_slice_map_equal(a->packages, b->packages) && slice_slice_set_map_equal(a->edges, b->edges);
}
int module_graph_input_compare(const struct module_graph_input *a, const struct module_graph_input *b) {
    int order = slice_slice_map_compare(a->packages, b->packages);
    return order ? order : slice_slice_set_map_compare(a->edges, b->edges);
}
struct resolved_policy resolved_policy_clone(const struct resolved_policy *x) {
    struct resolved_policy copy = *x;
    copy.policy = app_grant_policy_clone(&copy.policy);
    copy.privileged_packages = slice_set_clone(copy.privileged_packages);
    copy.privileged_edges = slice_slice_pair_set_clone(copy.privileged_edges);
    copy.allowed_imports = slice_slice_set_map_clone(copy.allowed_imports);
    copy.covered_package_hashes = slice_slice_map_clone(copy.covered_package_hashes);
    return copy;
}
bool resolved_policy_equal(const struct resolved_policy *a, const struct resolved_policy *b) {
    return app_grant_policy_equal(&a->policy, &b->policy) && slice_set_equal(a->privileged_packages, b->privileged_packages) && slice_slice_pair_set_equal(a->privileged_edges, b->privileged_edges) && slice_slice_set_map_equal(a->allowed_imports, b->allowed_imports) && slice_slice_map_equal(a->covered_package_hashes, b->covered_package_hashes) && u8_x32_equal(&a->compile_policy_digest, &b->compile_policy_digest) && u8_x32_equal(&a->resolved_policy_digest, &b->resolved_policy_digest);
}
int resolved_policy_compare(const struct resolved_policy *a, const struct resolved_policy *b) {
    int order = app_grant_policy_compare(&a->policy, &b->policy);
    if (!order) order = slice_set_compare(a->privileged_packages, b->privileged_packages);
    if (!order) order = slice_slice_pair_set_compare(a->privileged_edges, b->privileged_edges);
    if (!order) order = slice_slice_set_map_compare(a->allowed_imports, b->allowed_imports);
    if (!order) order = slice_slice_map_compare(a->covered_package_hashes, b->covered_package_hashes);
    if (!order) order = u8_x32_compare(&a->compile_policy_digest, &b->compile_policy_digest);
    return order ? order : u8_x32_compare(&a->resolved_policy_digest, &b->resolved_policy_digest);
}
struct approved_deploy_record approved_deploy_record_clone(const struct approved_deploy_record *x) {
    return *x;
}
bool approved_deploy_record_equal(const struct approved_deploy_record *a, const struct approved_deploy_record *b) {
    return u8_x32_equal(&a->ibc_sha256, &b->ibc_sha256) && u8_x32_equal(&a->compile_policy_digest, &b->compile_policy_digest) && u8_x32_equal(&a->resolved_policy_digest, &b->resolved_policy_digest);
}
int approved_deploy_record_compare(const struct approved_deploy_record *a, const struct approved_deploy_record *b) {
    int order = u8_x32_compare(&a->ibc_sha256, &b->ibc_sha256);
    if (!order) order = u8_x32_compare(&a->compile_policy_digest, &b->compile_policy_digest);
    return order ? order : u8_x32_compare(&a->resolved_policy_digest, &b->resolved_policy_digest);
}
struct presence presence_clone(const struct presence *x) {
    struct presence copy = *x;
    copy.words = slice_list_clone(copy.words);
    return copy;
}
bool presence_equal(const struct presence *a, const struct presence *b) {
    return a->policy == b->policy && a->optional == b->optional && slice_list_equal(a->words, b->words);
}
int presence_compare(const struct presence *a, const struct presence *b) {
    int order = (a->policy > b->policy) - (a->policy < b->policy);
    if (!order) order = (a->optional > b->optional) - (a->optional < b->optional);
    return order ? order : slice_list_compare(a->words, b->words);
}
struct spawn_target spawn_target_clone(const struct spawn_target *x) {
    struct spawn_target copy = *x;
    switch (copy.kind) {
    case SPAWN_TARGET_PATH:
        copy.path = path_prefix_clone(&copy.path);
        break;
    default:
        break;
    }
    return copy;
}
bool spawn_target_equal(const struct spawn_target *a, const struct spawn_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SPAWN_TARGET_NAME:
        return slice_equal(a->name, b->name);
    case SPAWN_TARGET_PATH:
        return path_prefix_equal(&a->path, &b->path);
    default:
        return true;
    }
}
int spawn_target_compare(const struct spawn_target *a, const struct spawn_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SPAWN_TARGET_NAME: {
        return slice_compare(a->name, b->name);
    }
    case SPAWN_TARGET_PATH: {
        return path_prefix_compare(&a->path, &b->path);
    }
    default:
        return 0;
    }
}
struct grants_sha256 grants_sha256_clone(const struct grants_sha256 *x) {
    return *x;
}
bool grants_sha256_equal(const struct grants_sha256 *a, const struct grants_sha256 *b) {
    return u32_x8_equal(&a->state, &b->state) && u8_x64_equal(&a->buf, &b->buf) && a->buf_len == b->buf_len && a->total_bytes == b->total_bytes;
}
int grants_sha256_compare(const struct grants_sha256 *a, const struct grants_sha256 *b) {
    int order = u32_x8_compare(&a->state, &b->state);
    if (!order) order = u8_x64_compare(&a->buf, &b->buf);
    if (!order) order = (a->buf_len > b->buf_len) - (a->buf_len < b->buf_len);
    return order ? order : (a->total_bytes > b->total_bytes) - (a->total_bytes < b->total_bytes);
}
struct fetch_target_ref fetch_target_ref_clone(struct fetch_target_ref x) {
    return x;
}
bool fetch_target_ref_equal(struct fetch_target_ref a, struct fetch_target_ref b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FETCH_TARGET_REF_ORIGIN:
        return (a.origin == b.origin || (a.origin && b.origin && grants_origin_equal(a.origin, b.origin)));
    case FETCH_TARGET_REF_SUBDOMAINS:
        return (a.subdomains == b.subdomains || (a.subdomains && b.subdomains && grants_origin_equal(a.subdomains, b.subdomains)));
    case FETCH_TARGET_REF_SCHEME:
        return slice_equal(a.scheme, b.scheme);
    case FETCH_TARGET_REF_LOCAL_NETWORK:
        return a.local_network.loopback == b.local_network.loopback;
    default:
        return true;
    }
}
int fetch_target_ref_compare(struct fetch_target_ref a, struct fetch_target_ref b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FETCH_TARGET_REF_ORIGIN: {
        return (!a.origin || !b.origin ? !!a.origin - !!b.origin : grants_origin_compare(a.origin, b.origin));
    }
    case FETCH_TARGET_REF_SUBDOMAINS: {
        return (!a.subdomains || !b.subdomains ? !!a.subdomains - !!b.subdomains : grants_origin_compare(a.subdomains, b.subdomains));
    }
    case FETCH_TARGET_REF_SCHEME: {
        return slice_compare(a.scheme, b.scheme);
    }
    case FETCH_TARGET_REF_LOCAL_NETWORK: {
        return (a.local_network.loopback > b.local_network.loopback) - (a.local_network.loopback < b.local_network.loopback);
    }
    default:
        return 0;
    }
}
struct windows_path windows_path_clone(const struct windows_path *x) {
    struct windows_path copy = *x;
    copy.parts = slice_list_clone(copy.parts);
    return copy;
}
bool windows_path_equal(const struct windows_path *a, const struct windows_path *b) {
    return a->drive == b->drive && slice_list_equal(a->parts, b->parts);
}
int windows_path_compare(const struct windows_path *a, const struct windows_path *b) {
    int order = (a->drive > b->drive) - (a->drive < b->drive);
    return order ? order : slice_list_compare(a->parts, b->parts);
}
struct presence_option presence_option_clone(struct presence_option x) {
    struct presence_option copy = x;
    if (copy.some) copy.value = presence_clone(&copy.value);
    return copy;
}
bool presence_option_equal(struct presence_option a, struct presence_option b) {
    return a.some == b.some && (!a.some || presence_equal(&a.value, &b.value));
}
int presence_option_compare(struct presence_option a, struct presence_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return presence_compare(&a.value, &b.value);
}
struct fetch_target_ref_option fetch_target_ref_option_clone(struct fetch_target_ref_option x) {
    return x;
}
bool fetch_target_ref_option_equal(struct fetch_target_ref_option a, struct fetch_target_ref_option b) {
    return a.some == b.some && (!a.some || fetch_target_ref_equal(a.value, b.value));
}
int fetch_target_ref_option_compare(struct fetch_target_ref_option a, struct fetch_target_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fetch_target_ref_compare(a.value, b.value);
}
struct http_method_set_option http_method_set_option_clone(struct http_method_set_option x) {
    struct http_method_set_option copy = x;
    if (copy.some) copy.value = http_method_set_clone(copy.value);
    return copy;
}
bool http_method_set_option_equal(struct http_method_set_option a, struct http_method_set_option b) {
    return a.some == b.some && (!a.some || http_method_set_equal(a.value, b.value));
}
int http_method_set_option_compare(struct http_method_set_option a, struct http_method_set_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return http_method_set_compare(a.value, b.value);
}
struct fetch_target_ref_http_method_set_option_pair fetch_target_ref_http_method_set_option_pair_clone(const struct fetch_target_ref_http_method_set_option_pair *x) {
    struct fetch_target_ref_http_method_set_option_pair copy = *x;
    copy.second = http_method_set_option_clone(copy.second);
    return copy;
}
bool fetch_target_ref_http_method_set_option_pair_equal(const struct fetch_target_ref_http_method_set_option_pair *a, const struct fetch_target_ref_http_method_set_option_pair *b) {
    return fetch_target_ref_equal(a->first, b->first) && http_method_set_option_equal(a->second, b->second);
}
int fetch_target_ref_http_method_set_option_pair_compare(const struct fetch_target_ref_http_method_set_option_pair *a, const struct fetch_target_ref_http_method_set_option_pair *b) {
    int order = fetch_target_ref_compare(a->first, b->first);
    return order ? order : http_method_set_option_compare(a->second, b->second);
}
struct fetch_target_ref_http_method_set_option_pair_option fetch_target_ref_http_method_set_option_pair_option_clone(struct fetch_target_ref_http_method_set_option_pair_option x) {
    struct fetch_target_ref_http_method_set_option_pair_option copy = x;
    if (copy.some) copy.value = fetch_target_ref_http_method_set_option_pair_clone(&copy.value);
    return copy;
}
bool fetch_target_ref_http_method_set_option_pair_option_equal(struct fetch_target_ref_http_method_set_option_pair_option a, struct fetch_target_ref_http_method_set_option_pair_option b) {
    return a.some == b.some && (!a.some || fetch_target_ref_http_method_set_option_pair_equal(&a.value, &b.value));
}
int fetch_target_ref_http_method_set_option_pair_option_compare(struct fetch_target_ref_http_method_set_option_pair_option a, struct fetch_target_ref_http_method_set_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return fetch_target_ref_http_method_set_option_pair_compare(&a.value, &b.value);
}
struct http_method_x7 http_method_x7_clone(const struct http_method_x7 *x) {
    return *x;
}
bool http_method_x7_equal(const struct http_method_x7 *a, const struct http_method_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int http_method_x7_compare(const struct http_method_x7 *a, const struct http_method_x7 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct http_method_option http_method_option_clone(struct http_method_option x) {
    return x;
}
bool http_method_option_equal(struct http_method_option a, struct http_method_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int http_method_option_compare(struct http_method_option a, struct http_method_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grant_ref_list grant_ref_list_clone(struct grant_ref_list x) {
    struct grant_ref_list copy = COPY(x);
    return copy;
}
bool grant_ref_list_equal(struct grant_ref_list a, struct grant_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && grant_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int grant_ref_list_compare(struct grant_ref_list a, struct grant_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : grant_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_prefix_option path_prefix_option_clone(struct path_prefix_option x) {
    struct path_prefix_option copy = x;
    if (copy.some) copy.value = path_prefix_clone(&copy.value);
    return copy;
}
bool path_prefix_option_equal(struct path_prefix_option a, struct path_prefix_option b) {
    return a.some == b.some && (!a.some || path_prefix_equal(&a.value, &b.value));
}
int path_prefix_option_compare(struct path_prefix_option a, struct path_prefix_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return path_prefix_compare(&a.value, &b.value);
}
struct presence_policy_x4 presence_policy_x4_clone(const struct presence_policy_x4 *x) {
    return *x;
}
bool presence_policy_x4_equal(const struct presence_policy_x4 *a, const struct presence_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(a->at[i] == b->at[i])) return false;
    return true;
}
int presence_policy_x4_compare(const struct presence_policy_x4 *a, const struct presence_policy_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = (a->at[i] > b->at[i]) - (a->at[i] < b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct presence_policy_option presence_policy_option_clone(struct presence_policy_option x) {
    return x;
}
bool presence_policy_option_equal(struct presence_policy_option a, struct presence_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int presence_policy_option_compare(struct presence_policy_option a, struct presence_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct grants_origin_option grants_origin_option_clone(struct grants_origin_option x) {
    return x;
}
bool grants_origin_option_equal(struct grants_origin_option a, struct grants_origin_option b) {
    return a.some == b.some && (!a.some || grants_origin_equal(&a.value, &b.value));
}
int grants_origin_option_compare(struct grants_origin_option a, struct grants_origin_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return grants_origin_compare(&a.value, &b.value);
}
struct slice_path_prefix_list_map slice_path_prefix_list_map_clone(struct slice_path_prefix_list_map x) {
    struct slice_path_prefix_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = path_prefix_list_clone(item->value);
    }
    return copy;
}
bool slice_path_prefix_list_map_equal(struct slice_path_prefix_list_map a, struct slice_path_prefix_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && path_prefix_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_path_prefix_list_map_compare(struct slice_path_prefix_list_map a, struct slice_path_prefix_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = path_prefix_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_prefix_list path_prefix_list_clone(struct path_prefix_list x) {
    struct path_prefix_list copy = COPY(x);
    EACH (item, copy) *item = path_prefix_clone(item);
    return copy;
}
bool path_prefix_list_equal(struct path_prefix_list a, struct path_prefix_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_prefix_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_prefix_list_compare(struct path_prefix_list a, struct path_prefix_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_prefix_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_grants_origin_list_map slice_grants_origin_list_map_clone(struct slice_grants_origin_list_map x) {
    struct slice_grants_origin_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = grants_origin_list_clone(item->value);
    }
    return copy;
}
bool slice_grants_origin_list_map_equal(struct slice_grants_origin_list_map a, struct slice_grants_origin_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && grants_origin_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_grants_origin_list_map_compare(struct slice_grants_origin_list_map a, struct slice_grants_origin_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = grants_origin_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct grants_origin_list grants_origin_list_clone(struct grants_origin_list x) {
    struct grants_origin_list copy = COPY(x);
    return copy;
}
bool grants_origin_list_equal(struct grants_origin_list a, struct grants_origin_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(grants_origin_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int grants_origin_list_compare(struct grants_origin_list a, struct grants_origin_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = grants_origin_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct http_method_list http_method_list_clone(struct http_method_list x) {
    struct http_method_list copy = COPY(x);
    return copy;
}
bool http_method_list_equal(struct http_method_list a, struct http_method_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int http_method_list_compare(struct http_method_list a, struct http_method_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct presence_policy_list presence_policy_list_clone(struct presence_policy_list x) {
    struct presence_policy_list copy = COPY(x);
    return copy;
}
bool presence_policy_list_equal(struct presence_policy_list a, struct presence_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int presence_policy_list_compare(struct presence_policy_list a, struct presence_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int grant_order(const void *a, const void *b) {
    return grant_compare(&(*(const struct grant *)a), &(*(const struct grant *)b));
}
int http_method_order(const void *a, const void *b) {
    return ((*(const enum http_method *)a) > (*(const enum http_method *)b)) - ((*(const enum http_method *)a) < (*(const enum http_method *)b));
}
int runner_entitlement_order(const void *a, const void *b) {
    return runner_entitlement_compare(&(*(const struct runner_entitlement *)a), &(*(const struct runner_entitlement *)b));
}
