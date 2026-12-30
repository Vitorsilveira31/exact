// modules/door/src/reply.rs
#include "door.h"

static struct unit_door_error_result_u64_lease_id_pair_list_pair module_door_resolve_call(
    struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id,
    bool mutated, const struct json *value);

// reply.rs:42-82
struct schema_index schema_index_build(const struct module_schema *schema) {
    struct slice_size_map slice_map = {};
    for (uint32_t i = 0; i < schema->slices.count; i++)
        slice_size_map_put(&slice_map, schema->slices.at[i].name, i);

    struct slice_precomputed_op_map ops = {};
    for (uint32_t op_idx = 0; op_idx < schema->operations.count; op_idx++) {
        const struct operation_decl *op = &schema->operations.at[op_idx];
        struct resource_key_shared_list resources = {};
        EACH (key, modules_effective_resources(schema, op))
            PUSH(&resources, BOX(*key));
        struct slice_set allowed = {};
        EACH (callback, op->callbacks)
            EACH (name, callback->allowed_reentrant_ops)
                slice_set_add(&allowed, *name);
        struct size_option slice_idx = {};
        size_t *found = slice_size_map_get(slice_map, op->slice);
        if (found)
            slice_idx = (struct size_option){true, *found};
        slice_precomputed_op_map_put(&ops, op->name,
                                     (struct precomputed_op){
                                         .op_idx = op_idx,
                                         .slice_idx = slice_idx,
                                         .resources = resources,
                                         .allowed_reentrant_ops = BOX(allowed),
                                     });
    }

    struct slice_size_map enums = {};
    for (uint32_t i = 0; i < schema->enums.count; i++)
        slice_size_map_put(&enums, schema->enums.at[i].name, i);
    struct slice_size_map shapes = {};
    for (uint32_t i = 0; i < schema->shapes.count; i++)
        slice_size_map_put(&shapes, schema->shapes.at[i].name, i);
    return (struct schema_index){ops, enums, shapes};
}

// reply.rs:93-98
bool compact_id_set_contains(const struct compact_id_set *self, uint64_t id) {
    // The last run that starts at or before `id` decides.
    const struct u64_u64_map_entry *run = nullptr;
    EACH (e, self->runs) {
        if (e->key > id)
            break;
        run = e;
    }
    return run && id <= run->value;
}

// reply.rs:100-112
void compact_id_set_insert(struct compact_id_set *self, uint64_t id) {
    uint64_t end = id;
    if (id != UINT64_MAX) {
        uint64_t joined;
        if (u64_u64_map_remove(&self->runs, id + 1, &joined))
            end = joined;
    }
    struct u64_u64_map_entry *previous = nullptr;
    EACH (e, self->runs) {
        if (e->key > id)
            break;
        previous = e;
    }
    if (previous && (previous->value == UINT64_MAX || previous->value + 1 >= id)) {
        if (end > previous->value)
            previous->value = end;
        return;
    }
    u64_u64_map_put(&self->runs, id, end);
}

// reply.rs:137-145
bool module_door_deliver_reply(struct module_door *self, struct host_coordinator_registry *coordinators,
                               uint64_t request_id, const struct json_slice_result *reply,
                               struct u64_lease_id_pair_list *out, struct door_error *error) {
    struct unit_door_error_result_u64_lease_id_pair_list_pair result =
        module_door_deliver_reply_waking(self, coordinators, request_id, reply);
    if (!result.first.ok) {
        *error = result.first.error;
        return false;
    }
    *out = result.second;
    return true;
}

// reply.rs:149-156
struct unit_door_error_result_u64_lease_id_pair_list_pair module_door_deliver_reply_waking(
    struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id,
    const struct json_slice_result *reply) {
    return module_door_resolve_call(self, coordinators, request_id, reply->ok,
                                    reply->ok ? &reply->value : nullptr);
}

// A call that the door refuses before it changes anything: nothing is woken.
static struct unit_door_error_result_u64_lease_id_pair_list_pair resolve_refused(struct door_error error) {
    return (struct unit_door_error_result_u64_lease_id_pair_list_pair){
        .first = {.ok = false, .error = error}};
}

