// modules/door/src/lease.rs
#include "door.h"

static bool host_coordinator_registry_can_acquire(const struct host_coordinator_registry *self,
                                                  const struct resource_key *key, uint64_t session_id,
                                                  bool *out, struct door_error *error);
static void host_coordinator_registry_mark_acquired(struct host_coordinator_registry *self,
                                                    const struct resource_key *key, uint64_t session_id);
static void host_coordinator_registry_mark_released(struct host_coordinator_registry *self,
                                                    const struct resource_key *key, uint64_t session_id);
static bool lease_sorted_is_subset(struct resource_key_shared_list sub, struct resource_key_shared_list sup);
static struct lease_id lease_manager_grant_all(struct lease_manager *self,
                                               struct host_coordinator_registry *coordinators,
                                               uint64_t session_id, uint64_t request_id,
                                               struct resource_key_shared_list resources,
                                               bool retain_across_callbacks,
                                               struct slice_set *allowed_reentrant_ops);
static struct waiter_id_u64_lease_id_triple_list lease_manager_drain_queue(
    struct lease_manager *self, struct host_coordinator_registry *coordinators);

LIST(lease_id_list, struct lease_id);

// lease.rs:76-95
static bool host_coordinator_registry_can_acquire(const struct host_coordinator_registry *self,
                                                  const struct resource_key *key, uint64_t session_id,
                                                  bool *out, struct door_error *error) {
    const enum coordinator_policy *policy = resource_key_coordinator_policy_map_get(self->policies, *key);
    if (!policy) {
        *out = true;
        return true;
    }
    bool held_by_other = false;
    const struct u64_set *holders = resource_key_u64_set_map_get(self->holders, *key);
    if (holders) {
        EACH (holder, *holders) {
            if (*holder != session_id)
                held_by_other = true;
        }
    }
    switch (*policy) {
    case COORDINATOR_POLICY_SHARE:
        *out = true;
        return true;
    case COORDINATOR_POLICY_EXCLUSIVE_LEASE:
        *out = !held_by_other;
        return true;
    case COORDINATOR_POLICY_REFUSE_SECOND:
        if (held_by_other) {
            *error = (struct door_error){DOOR_ERROR_BUSY,
                                         .busy = {format("{}:{}", key->package_id, key->resource_name)}};
            return false;
        }
        *out = true;
        return true;
    }
    UNREACHABLE("unknown coordinator policy");
}

// lease.rs:97-107
static void host_coordinator_registry_mark_acquired(struct host_coordinator_registry *self,
                                                    const struct resource_key *key, uint64_t session_id) {
    if (!resource_key_coordinator_policy_map_has(self->policies, *key))
        return;
    u64_set_add(resource_key_u64_set_map_entry(&self->holders, resource_key_clone(key), nullptr), session_id);
}

// lease.rs:109-116
static void host_coordinator_registry_mark_released(struct host_coordinator_registry *self,
                                                    const struct resource_key *key, uint64_t session_id) {
    struct u64_set *set = resource_key_u64_set_map_get(self->holders, *key);
    if (!set)
        return;
    u64_set_remove(set, session_id);
    if (!set->count)
        resource_key_u64_set_map_remove(&self->holders, *key, nullptr);
}

// lease.rs:118-130
void host_coordinator_registry_destroy_session(struct host_coordinator_registry *self, uint64_t session_id) {
    struct resource_key_list empty_keys = {};
    EACH (entry, self->holders) {
        u64_set_remove(&entry->value, session_id);
        if (!entry->value.count)
            PUSH(&empty_keys, entry->key);
    }
    EACH (key, empty_keys) {
        resource_key_u64_set_map_remove(&self->holders, *key, nullptr);
    }
}

// lease.rs:159-171
// Returns `true` if every element of sorted slice `sub` is present in sorted slice `sup`.
static bool lease_sorted_is_subset(struct resource_key_shared_list sub, struct resource_key_shared_list sup) {
    uint32_t j = 0;
    for (uint32_t i = 0; i < sub.count; i++) {
        const struct resource_key *key = sub.at[i];
        while (j < sup.count && resource_key_compare(sup.at[j], key) < 0)
            j++;
        if (j >= sup.count || resource_key_compare(sup.at[j], key) != 0)
            return false;
        j++;
    }
    return true;
}

