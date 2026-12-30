// modules/door/src/lib.rs
#include "door.h"

// lib.rs:776-949
bool module_door_admit_call_inner(struct module_door *self, struct host_coordinator_registry *coordinators,
                                  uint64_t request_id, struct slice package_id, struct slice operation_name,
                                  struct slice_json_map args, struct slice_u8_list_pair_list bytes,
                                  uint64_t owner, enum door_call_origin origin, bool user_activation,
                                  bool foreground, bool from_owner_sync, struct lease_id_option parent_lease,
                                  struct u64_option presentation_id,
                                  struct call_context_lease_admission_pair *out, struct door_error *error) {
    const struct module_schema *schema = slice_module_schema_map_get(self->schemas, package_id);
    if (!schema) {
        *error = (struct door_error){.kind = DOOR_ERROR_UNLINKED, .unlinked = {package_id, TEXT("*")}};
        return false;
    }
    const struct schema_index *index = slice_schema_index_map_get(self->schema_indices, package_id);
    const struct precomputed_op *pre = slice_precomputed_op_map_get(index->ops, operation_name);
    if (!pre) {
        struct slice reason = format("unknown operation {:?} in {}", operation_name, package_id);
        *error = (struct door_error){.kind = DOOR_ERROR_INVALID_ARGUMENT,
                                     .invalid_argument = {TEXT("operation"), reason}};
        return false;
    }
    const struct operation_decl *op = &schema->operations.at[pre->op_idx];

    if (from_owner_sync && op->affinity == EXECUTION_AFFINITY_MAIN) {
        *error = (struct door_error){.kind = DOOR_ERROR_SYNC_MAIN_CALL_REFUSED,
                                     .sync_main_call_refused = {operation_name}};
        return false;
    }

    const struct package_session_binding *pkg =
        slice_package_session_binding_map_get(self->bindings, package_id);
    if (!pkg) {
        *error = (struct door_error){.kind = DOOR_ERROR_UNLINKED, .unlinked = {package_id, op->slice}};
        return false;
    }

    // 1. Declared support (immutable upper bound across double, fixture, real).
    const struct support_row *row = host_support_table_lookup_sorted(&self->support_table, package_id,
                                                                     pkg->provider, op->slice, self->target);
    struct slice reason = {};
    bool declared = false;
    if (row)
        declared = host_support_table_evaluate_row(row, (struct slice_slice_map){}, &reason);
    else
        reason = format("{} ({}/{}) is undeclared for target {}", package_id, pkg->provider, op->slice,
                        modules_target_as_str(self->target));
    if (!declared) {
        *error = (struct door_error){.kind = DOOR_ERROR_DECLARED_REFUSAL,
                                     .declared_refusal = {package_id, reason}};
        return false;
    }
    if (!slice_set_has(pkg->linked_slices, op->slice)) {
        *error = (struct door_error){.kind = DOOR_ERROR_UNLINKED, .unlinked = {package_id, op->slice}};
        return false;
    }

    // 2. Closure-scoped slice grants + operation parameter-scoped grants (E11).
    if (pre->slice_idx.some) {
        const struct slice_decl *slice_decl = &schema->slices.at[pre->slice_idx.value];
        EACH (g, slice_decl->grants)
            TRY(session_grants_check_spec(&self->grants, g, args, error));
    }
    EACH (g, op->grants)
        TRY(session_grants_check_spec(&self->grants, g, args, error));

    // 3. User activation, interactive origin, and foreground gating (E12).
    if (op->requires_user_activation
        && (!user_activation || !door_call_origin_allows_interactive_auth(origin))) {
        *error = (struct door_error){.kind = DOOR_ERROR_USER_ACTIVATION_REQUIRED,
                                     .user_activation_required = {operation_name}};
        return false;
    }
    if (op->requires_foreground && !foreground) {
        *error = (struct door_error){.kind = DOOR_ERROR_FOREGROUND_REQUIRED,
                                     .foreground_required = {operation_name}};
        return false;
    }

    // 4. Typed argument validation (range, finiteness, enum membership, max_bytes, E3).
    TRY(validation_validate_operation_args(schema, index, op, args, bytes, error));

    // 5. Globally ordered resource + OS-coordinator reservations & 4-way reentrancy (E2).
    struct lease_admission admission = {};
    TRY(lease_manager_admit_shared(&self->leases, coordinators, self->session_id, request_id, operation_name,
                                   pre->resources, op->contention, op->retain_lease_across_callbacks,
                                   pre->allowed_reentrant_ops, parent_lease, &admission, error));

    struct lease_id_option lease = {};
    if (admission.kind != LEASE_ADMISSION_QUEUED)
        lease = (struct lease_id_option){
            true, admission.kind == LEASE_ADMISSION_ACQUIRED ? admission.acquired : admission.inherited};
    struct call_context context = {
        .session_id = self->session_id,
        .generation = self->generation,
        .owner = owner,
        .request_id = request_id,
        .origin = origin,
        .user_activation = user_activation,
        .foreground = foreground,
        .parent_lease = parent_lease,
        .presentation_id = presentation_id,
    };
    struct u64_option durable_op_id = {};
    if (op->durable.some) {
        self->next_durable_op_id += 1;
        durable_op_id = (struct u64_option){true, self->next_durable_op_id};
        enum recovery recovery =
            op->durable.value == RECOVERY_KIND_IDEMPOTENT ? RECOVERY_IDEMPOTENT : RECOVERY_UNKNOWN;
        PUSH(&self->trace,
             (struct door_trace_event){
                 .kind = DOOR_TRACE_EVENT_DURABLE_ISSUED,
                 .durable_issued = {
                     .operation_id = durable_op_id.value,
                     .idempotency_key = format("{}:{}:{}", package_id, operation_name, request_id),
                     .recovery = recovery,
                 }});
    }

    struct pending_call pending = {
        .context = context,
        .package_id = package_id,
        .provider = pkg->provider,
        .operation = operation_name,
        .args = slice_json_map_clone(args),
        .lease = lease,
        .durable_op_id = durable_op_id,
    };
    u64_pending_call_map_put(&self->pending_calls, request_id, pending);
    PUSH(&self->trace,
         (struct door_trace_event){.kind = DOOR_TRACE_EVENT_CALL_ADMITTED,
                                   .call_admitted = {
                                       .request_id = request_id,
                                       .package_id = package_id,
                                       .operation = operation_name,
                                       .binding = pkg->binding,
                                       .inherited_lease = admission.kind == LEASE_ADMISSION_INHERITED,
                                   }});
    *out = (struct call_context_lease_admission_pair){context, admission};
    return true;
}

