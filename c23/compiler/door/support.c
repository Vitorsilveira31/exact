// Copies, equality and order of the types of door.h.
#include "door.h"

struct handle_id handle_id_clone(struct handle_id x) {
    return x;
}
bool handle_id_equal(struct handle_id a, struct handle_id b) {
    return a.value == b.value;
}
int handle_id_compare(struct handle_id a, struct handle_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct shared_handle_record shared_handle_record_clone(const struct shared_handle_record *x) {
    return *x;
}
bool shared_handle_record_equal(const struct shared_handle_record *a, const struct shared_handle_record *b) {
    return handle_id_equal(a->id, b->id) && slice_equal(a->kind, b->kind) && slice_equal(a->package_id, b->package_id) && slice_equal(a->provider, b->provider) && a->binding == b->binding && a->session_id == b->session_id && a->generation == b->generation && a->ref_count == b->ref_count;
}
int shared_handle_record_compare(const struct shared_handle_record *a, const struct shared_handle_record *b) {
    int order = handle_id_compare(a->id, b->id);
    if (!order) order = slice_compare(a->kind, b->kind);
    if (!order) order = slice_compare(a->package_id, b->package_id);
    if (!order) order = slice_compare(a->provider, b->provider);
    if (!order) order = (a->binding > b->binding) - (a->binding < b->binding);
    if (!order) order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : (a->ref_count > b->ref_count) - (a->ref_count < b->ref_count);
}
struct handle_id_shared_handle_record_map handle_id_shared_handle_record_map_clone(struct handle_id_shared_handle_record_map x) {
    struct handle_id_shared_handle_record_map copy = COPY(x);
    return copy;
}
bool handle_id_shared_handle_record_map_equal(struct handle_id_shared_handle_record_map a, struct handle_id_shared_handle_record_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(handle_id_equal(a.at[i].key, b.at[i].key) && shared_handle_record_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int handle_id_shared_handle_record_map_compare(struct handle_id_shared_handle_record_map a, struct handle_id_shared_handle_record_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = handle_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = shared_handle_record_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct handle_id_list handle_id_list_clone(struct handle_id_list x) {
    struct handle_id_list copy = COPY(x);
    return copy;
}
bool handle_id_list_equal(struct handle_id_list a, struct handle_id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(handle_id_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int handle_id_list_compare(struct handle_id_list a, struct handle_id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = handle_id_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct handle_table handle_table_clone(const struct handle_table *x) {
    struct handle_table copy = *x;
    copy.handles = handle_id_shared_handle_record_map_clone(copy.handles);
    copy.released_order = handle_id_list_clone(copy.released_order);
    return copy;
}
bool handle_table_equal(const struct handle_table *a, const struct handle_table *b) {
    return a->next_id == b->next_id && handle_id_shared_handle_record_map_equal(a->handles, b->handles) && handle_id_list_equal(a->released_order, b->released_order);
}
int handle_table_compare(const struct handle_table *a, const struct handle_table *b) {
    int order = (a->next_id > b->next_id) - (a->next_id < b->next_id);
    if (!order) order = handle_id_shared_handle_record_map_compare(a->handles, b->handles);
    return order ? order : handle_id_list_compare(a->released_order, b->released_order);
}
struct lease_id lease_id_clone(struct lease_id x) {
    return x;
}
bool lease_id_equal(struct lease_id a, struct lease_id b) {
    return a.value == b.value;
}
int lease_id_compare(struct lease_id a, struct lease_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct waiter_id waiter_id_clone(struct waiter_id x) {
    return x;
}
bool waiter_id_equal(struct waiter_id a, struct waiter_id b) {
    return a.value == b.value;
}
int waiter_id_compare(struct waiter_id a, struct waiter_id b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct lease_admission lease_admission_clone(const struct lease_admission *x) {
    return *x;
}
bool lease_admission_equal(const struct lease_admission *a, const struct lease_admission *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LEASE_ADMISSION_ACQUIRED:
        return lease_id_equal(a->acquired, b->acquired);
    case LEASE_ADMISSION_INHERITED:
        return lease_id_equal(a->inherited, b->inherited);
    case LEASE_ADMISSION_QUEUED:
        return waiter_id_equal(a->queued, b->queued);
    default:
        return true;
    }
}
int lease_admission_compare(const struct lease_admission *a, const struct lease_admission *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LEASE_ADMISSION_ACQUIRED: {
        return lease_id_compare(a->acquired, b->acquired);
    }
    case LEASE_ADMISSION_INHERITED: {
        return lease_id_compare(a->inherited, b->inherited);
    }
    case LEASE_ADMISSION_QUEUED: {
        return waiter_id_compare(a->queued, b->queued);
    }
    default:
        return 0;
    }
}
struct host_coordinator_registry host_coordinator_registry_clone(const struct host_coordinator_registry *x) {
    struct host_coordinator_registry copy = *x;
    copy.policies = resource_key_coordinator_policy_map_clone(copy.policies);
    copy.holders = resource_key_u64_set_map_clone(copy.holders);
    return copy;
}
bool host_coordinator_registry_equal(const struct host_coordinator_registry *a, const struct host_coordinator_registry *b) {
    return resource_key_coordinator_policy_map_equal(a->policies, b->policies) && resource_key_u64_set_map_equal(a->holders, b->holders);
}
int host_coordinator_registry_compare(const struct host_coordinator_registry *a, const struct host_coordinator_registry *b) {
    int order = resource_key_coordinator_policy_map_compare(a->policies, b->policies);
    return order ? order : resource_key_u64_set_map_compare(a->holders, b->holders);
}
struct lease_record lease_record_clone(const struct lease_record *x) {
    struct lease_record copy = *x;
    copy.resources = resource_key_shared_list_clone(copy.resources);
    copy.allowed_reentrant_ops = SHARE(copy.allowed_reentrant_ops);
    return copy;
}
bool lease_record_equal(const struct lease_record *a, const struct lease_record *b) {
    return lease_id_equal(a->id, b->id) && a->session_id == b->session_id && a->request_id == b->request_id && resource_key_shared_list_equal(a->resources, b->resources) && a->retain_across_callbacks == b->retain_across_callbacks && (a->allowed_reentrant_ops == b->allowed_reentrant_ops || (a->allowed_reentrant_ops && b->allowed_reentrant_ops && slice_set_equal((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops)))) && a->depth == b->depth;
}
int lease_record_compare(const struct lease_record *a, const struct lease_record *b) {
    int order = lease_id_compare(a->id, b->id);
    if (!order) order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->request_id > b->request_id) - (a->request_id < b->request_id);
    if (!order) order = resource_key_shared_list_compare(a->resources, b->resources);
    if (!order) order = (a->retain_across_callbacks > b->retain_across_callbacks) - (a->retain_across_callbacks < b->retain_across_callbacks);
    if (!order) order = (!a->allowed_reentrant_ops || !b->allowed_reentrant_ops ? !!a->allowed_reentrant_ops - !!b->allowed_reentrant_ops : slice_set_compare((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops)));
    return order ? order : (a->depth > b->depth) - (a->depth < b->depth);
}
struct waiter_record waiter_record_clone(const struct waiter_record *x) {
    struct waiter_record copy = *x;
    copy.resources = resource_key_shared_list_clone(copy.resources);
    copy.allowed_reentrant_ops = SHARE(copy.allowed_reentrant_ops);
    return copy;
}
bool waiter_record_equal(const struct waiter_record *a, const struct waiter_record *b) {
    return waiter_id_equal(a->waiter_id, b->waiter_id) && a->session_id == b->session_id && a->request_id == b->request_id && resource_key_shared_list_equal(a->resources, b->resources) && a->retain_across_callbacks == b->retain_across_callbacks && (a->allowed_reentrant_ops == b->allowed_reentrant_ops || (a->allowed_reentrant_ops && b->allowed_reentrant_ops && slice_set_equal((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops))));
}
int waiter_record_compare(const struct waiter_record *a, const struct waiter_record *b) {
    int order = waiter_id_compare(a->waiter_id, b->waiter_id);
    if (!order) order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->request_id > b->request_id) - (a->request_id < b->request_id);
    if (!order) order = resource_key_shared_list_compare(a->resources, b->resources);
    if (!order) order = (a->retain_across_callbacks > b->retain_across_callbacks) - (a->retain_across_callbacks < b->retain_across_callbacks);
    return order ? order : (!a->allowed_reentrant_ops || !b->allowed_reentrant_ops ? !!a->allowed_reentrant_ops - !!b->allowed_reentrant_ops : slice_set_compare((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops)));
}
struct lease_id_lease_record_map lease_id_lease_record_map_clone(struct lease_id_lease_record_map x) {
    struct lease_id_lease_record_map copy = COPY(x);
    EACH (item, copy) {
        item->value = lease_record_clone(&item->value);
    }
    return copy;
}
bool lease_id_lease_record_map_equal(struct lease_id_lease_record_map a, struct lease_id_lease_record_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lease_id_equal(a.at[i].key, b.at[i].key) && lease_record_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int lease_id_lease_record_map_compare(struct lease_id_lease_record_map a, struct lease_id_lease_record_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lease_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = lease_record_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct resource_key_shared_lease_id_map resource_key_shared_lease_id_map_clone(struct resource_key_shared_lease_id_map x) {
    struct resource_key_shared_lease_id_map copy = COPY(x);
    EACH (item, copy) {
        item->key = SHARE(item->key);
    }
    return copy;
}
bool resource_key_shared_lease_id_map_equal(struct resource_key_shared_lease_id_map a, struct resource_key_shared_lease_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i].key == b.at[i].key || (a.at[i].key && b.at[i].key && resource_key_equal(a.at[i].key, b.at[i].key))) && lease_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int resource_key_shared_lease_id_map_compare(struct resource_key_shared_lease_id_map a, struct resource_key_shared_lease_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i].key || !b.at[i].key ? !!a.at[i].key - !!b.at[i].key : resource_key_compare(a.at[i].key, b.at[i].key));
        if (!order) order = lease_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct waiter_record_list waiter_record_list_clone(struct waiter_record_list x) {
    struct waiter_record_list copy = COPY(x);
    EACH (item, copy) *item = waiter_record_clone(item);
    return copy;
}
bool waiter_record_list_equal(struct waiter_record_list a, struct waiter_record_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(waiter_record_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int waiter_record_list_compare(struct waiter_record_list a, struct waiter_record_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = waiter_record_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lease_manager lease_manager_clone(const struct lease_manager *x) {
    struct lease_manager copy = *x;
    copy.active = lease_id_lease_record_map_clone(copy.active);
    copy.resource_owner = resource_key_shared_lease_id_map_clone(copy.resource_owner);
    copy.resource_epoch = resource_key_shared_u64_map_clone(copy.resource_epoch);
    copy.queue = waiter_record_list_clone(copy.queue);
    copy.cancelled_requests = u64_set_clone(copy.cancelled_requests);
    return copy;
}
bool lease_manager_equal(const struct lease_manager *a, const struct lease_manager *b) {
    return a->next_lease == b->next_lease && a->next_waiter == b->next_waiter && lease_id_lease_record_map_equal(a->active, b->active) && resource_key_shared_lease_id_map_equal(a->resource_owner, b->resource_owner) && resource_key_shared_u64_map_equal(a->resource_epoch, b->resource_epoch) && waiter_record_list_equal(a->queue, b->queue) && u64_set_equal(a->cancelled_requests, b->cancelled_requests);
}
int lease_manager_compare(const struct lease_manager *a, const struct lease_manager *b) {
    int order = (a->next_lease > b->next_lease) - (a->next_lease < b->next_lease);
    if (!order) order = (a->next_waiter > b->next_waiter) - (a->next_waiter < b->next_waiter);
    if (!order) order = lease_id_lease_record_map_compare(a->active, b->active);
    if (!order) order = resource_key_shared_lease_id_map_compare(a->resource_owner, b->resource_owner);
    if (!order) order = resource_key_shared_u64_map_compare(a->resource_epoch, b->resource_epoch);
    if (!order) order = waiter_record_list_compare(a->queue, b->queue);
    return order ? order : u64_set_compare(a->cancelled_requests, b->cancelled_requests);
}
struct lease_id_option lease_id_option_clone(struct lease_id_option x) {
    return x;
}
bool lease_id_option_equal(struct lease_id_option a, struct lease_id_option b) {
    return a.some == b.some && (!a.some || lease_id_equal(a.value, b.value));
}
int lease_id_option_compare(struct lease_id_option a, struct lease_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lease_id_compare(a.value, b.value);
}
struct call_context call_context_clone(const struct call_context *x) {
    return *x;
}
bool call_context_equal(const struct call_context *a, const struct call_context *b) {
    return a->session_id == b->session_id && a->generation == b->generation && a->owner == b->owner && a->request_id == b->request_id && a->origin == b->origin && a->user_activation == b->user_activation && a->foreground == b->foreground && lease_id_option_equal(a->parent_lease, b->parent_lease) && u64_option_equal(a->presentation_id, b->presentation_id);
}
int call_context_compare(const struct call_context *a, const struct call_context *b) {
    int order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->owner > b->owner) - (a->owner < b->owner);
    if (!order) order = (a->request_id > b->request_id) - (a->request_id < b->request_id);
    if (!order) order = (a->origin > b->origin) - (a->origin < b->origin);
    if (!order) order = (a->user_activation > b->user_activation) - (a->user_activation < b->user_activation);
    if (!order) order = (a->foreground > b->foreground) - (a->foreground < b->foreground);
    if (!order) order = lease_id_option_compare(a->parent_lease, b->parent_lease);
    return order ? order : u64_option_compare(a->presentation_id, b->presentation_id);
}
struct callback_authority callback_authority_clone(const struct callback_authority *x) {
    return *x;
}
bool callback_authority_equal(const struct callback_authority *a, const struct callback_authority *b) {
    return a->session_id == b->session_id && a->generation == b->generation && a->owner == b->owner && a->request_id == b->request_id && lease_id_option_equal(a->lease_id, b->lease_id);
}
int callback_authority_compare(const struct callback_authority *a, const struct callback_authority *b) {
    int order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->owner > b->owner) - (a->owner < b->owner);
    if (!order) order = (a->request_id > b->request_id) - (a->request_id < b->request_id);
    return order ? order : lease_id_option_compare(a->lease_id, b->lease_id);
}
struct door_error door_error_clone(const struct door_error *x) {
    return *x;
}
bool door_error_equal(const struct door_error *a, const struct door_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DOOR_ERROR_DECLARED_REFUSAL:
        return slice_equal(a->declared_refusal.package_id, b->declared_refusal.package_id) && slice_equal(a->declared_refusal.reason, b->declared_refusal.reason);
    case DOOR_ERROR_UNLINKED:
        return slice_equal(a->unlinked.package_id, b->unlinked.package_id) && slice_equal(a->unlinked.slice, b->unlinked.slice);
    case DOOR_ERROR_GRANT_DENIED:
        return slice_equal(a->grant_denied.capability, b->grant_denied.capability);
    case DOOR_ERROR_PROGRAM_DENIED:
        return slice_equal(a->program_denied.capability, b->program_denied.capability) && slice_equal(a->program_denied.program, b->program_denied.program);
    case DOOR_ERROR_PATH_SCOPE_DENIED:
        return slice_equal(a->path_scope_denied.capability, b->path_scope_denied.capability) && slice_equal(a->path_scope_denied.path, b->path_scope_denied.path);
    case DOOR_ERROR_URL_SCOPE_DENIED:
        return slice_equal(a->url_scope_denied.capability, b->url_scope_denied.capability) && slice_equal(a->url_scope_denied.url, b->url_scope_denied.url);
    case DOOR_ERROR_USER_ACTIVATION_REQUIRED:
        return slice_equal(a->user_activation_required.operation, b->user_activation_required.operation);
    case DOOR_ERROR_FOREGROUND_REQUIRED:
        return slice_equal(a->foreground_required.operation, b->foreground_required.operation);
    case DOOR_ERROR_INVALID_ARGUMENT:
        return slice_equal(a->invalid_argument.field, b->invalid_argument.field) && slice_equal(a->invalid_argument.reason, b->invalid_argument.reason);
    case DOOR_ERROR_BUSY:
        return slice_equal(a->busy.resource, b->busy.resource);
    case DOOR_ERROR_LEASE_PENDING:
        return a->lease_pending.request_id == b->lease_pending.request_id;
    case DOOR_ERROR_STALE_LEASE:
        return a->stale_lease.lease_id == b->stale_lease.lease_id;
    case DOOR_ERROR_REENTRANCY_ERROR:
        return slice_equal(a->reentrancy_error.reason, b->reentrancy_error.reason);
    case DOOR_ERROR_CANCELLED:
        return a->cancelled.request_id == b->cancelled.request_id;
    case DOOR_ERROR_OVERFLOW_ERROR:
        return a->overflow_error.capacity == b->overflow_error.capacity;
    case DOOR_ERROR_COMMIT_REFUSED:
        return slice_equal(a->commit_refused.cause, b->commit_refused.cause);
    case DOOR_ERROR_HANDLE_MISMATCH:
        return slice_equal(a->handle_mismatch.reason, b->handle_mismatch.reason);
    case DOOR_ERROR_SESSION_DESTROYED:
        return a->session_destroyed.session_id == b->session_destroyed.session_id;
    case DOOR_ERROR_SYNC_MAIN_CALL_REFUSED:
        return slice_equal(a->sync_main_call_refused.operation, b->sync_main_call_refused.operation);
    case DOOR_ERROR_PROVIDER_FALLBACK_REFUSED:
        return slice_equal(a->provider_fallback_refused.package_id, b->provider_fallback_refused.package_id) && slice_equal(a->provider_fallback_refused.reason, b->provider_fallback_refused.reason);
    case DOOR_ERROR_CALLBACK_STALE:
        return callback_authority_equal(&a->callback_stale.authority, &b->callback_stale.authority);
    case DOOR_ERROR_DUPLICATE_RESOLUTION:
        return a->duplicate_resolution.request_id == b->duplicate_resolution.request_id;
    case DOOR_ERROR_PROTOCOL_VIOLATION:
        return slice_equal(a->protocol_violation.code, b->protocol_violation.code) && slice_equal(a->protocol_violation.package_id, b->protocol_violation.package_id) && slice_equal(a->protocol_violation.operation, b->protocol_violation.operation) && slice_equal(a->protocol_violation.predicate, b->protocol_violation.predicate) && slice_equal(a->protocol_violation.reason, b->protocol_violation.reason);
    case DOOR_ERROR_CUSTOM:
        return slice_equal(a->custom.code, b->custom.code) && slice_equal(a->custom.message, b->custom.message);
    default:
        return true;
    }
}
int door_error_compare(const struct door_error *a, const struct door_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DOOR_ERROR_DECLARED_REFUSAL: {
        int order = slice_compare(a->declared_refusal.package_id, b->declared_refusal.package_id);
        return order ? order : slice_compare(a->declared_refusal.reason, b->declared_refusal.reason);
    }
    case DOOR_ERROR_UNLINKED: {
        int order = slice_compare(a->unlinked.package_id, b->unlinked.package_id);
        return order ? order : slice_compare(a->unlinked.slice, b->unlinked.slice);
    }
    case DOOR_ERROR_GRANT_DENIED: {
        return slice_compare(a->grant_denied.capability, b->grant_denied.capability);
    }
    case DOOR_ERROR_PROGRAM_DENIED: {
        int order = slice_compare(a->program_denied.capability, b->program_denied.capability);
        return order ? order : slice_compare(a->program_denied.program, b->program_denied.program);
    }
    case DOOR_ERROR_PATH_SCOPE_DENIED: {
        int order = slice_compare(a->path_scope_denied.capability, b->path_scope_denied.capability);
        return order ? order : slice_compare(a->path_scope_denied.path, b->path_scope_denied.path);
    }
    case DOOR_ERROR_URL_SCOPE_DENIED: {
        int order = slice_compare(a->url_scope_denied.capability, b->url_scope_denied.capability);
        return order ? order : slice_compare(a->url_scope_denied.url, b->url_scope_denied.url);
    }
    case DOOR_ERROR_USER_ACTIVATION_REQUIRED: {
        return slice_compare(a->user_activation_required.operation, b->user_activation_required.operation);
    }
    case DOOR_ERROR_FOREGROUND_REQUIRED: {
        return slice_compare(a->foreground_required.operation, b->foreground_required.operation);
    }
    case DOOR_ERROR_INVALID_ARGUMENT: {
        int order = slice_compare(a->invalid_argument.field, b->invalid_argument.field);
        return order ? order : slice_compare(a->invalid_argument.reason, b->invalid_argument.reason);
    }
    case DOOR_ERROR_BUSY: {
        return slice_compare(a->busy.resource, b->busy.resource);
    }
    case DOOR_ERROR_LEASE_PENDING: {
        return (a->lease_pending.request_id > b->lease_pending.request_id) - (a->lease_pending.request_id < b->lease_pending.request_id);
    }
    case DOOR_ERROR_STALE_LEASE: {
        return (a->stale_lease.lease_id > b->stale_lease.lease_id) - (a->stale_lease.lease_id < b->stale_lease.lease_id);
    }
    case DOOR_ERROR_REENTRANCY_ERROR: {
        return slice_compare(a->reentrancy_error.reason, b->reentrancy_error.reason);
    }
    case DOOR_ERROR_CANCELLED: {
        return (a->cancelled.request_id > b->cancelled.request_id) - (a->cancelled.request_id < b->cancelled.request_id);
    }
    case DOOR_ERROR_OVERFLOW_ERROR: {
        return (a->overflow_error.capacity > b->overflow_error.capacity) - (a->overflow_error.capacity < b->overflow_error.capacity);
    }
    case DOOR_ERROR_COMMIT_REFUSED: {
        return slice_compare(a->commit_refused.cause, b->commit_refused.cause);
    }
    case DOOR_ERROR_HANDLE_MISMATCH: {
        return slice_compare(a->handle_mismatch.reason, b->handle_mismatch.reason);
    }
    case DOOR_ERROR_SESSION_DESTROYED: {
        return (a->session_destroyed.session_id > b->session_destroyed.session_id) - (a->session_destroyed.session_id < b->session_destroyed.session_id);
    }
    case DOOR_ERROR_SYNC_MAIN_CALL_REFUSED: {
        return slice_compare(a->sync_main_call_refused.operation, b->sync_main_call_refused.operation);
    }
    case DOOR_ERROR_PROVIDER_FALLBACK_REFUSED: {
        int order = slice_compare(a->provider_fallback_refused.package_id, b->provider_fallback_refused.package_id);
        return order ? order : slice_compare(a->provider_fallback_refused.reason, b->provider_fallback_refused.reason);
    }
    case DOOR_ERROR_CALLBACK_STALE: {
        return callback_authority_compare(&a->callback_stale.authority, &b->callback_stale.authority);
    }
    case DOOR_ERROR_DUPLICATE_RESOLUTION: {
        return (a->duplicate_resolution.request_id > b->duplicate_resolution.request_id) - (a->duplicate_resolution.request_id < b->duplicate_resolution.request_id);
    }
    case DOOR_ERROR_PROTOCOL_VIOLATION: {
        int order = slice_compare(a->protocol_violation.code, b->protocol_violation.code);
        if (!order) order = slice_compare(a->protocol_violation.package_id, b->protocol_violation.package_id);
        if (!order) order = slice_compare(a->protocol_violation.operation, b->protocol_violation.operation);
        if (!order) order = slice_compare(a->protocol_violation.predicate, b->protocol_violation.predicate);
        return order ? order : slice_compare(a->protocol_violation.reason, b->protocol_violation.reason);
    }
    case DOOR_ERROR_CUSTOM: {
        int order = slice_compare(a->custom.code, b->custom.code);
        return order ? order : slice_compare(a->custom.message, b->custom.message);
    }
    default:
        return 0;
    }
}
struct door_trace_event door_trace_event_clone(const struct door_trace_event *x) {
    return *x;
}
bool door_trace_event_equal(const struct door_trace_event *a, const struct door_trace_event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DOOR_TRACE_EVENT_CALL_ADMITTED:
        return a->call_admitted.request_id == b->call_admitted.request_id && slice_equal(a->call_admitted.package_id, b->call_admitted.package_id) && slice_equal(a->call_admitted.operation, b->call_admitted.operation) && a->call_admitted.binding == b->call_admitted.binding && a->call_admitted.inherited_lease == b->call_admitted.inherited_lease;
    case DOOR_TRACE_EVENT_CALL_REFUSED:
        return a->call_refused.request_id == b->call_refused.request_id && slice_equal(a->call_refused.package_id, b->call_refused.package_id) && slice_equal(a->call_refused.operation, b->call_refused.operation) && slice_equal(a->call_refused.error, b->call_refused.error);
    case DOOR_TRACE_EVENT_CALL_COMPLETED:
        return a->call_completed.request_id == b->call_completed.request_id && slice_equal(a->call_completed.package_id, b->call_completed.package_id) && slice_equal(a->call_completed.operation, b->call_completed.operation);
    case DOOR_TRACE_EVENT_CALL_CANCELLED:
        return a->call_cancelled.request_id == b->call_cancelled.request_id;
    case DOOR_TRACE_EVENT_CALLBACK_INVOKED:
        return callback_authority_equal(&a->callback_invoked.authority, &b->callback_invoked.authority) && slice_equal(a->callback_invoked.callback_name, b->callback_invoked.callback_name);
    case DOOR_TRACE_EVENT_CALLBACK_DROPPED_STALE:
        return callback_authority_equal(&a->callback_dropped_stale.authority, &b->callback_dropped_stale.authority) && slice_equal(a->callback_dropped_stale.callback_name, b->callback_dropped_stale.callback_name);
    case DOOR_TRACE_EVENT_PUBLISHED:
        return slice_equal(a->published.package_id, b->published.package_id) && slice_equal(a->published.name, b->published.name);
    case DOOR_TRACE_EVENT_VIEW_COMMAND_RECORDED:
        return a->view_command_recorded.command_seq == b->view_command_recorded.command_seq && slice_equal(a->view_command_recorded.command_name, b->view_command_recorded.command_name);
    case DOOR_TRACE_EVENT_VIEW_COMMAND_DELIVERED:
        return a->view_command_delivered.command_seq == b->view_command_delivered.command_seq && slice_equal(a->view_command_delivered.command_name, b->view_command_delivered.command_name);
    case DOOR_TRACE_EVENT_VIEW_COMMAND_DISCARDED:
        return a->view_command_discarded.command_seq == b->view_command_discarded.command_seq && slice_equal(a->view_command_discarded.command_name, b->view_command_discarded.command_name);
    case DOOR_TRACE_EVENT_DURABLE_ISSUED:
        return a->durable_issued.operation_id == b->durable_issued.operation_id && slice_equal(a->durable_issued.idempotency_key, b->durable_issued.idempotency_key) && a->durable_issued.recovery == b->durable_issued.recovery;
    case DOOR_TRACE_EVENT_DURABLE_SETTLED:
        return a->durable_settled.operation_id == b->durable_settled.operation_id && a->durable_settled.ok == b->durable_settled.ok;
    case DOOR_TRACE_EVENT_ACTIVATION_DEFERRED_PREWARM:
        return slice_equal(a->activation_deferred_prewarm.package_id, b->activation_deferred_prewarm.package_id) && slice_equal(a->activation_deferred_prewarm.root_id, b->activation_deferred_prewarm.root_id);
    case DOOR_TRACE_EVENT_ACTIVATION_STARTED:
        return slice_equal(a->activation_started.package_id, b->activation_started.package_id) && slice_equal(a->activation_started.root_id, b->activation_started.root_id);
    case DOOR_TRACE_EVENT_BUSY_STARTED:
        return a->busy_started.token == b->busy_started.token && slice_equal(a->busy_started.label, b->busy_started.label);
    case DOOR_TRACE_EVENT_BUSY_ENDED:
        return a->busy_ended.token == b->busy_ended.token;
    case DOOR_TRACE_EVENT_SESSION_DESTROYED:
        return a->session_destroyed.session_id == b->session_destroyed.session_id;
    default:
        return true;
    }
}
int door_trace_event_compare(const struct door_trace_event *a, const struct door_trace_event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DOOR_TRACE_EVENT_CALL_ADMITTED: {
        int order = (a->call_admitted.request_id > b->call_admitted.request_id) - (a->call_admitted.request_id < b->call_admitted.request_id);
        if (!order) order = slice_compare(a->call_admitted.package_id, b->call_admitted.package_id);
        if (!order) order = slice_compare(a->call_admitted.operation, b->call_admitted.operation);
        if (!order) order = (a->call_admitted.binding > b->call_admitted.binding) - (a->call_admitted.binding < b->call_admitted.binding);
        return order ? order : (a->call_admitted.inherited_lease > b->call_admitted.inherited_lease) - (a->call_admitted.inherited_lease < b->call_admitted.inherited_lease);
    }
    case DOOR_TRACE_EVENT_CALL_REFUSED: {
        int order = (a->call_refused.request_id > b->call_refused.request_id) - (a->call_refused.request_id < b->call_refused.request_id);
        if (!order) order = slice_compare(a->call_refused.package_id, b->call_refused.package_id);
        if (!order) order = slice_compare(a->call_refused.operation, b->call_refused.operation);
        return order ? order : slice_compare(a->call_refused.error, b->call_refused.error);
    }
    case DOOR_TRACE_EVENT_CALL_COMPLETED: {
        int order = (a->call_completed.request_id > b->call_completed.request_id) - (a->call_completed.request_id < b->call_completed.request_id);
        if (!order) order = slice_compare(a->call_completed.package_id, b->call_completed.package_id);
        return order ? order : slice_compare(a->call_completed.operation, b->call_completed.operation);
    }
    case DOOR_TRACE_EVENT_CALL_CANCELLED: {
        return (a->call_cancelled.request_id > b->call_cancelled.request_id) - (a->call_cancelled.request_id < b->call_cancelled.request_id);
    }
    case DOOR_TRACE_EVENT_CALLBACK_INVOKED: {
        int order = callback_authority_compare(&a->callback_invoked.authority, &b->callback_invoked.authority);
        return order ? order : slice_compare(a->callback_invoked.callback_name, b->callback_invoked.callback_name);
    }
    case DOOR_TRACE_EVENT_CALLBACK_DROPPED_STALE: {
        int order = callback_authority_compare(&a->callback_dropped_stale.authority, &b->callback_dropped_stale.authority);
        return order ? order : slice_compare(a->callback_dropped_stale.callback_name, b->callback_dropped_stale.callback_name);
    }
    case DOOR_TRACE_EVENT_PUBLISHED: {
        int order = slice_compare(a->published.package_id, b->published.package_id);
        return order ? order : slice_compare(a->published.name, b->published.name);
    }
    case DOOR_TRACE_EVENT_VIEW_COMMAND_RECORDED: {
        int order = (a->view_command_recorded.command_seq > b->view_command_recorded.command_seq) - (a->view_command_recorded.command_seq < b->view_command_recorded.command_seq);
        return order ? order : slice_compare(a->view_command_recorded.command_name, b->view_command_recorded.command_name);
    }
    case DOOR_TRACE_EVENT_VIEW_COMMAND_DELIVERED: {
        int order = (a->view_command_delivered.command_seq > b->view_command_delivered.command_seq) - (a->view_command_delivered.command_seq < b->view_command_delivered.command_seq);
        return order ? order : slice_compare(a->view_command_delivered.command_name, b->view_command_delivered.command_name);
    }
    case DOOR_TRACE_EVENT_VIEW_COMMAND_DISCARDED: {
        int order = (a->view_command_discarded.command_seq > b->view_command_discarded.command_seq) - (a->view_command_discarded.command_seq < b->view_command_discarded.command_seq);
        return order ? order : slice_compare(a->view_command_discarded.command_name, b->view_command_discarded.command_name);
    }
    case DOOR_TRACE_EVENT_DURABLE_ISSUED: {
        int order = (a->durable_issued.operation_id > b->durable_issued.operation_id) - (a->durable_issued.operation_id < b->durable_issued.operation_id);
        if (!order) order = slice_compare(a->durable_issued.idempotency_key, b->durable_issued.idempotency_key);
        return order ? order : (a->durable_issued.recovery > b->durable_issued.recovery) - (a->durable_issued.recovery < b->durable_issued.recovery);
    }
    case DOOR_TRACE_EVENT_DURABLE_SETTLED: {
        int order = (a->durable_settled.operation_id > b->durable_settled.operation_id) - (a->durable_settled.operation_id < b->durable_settled.operation_id);
        return order ? order : (a->durable_settled.ok > b->durable_settled.ok) - (a->durable_settled.ok < b->durable_settled.ok);
    }
    case DOOR_TRACE_EVENT_ACTIVATION_DEFERRED_PREWARM: {
        int order = slice_compare(a->activation_deferred_prewarm.package_id, b->activation_deferred_prewarm.package_id);
        return order ? order : slice_compare(a->activation_deferred_prewarm.root_id, b->activation_deferred_prewarm.root_id);
    }
    case DOOR_TRACE_EVENT_ACTIVATION_STARTED: {
        int order = slice_compare(a->activation_started.package_id, b->activation_started.package_id);
        return order ? order : slice_compare(a->activation_started.root_id, b->activation_started.root_id);
    }
    case DOOR_TRACE_EVENT_BUSY_STARTED: {
        int order = (a->busy_started.token > b->busy_started.token) - (a->busy_started.token < b->busy_started.token);
        return order ? order : slice_compare(a->busy_started.label, b->busy_started.label);
    }
    case DOOR_TRACE_EVENT_BUSY_ENDED: {
        return (a->busy_ended.token > b->busy_ended.token) - (a->busy_ended.token < b->busy_ended.token);
    }
    case DOOR_TRACE_EVENT_SESSION_DESTROYED: {
        return (a->session_destroyed.session_id > b->session_destroyed.session_id) - (a->session_destroyed.session_id < b->session_destroyed.session_id);
    }
    default:
        return 0;
    }
}
struct session_grants session_grants_clone(const struct session_grants *x) {
    struct session_grants copy = *x;
    copy.capabilities = slice_set_clone(copy.capabilities);
    copy.path_prefixes = slice_path_prefix_list_map_clone(copy.path_prefixes);
    copy.url_origins = slice_grants_origin_list_map_clone(copy.url_origins);
    copy.programs = slice_set_clone(copy.programs);
    return copy;
}
bool session_grants_equal(const struct session_grants *a, const struct session_grants *b) {
    return slice_set_equal(a->capabilities, b->capabilities) && slice_path_prefix_list_map_equal(a->path_prefixes, b->path_prefixes) && slice_grants_origin_list_map_equal(a->url_origins, b->url_origins) && slice_set_equal(a->programs, b->programs);
}
int session_grants_compare(const struct session_grants *a, const struct session_grants *b) {
    int order = slice_set_compare(a->capabilities, b->capabilities);
    if (!order) order = slice_path_prefix_list_map_compare(a->path_prefixes, b->path_prefixes);
    if (!order) order = slice_grants_origin_list_map_compare(a->url_origins, b->url_origins);
    return order ? order : slice_set_compare(a->programs, b->programs);
}
struct pending_call pending_call_clone(const struct pending_call *x) {
    struct pending_call copy = *x;
    copy.args = slice_json_map_clone(copy.args);
    return copy;
}
bool pending_call_equal(const struct pending_call *a, const struct pending_call *b) {
    return call_context_equal(&a->context, &b->context) && slice_equal(a->package_id, b->package_id) && slice_equal(a->provider, b->provider) && slice_equal(a->operation, b->operation) && slice_json_map_equal(a->args, b->args) && lease_id_option_equal(a->lease, b->lease) && u64_option_equal(a->durable_op_id, b->durable_op_id);
}
int pending_call_compare(const struct pending_call *a, const struct pending_call *b) {
    int order = call_context_compare(&a->context, &b->context);
    if (!order) order = slice_compare(a->package_id, b->package_id);
    if (!order) order = slice_compare(a->provider, b->provider);
    if (!order) order = slice_compare(a->operation, b->operation);
    if (!order) order = slice_json_map_compare(a->args, b->args);
    if (!order) order = lease_id_option_compare(a->lease, b->lease);
    return order ? order : u64_option_compare(a->durable_op_id, b->durable_op_id);
}
struct package_session_binding package_session_binding_clone(const struct package_session_binding *x) {
    struct package_session_binding copy = *x;
    copy.linked_slices = slice_set_clone(copy.linked_slices);
    return copy;
}
bool package_session_binding_equal(const struct package_session_binding *a, const struct package_session_binding *b) {
    return slice_equal(a->provider, b->provider) && a->binding == b->binding && slice_set_equal(a->linked_slices, b->linked_slices) && a->runtime_ready == b->runtime_ready && a->permission == b->permission;
}
int package_session_binding_compare(const struct package_session_binding *a, const struct package_session_binding *b) {
    int order = slice_compare(a->provider, b->provider);
    if (!order) order = (a->binding > b->binding) - (a->binding < b->binding);
    if (!order) order = slice_set_compare(a->linked_slices, b->linked_slices);
    if (!order) order = (a->runtime_ready > b->runtime_ready) - (a->runtime_ready < b->runtime_ready);
    return order ? order : (a->permission > b->permission) - (a->permission < b->permission);
}
struct slice_schema_index_map slice_schema_index_map_clone(struct slice_schema_index_map x) {
    struct slice_schema_index_map copy = COPY(x);
    EACH (item, copy) {
        item->value = schema_index_clone(&item->value);
    }
    return copy;
}
bool slice_schema_index_map_equal(struct slice_schema_index_map a, struct slice_schema_index_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && schema_index_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_schema_index_map_compare(struct slice_schema_index_map a, struct slice_schema_index_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = schema_index_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_package_session_binding_map slice_package_session_binding_map_clone(struct slice_package_session_binding_map x) {
    struct slice_package_session_binding_map copy = COPY(x);
    EACH (item, copy) {
        item->value = package_session_binding_clone(&item->value);
    }
    return copy;
}
bool slice_package_session_binding_map_equal(struct slice_package_session_binding_map a, struct slice_package_session_binding_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && package_session_binding_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_package_session_binding_map_compare(struct slice_package_session_binding_map a, struct slice_package_session_binding_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = package_session_binding_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_command_intent_list view_command_intent_list_clone(struct view_command_intent_list x) {
    struct view_command_intent_list copy = COPY(x);
    return copy;
}
bool view_command_intent_list_equal(struct view_command_intent_list a, struct view_command_intent_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_command_intent_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int view_command_intent_list_compare(struct view_command_intent_list a, struct view_command_intent_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_command_intent_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_incarnation_set view_incarnation_set_clone(struct view_incarnation_set x) {
    struct view_incarnation_set copy = COPY(x);
    return copy;
}
bool view_incarnation_set_equal(struct view_incarnation_set a, struct view_incarnation_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(view_incarnation_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int view_incarnation_set_compare(struct view_incarnation_set a, struct view_incarnation_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = view_incarnation_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct discarded_view_command_list discarded_view_command_list_clone(struct discarded_view_command_list x) {
    struct discarded_view_command_list copy = COPY(x);
    return copy;
}
bool discarded_view_command_list_equal(struct discarded_view_command_list a, struct discarded_view_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(discarded_view_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int discarded_view_command_list_compare(struct discarded_view_command_list a, struct discarded_view_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = discarded_view_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct view_command_gate view_command_gate_clone(const struct view_command_gate *x) {
    struct view_command_gate copy = *x;
    copy.pending = view_command_intent_list_clone(copy.pending);
    copy.journal = view_command_intent_list_clone(copy.journal);
    copy.retired = view_incarnation_set_clone(copy.retired);
    copy.discarded = discarded_view_command_list_clone(copy.discarded);
    return copy;
}
bool view_command_gate_equal(const struct view_command_gate *a, const struct view_command_gate *b) {
    return a->next_seq == b->next_seq && view_command_intent_list_equal(a->pending, b->pending) && view_command_intent_list_equal(a->journal, b->journal) && view_incarnation_set_equal(a->retired, b->retired) && discarded_view_command_list_equal(a->discarded, b->discarded);
}
int view_command_gate_compare(const struct view_command_gate *a, const struct view_command_gate *b) {
    int order = (a->next_seq > b->next_seq) - (a->next_seq < b->next_seq);
    if (!order) order = view_command_intent_list_compare(a->pending, b->pending);
    if (!order) order = view_command_intent_list_compare(a->journal, b->journal);
    if (!order) order = view_incarnation_set_compare(a->retired, b->retired);
    return order ? order : discarded_view_command_list_compare(a->discarded, b->discarded);
}
struct published_snapshots published_snapshots_clone(const struct published_snapshots *x) {
    struct published_snapshots copy = *x;
    copy.staged = slice_slice_pair_json_map_clone(copy.staged);
    copy.frozen = slice_slice_pair_json_map_clone(copy.frozen);
    return copy;
}
bool published_snapshots_equal(const struct published_snapshots *a, const struct published_snapshots *b) {
    return slice_slice_pair_json_map_equal(a->staged, b->staged) && slice_slice_pair_json_map_equal(a->frozen, b->frozen);
}
int published_snapshots_compare(const struct published_snapshots *a, const struct published_snapshots *b) {
    int order = slice_slice_pair_json_map_compare(a->staged, b->staged);
    return order ? order : slice_slice_pair_json_map_compare(a->frozen, b->frozen);
}
struct u64_pending_call_map u64_pending_call_map_clone(struct u64_pending_call_map x) {
    struct u64_pending_call_map copy = COPY(x);
    EACH (item, copy) {
        item->value = pending_call_clone(&item->value);
    }
    return copy;
}
bool u64_pending_call_map_equal(struct u64_pending_call_map a, struct u64_pending_call_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && pending_call_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_pending_call_map_compare(struct u64_pending_call_map a, struct u64_pending_call_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = pending_call_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct compact_id_set compact_id_set_clone(const struct compact_id_set *x) {
    struct compact_id_set copy = *x;
    copy.runs = u64_u64_map_clone(copy.runs);
    return copy;
}
bool compact_id_set_equal(const struct compact_id_set *a, const struct compact_id_set *b) {
    return u64_u64_map_equal(a->runs, b->runs);
}
int compact_id_set_compare(const struct compact_id_set *a, const struct compact_id_set *b) {
    return u64_u64_map_compare(a->runs, b->runs);
}
struct door_trace_event_list door_trace_event_list_clone(struct door_trace_event_list x) {
    struct door_trace_event_list copy = COPY(x);
    return copy;
}
bool door_trace_event_list_equal(struct door_trace_event_list a, struct door_trace_event_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(door_trace_event_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int door_trace_event_list_compare(struct door_trace_event_list a, struct door_trace_event_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = door_trace_event_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct module_door module_door_clone(const struct module_door *x) {
    struct module_door copy = *x;
    copy.schemas = slice_module_schema_map_clone(copy.schemas);
    copy.schema_indices = slice_schema_index_map_clone(copy.schema_indices);
    copy.support_table = host_support_table_clone(&copy.support_table);
    copy.bindings = slice_package_session_binding_map_clone(copy.bindings);
    copy.grants = session_grants_clone(&copy.grants);
    copy.leases = lease_manager_clone(&copy.leases);
    copy.views = view_command_gate_clone(&copy.views);
    copy.snapshots = published_snapshots_clone(&copy.snapshots);
    copy.handles = handle_table_clone(&copy.handles);
    copy.pending_calls = u64_pending_call_map_clone(copy.pending_calls);
    copy.resolved_calls = compact_id_set_clone(&copy.resolved_calls);
    copy.active_busy = u64_slice_map_clone(copy.active_busy);
    copy.deferred_boot_roots = slice_slice_pair_list_clone(copy.deferred_boot_roots);
    copy.started_roots = slice_slice_set_map_clone(copy.started_roots);
    copy.durable_results = slice_durable_completion_map_clone(copy.durable_results);
    copy.response_predicates = slice_slice_response_predicate_list_map_map_clone(copy.response_predicates);
    copy.trace = door_trace_event_list_clone(copy.trace);
    return copy;
}
bool module_door_equal(const struct module_door *a, const struct module_door *b) {
    return a->session_id == b->session_id && a->generation == b->generation && a->target == b->target && a->active_prewarm == b->active_prewarm && a->destroyed == b->destroyed && a->next_request_id == b->next_request_id && a->next_busy_token == b->next_busy_token && a->next_durable_op_id == b->next_durable_op_id && slice_module_schema_map_equal(a->schemas, b->schemas) && slice_schema_index_map_equal(a->schema_indices, b->schema_indices) && host_support_table_equal(&a->support_table, &b->support_table) && slice_package_session_binding_map_equal(a->bindings, b->bindings) && session_grants_equal(&a->grants, &b->grants) && lease_manager_equal(&a->leases, &b->leases) && view_command_gate_equal(&a->views, &b->views) && published_snapshots_equal(&a->snapshots, &b->snapshots) && handle_table_equal(&a->handles, &b->handles) && u64_pending_call_map_equal(a->pending_calls, b->pending_calls) && compact_id_set_equal(&a->resolved_calls, &b->resolved_calls) && u64_slice_map_equal(a->active_busy, b->active_busy) && slice_slice_pair_list_equal(a->deferred_boot_roots, b->deferred_boot_roots) && slice_slice_set_map_equal(a->started_roots, b->started_roots) && slice_durable_completion_map_equal(a->durable_results, b->durable_results) && slice_slice_response_predicate_list_map_map_equal(a->response_predicates, b->response_predicates) && door_trace_event_list_equal(a->trace, b->trace);
}
int module_door_compare(const struct module_door *a, const struct module_door *b) {
    int order = (a->session_id > b->session_id) - (a->session_id < b->session_id);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->target > b->target) - (a->target < b->target);
    if (!order) order = (a->active_prewarm > b->active_prewarm) - (a->active_prewarm < b->active_prewarm);
    if (!order) order = (a->destroyed > b->destroyed) - (a->destroyed < b->destroyed);
    if (!order) order = (a->next_request_id > b->next_request_id) - (a->next_request_id < b->next_request_id);
    if (!order) order = (a->next_busy_token > b->next_busy_token) - (a->next_busy_token < b->next_busy_token);
    if (!order) order = (a->next_durable_op_id > b->next_durable_op_id) - (a->next_durable_op_id < b->next_durable_op_id);
    if (!order) order = slice_module_schema_map_compare(a->schemas, b->schemas);
    if (!order) order = slice_schema_index_map_compare(a->schema_indices, b->schema_indices);
    if (!order) order = host_support_table_compare(&a->support_table, &b->support_table);
    if (!order) order = slice_package_session_binding_map_compare(a->bindings, b->bindings);
    if (!order) order = session_grants_compare(&a->grants, &b->grants);
    if (!order) order = lease_manager_compare(&a->leases, &b->leases);
    if (!order) order = view_command_gate_compare(&a->views, &b->views);
    if (!order) order = published_snapshots_compare(&a->snapshots, &b->snapshots);
    if (!order) order = handle_table_compare(&a->handles, &b->handles);
    if (!order) order = u64_pending_call_map_compare(a->pending_calls, b->pending_calls);
    if (!order) order = compact_id_set_compare(&a->resolved_calls, &b->resolved_calls);
    if (!order) order = u64_slice_map_compare(a->active_busy, b->active_busy);
    if (!order) order = slice_slice_pair_list_compare(a->deferred_boot_roots, b->deferred_boot_roots);
    if (!order) order = slice_slice_set_map_compare(a->started_roots, b->started_roots);
    if (!order) order = slice_durable_completion_map_compare(a->durable_results, b->durable_results);
    if (!order) order = slice_slice_response_predicate_list_map_map_compare(a->response_predicates, b->response_predicates);
    return order ? order : door_trace_event_list_compare(a->trace, b->trace);
}
struct precomputed_op precomputed_op_clone(const struct precomputed_op *x) {
    struct precomputed_op copy = *x;
    copy.resources = resource_key_shared_list_clone(copy.resources);
    copy.allowed_reentrant_ops = SHARE(copy.allowed_reentrant_ops);
    return copy;
}
bool precomputed_op_equal(const struct precomputed_op *a, const struct precomputed_op *b) {
    return a->op_idx == b->op_idx && size_option_equal(a->slice_idx, b->slice_idx) && resource_key_shared_list_equal(a->resources, b->resources) && (a->allowed_reentrant_ops == b->allowed_reentrant_ops || (a->allowed_reentrant_ops && b->allowed_reentrant_ops && slice_set_equal((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops))));
}
int precomputed_op_compare(const struct precomputed_op *a, const struct precomputed_op *b) {
    int order = (a->op_idx > b->op_idx) - (a->op_idx < b->op_idx);
    if (!order) order = size_option_compare(a->slice_idx, b->slice_idx);
    if (!order) order = resource_key_shared_list_compare(a->resources, b->resources);
    return order ? order : (!a->allowed_reentrant_ops || !b->allowed_reentrant_ops ? !!a->allowed_reentrant_ops - !!b->allowed_reentrant_ops : slice_set_compare((*a->allowed_reentrant_ops), (*b->allowed_reentrant_ops)));
}
struct slice_precomputed_op_map slice_precomputed_op_map_clone(struct slice_precomputed_op_map x) {
    struct slice_precomputed_op_map copy = COPY(x);
    EACH (item, copy) {
        item->value = precomputed_op_clone(&item->value);
    }
    return copy;
}
bool slice_precomputed_op_map_equal(struct slice_precomputed_op_map a, struct slice_precomputed_op_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && precomputed_op_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_precomputed_op_map_compare(struct slice_precomputed_op_map a, struct slice_precomputed_op_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = precomputed_op_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct schema_index schema_index_clone(const struct schema_index *x) {
    struct schema_index copy = *x;
    copy.ops = slice_precomputed_op_map_clone(copy.ops);
    copy.enums = slice_size_map_clone(copy.enums);
    copy.shapes = slice_size_map_clone(copy.shapes);
    return copy;
}
bool schema_index_equal(const struct schema_index *a, const struct schema_index *b) {
    return slice_precomputed_op_map_equal(a->ops, b->ops) && slice_size_map_equal(a->enums, b->enums) && slice_size_map_equal(a->shapes, b->shapes);
}
int schema_index_compare(const struct schema_index *a, const struct schema_index *b) {
    int order = slice_precomputed_op_map_compare(a->ops, b->ops);
    if (!order) order = slice_size_map_compare(a->enums, b->enums);
    return order ? order : slice_size_map_compare(a->shapes, b->shapes);
}
struct field_path field_path_clone(struct field_path x) {
    return x;
}
bool field_path_equal(struct field_path a, struct field_path b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FIELD_PATH_ROOT:
        return slice_equal(a.root, b.root);
    case FIELD_PATH_NESTED:
        return (a.nested.first == b.nested.first || (a.nested.first && b.nested.first && field_path_equal((*a.nested.first), (*b.nested.first)))) && slice_equal(a.nested.second, b.nested.second);
    default:
        return true;
    }
}
int field_path_compare(struct field_path a, struct field_path b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FIELD_PATH_ROOT: {
        return slice_compare(a.root, b.root);
    }
    case FIELD_PATH_NESTED: {
        int order = (!a.nested.first || !b.nested.first ? !!a.nested.first - !!b.nested.first : field_path_compare((*a.nested.first), (*b.nested.first)));
        return order ? order : slice_compare(a.nested.second, b.nested.second);
    }
    default:
        return 0;
    }
}
struct view_incarnation view_incarnation_clone(struct view_incarnation x) {
    return x;
}
bool view_incarnation_equal(struct view_incarnation a, struct view_incarnation b) {
    return a.session_id == b.session_id && a.generation == b.generation && a.view_id == b.view_id && a.incarnation == b.incarnation;
}
int view_incarnation_compare(struct view_incarnation a, struct view_incarnation b) {
    int order = (a.session_id > b.session_id) - (a.session_id < b.session_id);
    if (!order) order = (a.generation > b.generation) - (a.generation < b.generation);
    if (!order) order = (a.view_id > b.view_id) - (a.view_id < b.view_id);
    return order ? order : (a.incarnation > b.incarnation) - (a.incarnation < b.incarnation);
}
struct view_command_intent view_command_intent_clone(const struct view_command_intent *x) {
    return *x;
}
bool view_command_intent_equal(const struct view_command_intent *a, const struct view_command_intent *b) {
    return a->command_seq == b->command_seq && view_incarnation_equal(a->target, b->target) && a->required_mount_revision == b->required_mount_revision && slice_equal(a->command_name, b->command_name) && json_equal(a->payload, b->payload) && a->replay == b->replay;
}
int view_command_intent_compare(const struct view_command_intent *a, const struct view_command_intent *b) {
    int order = (a->command_seq > b->command_seq) - (a->command_seq < b->command_seq);
    if (!order) order = view_incarnation_compare(a->target, b->target);
    if (!order) order = (a->required_mount_revision > b->required_mount_revision) - (a->required_mount_revision < b->required_mount_revision);
    if (!order) order = slice_compare(a->command_name, b->command_name);
    if (!order) order = json_compare(a->payload, b->payload);
    return order ? order : (a->replay > b->replay) - (a->replay < b->replay);
}
struct discarded_view_command discarded_view_command_clone(const struct discarded_view_command *x) {
    return *x;
}
bool discarded_view_command_equal(const struct discarded_view_command *a, const struct discarded_view_command *b) {
    return a->command_seq == b->command_seq && view_incarnation_equal(a->target, b->target) && slice_equal(a->command_name, b->command_name) && slice_equal(a->reason, b->reason);
}
int discarded_view_command_compare(const struct discarded_view_command *a, const struct discarded_view_command *b) {
    int order = (a->command_seq > b->command_seq) - (a->command_seq < b->command_seq);
    if (!order) order = view_incarnation_compare(a->target, b->target);
    if (!order) order = slice_compare(a->command_name, b->command_name);
    return order ? order : slice_compare(a->reason, b->reason);
}
struct waiter_id_u64_lease_id_triple_list waiter_id_u64_lease_id_triple_list_clone(struct waiter_id_u64_lease_id_triple_list x) {
    struct waiter_id_u64_lease_id_triple_list copy = COPY(x);
    return copy;
}
bool waiter_id_u64_lease_id_triple_list_equal(struct waiter_id_u64_lease_id_triple_list a, struct waiter_id_u64_lease_id_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(waiter_id_u64_lease_id_triple_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int waiter_id_u64_lease_id_triple_list_compare(struct waiter_id_u64_lease_id_triple_list a, struct waiter_id_u64_lease_id_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = waiter_id_u64_lease_id_triple_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct waiter_id_u64_lease_id_triple waiter_id_u64_lease_id_triple_clone(struct waiter_id_u64_lease_id_triple x) {
    return x;
}
bool waiter_id_u64_lease_id_triple_equal(struct waiter_id_u64_lease_id_triple a, struct waiter_id_u64_lease_id_triple b) {
    return waiter_id_equal(a.first, b.first) && a.second == b.second && lease_id_equal(a.third, b.third);
}
int waiter_id_u64_lease_id_triple_compare(struct waiter_id_u64_lease_id_triple a, struct waiter_id_u64_lease_id_triple b) {
    int order = waiter_id_compare(a.first, b.first);
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : lease_id_compare(a.third, b.third);
}
struct u64_lease_id_pair_list u64_lease_id_pair_list_clone(struct u64_lease_id_pair_list x) {
    struct u64_lease_id_pair_list copy = COPY(x);
    return copy;
}
bool u64_lease_id_pair_list_equal(struct u64_lease_id_pair_list a, struct u64_lease_id_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_lease_id_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u64_lease_id_pair_list_compare(struct u64_lease_id_pair_list a, struct u64_lease_id_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_lease_id_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_lease_id_pair u64_lease_id_pair_clone(struct u64_lease_id_pair x) {
    return x;
}
bool u64_lease_id_pair_equal(struct u64_lease_id_pair a, struct u64_lease_id_pair b) {
    return a.first == b.first && lease_id_equal(a.second, b.second);
}
int u64_lease_id_pair_compare(struct u64_lease_id_pair a, struct u64_lease_id_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : lease_id_compare(a.second, b.second);
}
struct unit_door_error_result unit_door_error_result_clone(const struct unit_door_error_result *x) {
    return *x;
}
bool unit_door_error_result_equal(const struct unit_door_error_result *a, const struct unit_door_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : door_error_equal(&a->error, &b->error);
}
int unit_door_error_result_compare(const struct unit_door_error_result *a, const struct unit_door_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : door_error_compare(&a->error, &b->error);
}
struct unit_door_error_result_u64_lease_id_pair_list_pair unit_door_error_result_u64_lease_id_pair_list_pair_clone(const struct unit_door_error_result_u64_lease_id_pair_list_pair *x) {
    struct unit_door_error_result_u64_lease_id_pair_list_pair copy = *x;
    copy.second = u64_lease_id_pair_list_clone(copy.second);
    return copy;
}
bool unit_door_error_result_u64_lease_id_pair_list_pair_equal(const struct unit_door_error_result_u64_lease_id_pair_list_pair *a, const struct unit_door_error_result_u64_lease_id_pair_list_pair *b) {
    return unit_door_error_result_equal(&a->first, &b->first) && u64_lease_id_pair_list_equal(a->second, b->second);
}
int unit_door_error_result_u64_lease_id_pair_list_pair_compare(const struct unit_door_error_result_u64_lease_id_pair_list_pair *a, const struct unit_door_error_result_u64_lease_id_pair_list_pair *b) {
    int order = unit_door_error_result_compare(&a->first, &b->first);
    return order ? order : u64_lease_id_pair_list_compare(a->second, b->second);
}
struct call_context_lease_admission_pair call_context_lease_admission_pair_clone(const struct call_context_lease_admission_pair *x) {
    return *x;
}
bool call_context_lease_admission_pair_equal(const struct call_context_lease_admission_pair *a, const struct call_context_lease_admission_pair *b) {
    return call_context_equal(&a->first, &b->first) && lease_admission_equal(&a->second, &b->second);
}
int call_context_lease_admission_pair_compare(const struct call_context_lease_admission_pair *a, const struct call_context_lease_admission_pair *b) {
    int order = call_context_compare(&a->first, &b->first);
    return order ? order : lease_admission_compare(&a->second, &b->second);
}
int lease_id_order(const void *a, const void *b) {
    return lease_id_compare((*(const struct lease_id *)a), (*(const struct lease_id *)b));
}
int view_incarnation_order(const void *a, const void *b) {
    return view_incarnation_compare((*(const struct view_incarnation *)a), (*(const struct view_incarnation *)b));
}
int handle_id_order(const void *a, const void *b) {
    return handle_id_compare((*(const struct handle_id *)a), (*(const struct handle_id *)b));
}