// reply.rs:209-293
static struct unit_door_error_result_u64_lease_id_pair_list_pair module_door_resolve_call(
    struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id,
    bool mutated, const struct json *value) {
    if (compact_id_set_contains(&self->resolved_calls, request_id))
        return resolve_refused((struct door_error){.kind = DOOR_ERROR_DUPLICATE_RESOLUTION,
                                                   .duplicate_resolution = {request_id}});
    if (lease_manager_is_cancelled(&self->leases, request_id)) {
        u64_pending_call_map_remove(&self->pending_calls, request_id, nullptr);
        return resolve_refused((struct door_error){.kind = DOOR_ERROR_CANCELLED, .cancelled = {request_id}});
    }
    struct pending_call *call = u64_pending_call_map_get(self->pending_calls, request_id);
    if (!call)
        return resolve_refused((struct door_error){.kind = DOOR_ERROR_DUPLICATE_RESOLUTION,
                                                   .duplicate_resolution = {request_id}});
    if (!call->lease.some)
        return resolve_refused(
            (struct door_error){.kind = DOOR_ERROR_LEASE_PENDING, .lease_pending = {request_id}});
    struct lease_id lease = call->lease.value;

    struct unit_door_error_result result = {.ok = true};
    if (value) {
        const struct module_schema *schema = slice_module_schema_map_get(self->schemas, call->package_id);
        const struct schema_index *index = slice_schema_index_map_get(self->schema_indices, call->package_id);
        const struct precomputed_op *pre = slice_precomputed_op_map_get(index->ops, call->operation);
        const struct operation_decl *op = &schema->operations.at[pre->op_idx];
        struct door_error error = {};
        if (!validation_validate_json_value_with_index(schema, index, TEXT("result"), &op->result, value,
                                                       &error))
            return resolve_refused(error);

        const struct response_predicate *failed = nullptr;
        const struct slice_response_predicate_list_map *ops =
            slice_slice_response_predicate_list_map_map_get(self->response_predicates, call->package_id);
        const struct response_predicate_list *preds =
            ops ? slice_response_predicate_list_map_get(*ops, call->operation) : nullptr;
        if (preds) {
            EACH (pred, *preds) {
                if (pred->admission && !predicates_evaluate_response_predicate(pred, call->args, value)) {
                    failed = pred;
                    break;
                }
            }
        }
        if (failed) {
            struct slice reason = format("{}: response predicate `{}` failed for `{}.{}`", PROTOCOL_VIOLATION,
                                         failed->name, call->package_id, call->operation);
            result = (struct unit_door_error_result){
                .ok = false,
                .error = {
                    .kind = DOOR_ERROR_PROTOCOL_VIOLATION,
                    .protocol_violation = {PROTOCOL_VIOLATION, call->package_id, call->operation,
                                           failed->name, reason},
                }};
        }
    }

    struct pending_call finished = *call;
    u64_pending_call_map_remove(&self->pending_calls, request_id, nullptr);
    compact_id_set_insert(&self->resolved_calls, request_id);
    struct u64_lease_id_pair_list woken =
        module_door_release_lease(self, coordinators, lease, mutated && result.ok);
    if (!result.ok && result.error.kind == DOOR_ERROR_PROTOCOL_VIOLATION)
        PUSH(&self->trace, (struct door_trace_event){.kind = DOOR_TRACE_EVENT_CALL_REFUSED,
                                                     .call_refused = {
                                                         .request_id = request_id,
                                                         .package_id = finished.package_id,
                                                         .operation = finished.operation,
                                                         .error = result.error.protocol_violation.reason,
                                                     }});
    else
        PUSH(&self->trace, (struct door_trace_event){.kind = DOOR_TRACE_EVENT_CALL_COMPLETED,
                                                     .call_completed = {
                                                         .request_id = request_id,
                                                         .package_id = finished.package_id,
                                                         .operation = finished.operation,
                                                     }});
    return (struct unit_door_error_result_u64_lease_id_pair_list_pair){.first = result, .second = woken};
}