// Whether a list sorted by `ResourceKey` holds `key`, by binary search as the Rust does.
static bool lease_list_has(struct resource_key_shared_list list, const struct resource_key *key) {
    uint32_t low = 0, high = list.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        int order = resource_key_compare(list.at[mid], key);
        if (order == 0)
            return true;
        if (order < 0)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

// lease.rs:223-321
bool lease_manager_admit_shared(struct lease_manager *self, struct host_coordinator_registry *coordinators,
                                uint64_t session_id, uint64_t request_id, struct slice operation_name,
                                struct resource_key_shared_list resources, enum contention_policy contention,
                                bool retain_across_callbacks, struct slice_set *allowed_reentrant_ops,
                                struct lease_id_option parent_lease, struct lease_admission *out,
                                struct door_error *error) {
    if (u64_set_has(self->cancelled_requests, request_id)) {
        *error = (struct door_error){DOOR_ERROR_CANCELLED, .cancelled = {request_id}};
        return false;
    }

    // Cases 1–3: nested call carrying `parent_lease = Some(L)`.
    if (parent_lease.some) {
        struct lease_id parent_id = parent_lease.value;
        struct lease_record *outer = lease_id_lease_record_map_get(self->active, parent_id);
        if (!outer) {
            *error = (struct door_error){DOOR_ERROR_STALE_LEASE, .stale_lease = {parent_id.value}};
            return false;
        }
        if (!outer->retain_across_callbacks
            || !slice_set_has(*outer->allowed_reentrant_ops, operation_name)) {
            *error = (struct door_error){
                DOOR_ERROR_REENTRANCY_ERROR,
                .reentrancy_error = {format("operation {:?} is not a declared reentrant edge of lease {}",
                                            operation_name, parent_id.value)}};
            return false;
        }
        if (!lease_sorted_is_subset(resources, outer->resources)) {
            struct slice_list extra = {};
            EACH (key, resources) {
                if (!lease_list_has(outer->resources, *key))
                    PUSH(&extra, format("{}:{}", (*key)->package_id, (*key)->resource_name));
            }
            *error = (struct door_error){
                DOOR_ERROR_REENTRANCY_ERROR,
                .reentrancy_error = {format("reentrant call {:?} requests resources outside lease {}: {}",
                                            operation_name, parent_id.value, slice_join(extra, TEXT(", ")))}};
            return false;
        }
        outer->depth++;
        *out = (struct lease_admission){LEASE_ADMISSION_INHERITED, .inherited = parent_id};
        return true;
    }

    // Case 4: top-level or non-reentrant call (`parent_lease = None`).
    // Check all resources and coordinators in deterministic sorted `ResourceKey` order.
    struct resource_key *busy = nullptr;
    for (uint32_t i = 0; i < resources.count; i++) {
        struct resource_key *key = resources.at[i];
        bool acquirable = false;
        if (!host_coordinator_registry_can_acquire(coordinators, key, session_id, &acquirable, error))
            return false;
        if (!acquirable || resource_key_shared_lease_id_map_has(self->resource_owner, key)) {
            busy = key;
            break;
        }
    }

    if (busy) {
        if (contention == CONTENTION_POLICY_BUSY) {
            *error = (struct door_error){DOOR_ERROR_BUSY,
                                         .busy = {format("{}:{}", busy->package_id, busy->resource_name)}};
            return false;
        }
        self->next_waiter++;
        struct waiter_id waiter_id = {self->next_waiter};
        PUSH(&self->queue, {.waiter_id = waiter_id,
                            .session_id = session_id,
                            .request_id = request_id,
                            .resources = resources,
                            .retain_across_callbacks = retain_across_callbacks,
                            .allowed_reentrant_ops = allowed_reentrant_ops});
        *out = (struct lease_admission){LEASE_ADMISSION_QUEUED, .queued = waiter_id};
        return true;
    }

    struct lease_id lease_id = lease_manager_grant_all(self, coordinators, session_id, request_id, resources,
                                                       retain_across_callbacks, allowed_reentrant_ops);
    *out = (struct lease_admission){LEASE_ADMISSION_ACQUIRED, .acquired = lease_id};
    return true;
}

// lease.rs:324-352
static struct lease_id lease_manager_grant_all(struct lease_manager *self,
                                               struct host_coordinator_registry *coordinators,
                                               uint64_t session_id, uint64_t request_id,
                                               struct resource_key_shared_list resources,
                                               bool retain_across_callbacks,
                                               struct slice_set *allowed_reentrant_ops) {
    self->next_lease++;
    struct lease_id lease_id = {self->next_lease};
    EACH (key, resources) {
        host_coordinator_registry_mark_acquired(coordinators, *key, session_id);
        resource_key_shared_lease_id_map_put(&self->resource_owner, *key, lease_id);
    }
    lease_id_lease_record_map_put(&self->active, lease_id,
                                  (struct lease_record){.id = lease_id,
                                                        .session_id = session_id,
                                                        .request_id = request_id,
                                                        .resources = resources,
                                                        .retain_across_callbacks = retain_across_callbacks,
                                                        .allowed_reentrant_ops = allowed_reentrant_ops,
                                                        .depth = 1});
    return lease_id;
}

// lease.rs:355-379
struct waiter_id_u64_lease_id_triple_list lease_manager_release(
    struct lease_manager *self, struct host_coordinator_registry *coordinators, struct lease_id lease_id,
    bool mutated) {
    struct lease_record *lease = lease_id_lease_record_map_get(self->active, lease_id);
    if (!lease)
        return (struct waiter_id_u64_lease_id_triple_list){};
    if (mutated) {
        EACH (key, lease->resources) {
            *resource_key_shared_u64_map_entry(&self->resource_epoch, *key, nullptr) += 1;
        }
    }
    if (lease->depth > 1) {
        lease->depth--;
        return (struct waiter_id_u64_lease_id_triple_list){};
    }
    struct lease_record done = {};
    lease_id_lease_record_map_remove(&self->active, lease_id, &done);
    EACH (key, done.resources) {
        resource_key_shared_lease_id_map_remove(&self->resource_owner, *key, nullptr);
        host_coordinator_registry_mark_released(coordinators, *key, done.session_id);
    }
    return lease_manager_drain_queue(self, coordinators);
}

// lease.rs:449-451
bool lease_manager_is_cancelled(const struct lease_manager *self, uint64_t request_id) {
    return u64_set_has(self->cancelled_requests, request_id);
}

// lease.rs:461-495
static struct waiter_id_u64_lease_id_triple_list lease_manager_drain_queue(
    struct lease_manager *self, struct host_coordinator_registry *coordinators) {
    struct waiter_id_u64_lease_id_triple_list woken = {};
    uint32_t pending = self->queue.count;
    for (uint32_t n = 0; n < pending; n++) {
        struct waiter_record *popped = POP_FRONT(&self->queue);
        if (!popped)
            break;
        struct waiter_record waiter = *popped;
        if (u64_set_has(self->cancelled_requests, waiter.request_id))
            continue;
        bool can_grant = true;
        struct door_error refusal = {};
        for (uint32_t i = 0; i < waiter.resources.count && can_grant; i++) {
            struct resource_key *key = waiter.resources.at[i];
            bool acquirable = false;
            can_grant = !resource_key_shared_lease_id_map_has(self->resource_owner, key)
                        && host_coordinator_registry_can_acquire(coordinators, key, waiter.session_id,
                                                                 &acquirable, &refusal)
                        && acquirable;
        }
        if (can_grant) {
            struct lease_id lease_id = lease_manager_grant_all(
                self, coordinators, waiter.session_id, waiter.request_id, waiter.resources,
                waiter.retain_across_callbacks, waiter.allowed_reentrant_ops);
            PUSH(&woken, {waiter.waiter_id, waiter.request_id, lease_id});
        } else {
            PUSH(&self->queue, waiter);
        }
    }
    return woken;
}

// lease.rs:497-513
void lease_manager_destroy_session(struct lease_manager *self, struct host_coordinator_registry *coordinators,
                                   uint64_t session_id) {
    struct lease_id_list doomed = {};
    EACH (entry, self->active) {
        if (entry->value.session_id == session_id)
            PUSH(&doomed, entry->value.id);
    }
    RETAIN(waiter, &self->queue, waiter->session_id != session_id);
    EACH (id, doomed) {
        struct lease_record lease = {};
        if (lease_id_lease_record_map_remove(&self->active, *id, &lease)) {
            EACH (key, lease.resources) {
                resource_key_shared_lease_id_map_remove(&self->resource_owner, *key, nullptr);
            }
        }
    }
    host_coordinator_registry_destroy_session(coordinators, session_id);
}