// lib.rs:975-990
struct u64_lease_id_pair_list module_door_release_lease(struct module_door *self,
                                                        struct host_coordinator_registry *coordinators,
                                                        struct lease_id lease, bool mutated) {
    struct waiter_id_u64_lease_id_triple_list released =
        lease_manager_release(&self->leases, coordinators, lease, mutated);
    struct u64_lease_id_pair_list woken = {};
    EACH (r, released) {
        struct pending_call *pending = u64_pending_call_map_get(self->pending_calls, r->second);
        if (pending)
            pending->lease = (struct lease_id_option){true, r->third};
        PUSH(&woken, ((struct u64_lease_id_pair){.first = r->second, .second = r->third}));
    }
    return woken;
}

// lib.rs:1150-1160
struct handle_id_list module_door_destroy(struct module_door *self,
                                          struct host_coordinator_registry *coordinators) {
    self->destroyed = true;
    self->pending_calls = (struct u64_pending_call_map){};
    self->active_busy = (struct u64_slice_map){};
    lease_manager_destroy_session(&self->leases, coordinators, self->session_id);
    struct handle_id_list released = handle_table_destroy_session(&self->handles, self->session_id);
    PUSH(&self->trace, (struct door_trace_event){.kind = DOOR_TRACE_EVENT_SESSION_DESTROYED,
                                                 .session_destroyed = {self->session_id}});
    return released;
}

// lib.rs:1204-1206
size_t module_door_pending_call_count(const struct module_door *self) {
    return self->pending_calls.count;
}

// lib.rs:1231-1251
struct grants_origin_option door_parse_origin(struct slice url) {
    struct slice scheme = {}, rest = {};
    if (!slice_split_once(url, TEXT("://"), &scheme, &rest))
        return (struct grants_origin_option){};
    // The authority ends at the first `/`, `?` or `#`.
    uint32_t end = 0;
    while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?' && rest.at[end] != '#')
        end++;
    struct slice authority = slice_to(rest, end);
    if (!authority.length)
        return (struct grants_origin_option){};

    struct slice host = authority, port_text = {};
    uint16_t port = 0;
    if (slice_rsplit_once(authority, TEXT(":"), &host, &port_text)) {
        if (!slice_u16(port_text, &port))
            return (struct grants_origin_option){};
    } else {
        host = authority;
        if (slice_equal_ignore_case(scheme, TEXT("http")) || slice_equal_ignore_case(scheme, TEXT("ws")))
            port = 80;
        else if (slice_equal_ignore_case(scheme, TEXT("https"))
                 || slice_equal_ignore_case(scheme, TEXT("wss")))
            port = 443;
        else
            return (struct grants_origin_option){};
    }
    return (struct grants_origin_option){true, grants_origin_new(scheme, host, port)};
}
