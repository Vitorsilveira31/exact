// modules/door/src/lib.rs
#include "door.h"

// lib.rs:69-71
bool door_call_origin_allows_interactive_auth(enum door_call_origin self) {
    return self == DOOR_CALL_ORIGIN_APP || self == DOOR_CALL_ORIGIN_USER_GESTURE;
}

// lib.rs:311-313
void session_grants_allow_capability(struct session_grants *self, struct slice name) {
    slice_set_add(&self->capabilities, name);
}

// The text of an argument, or an InvalidArgument refusal for `key` when it is absent or not text.
static bool grant_text_arg(struct slice_json_map args, struct slice key, struct slice reason,
                           struct slice *text, struct door_error *error) {
    struct json *value = slice_json_map_get(args, key);
    if (value && json_is_text(value, text))
        return true;
    *error = (struct door_error){.kind = DOOR_ERROR_INVALID_ARGUMENT, .invalid_argument = {key, reason}};
    return false;
}

// lib.rs:329-404
bool session_grants_check_spec(const struct session_grants *self, const struct grant_spec *spec,
                               struct slice_json_map args, struct door_error *error) {
    switch (spec->kind) {
    case GRANT_SPEC_CAPABILITY: {
        struct slice name = spec->capability.name;
        if (!slice_set_has(self->capabilities, name)) {
            *error = (struct door_error){.kind = DOOR_ERROR_GRANT_DENIED, .grant_denied = {name}};
            return false;
        }
        if (!slice_equal(name, PROCESS_RUN))
            return true;
        struct slice program = {};
        if (!grant_text_arg(args, PROGRAM, TEXT("expected program name for granted scope check"), &program,
                            error))
            return false;
        if (slice_set_has(self->programs, program))
            return true;
        *error = (struct door_error){.kind = DOOR_ERROR_PROGRAM_DENIED, .program_denied = {name, program}};
        return false;
    }
    case GRANT_SPEC_PATH_PREFIX: {
        struct slice capability = spec->path_prefix.capability;
        struct slice path = {};
        if (!grant_text_arg(args, spec->path_prefix.arg, TEXT("expected path string for granted scope check"),
                            &path, error))
            return false;
        bool allowed = false;
        struct path_prefix_list *prefixes = slice_path_prefix_list_map_get(self->path_prefixes, capability);
        if (prefixes) {
            EACH (prefix, *prefixes) {
                if (path_prefix_covers(prefix, path)) {
                    allowed = true;
                    break;
                }
            }
        }
        if (allowed)
            return true;
        *error = (struct door_error){.kind = DOOR_ERROR_PATH_SCOPE_DENIED,
                                     .path_scope_denied = {capability, path}};
        return false;
    }
    case GRANT_SPEC_URL_ORIGIN: {
        struct slice capability = spec->url_origin.capability;
        struct slice raw = {};
        if (!grant_text_arg(args, spec->url_origin.arg, TEXT("expected URL string for granted scope check"),
                            &raw, error))
            return false;
        struct grants_origin_option parsed = door_parse_origin(raw);
        if (!parsed.some) {
            *error = (struct door_error){.kind = DOOR_ERROR_URL_SCOPE_DENIED,
                                         .url_scope_denied = {capability, raw}};
            return false;
        }
        bool allowed = false;
        struct grants_origin_list *origins = slice_grants_origin_list_map_get(self->url_origins, capability);
        if (origins) {
            EACH (origin, *origins) {
                if (grants_origin_equal(origin, &parsed.value)) {
                    allowed = true;
                    break;
                }
            }
        }
        if (allowed)
            return true;
        *error =
            (struct door_error){.kind = DOOR_ERROR_URL_SCOPE_DENIED, .url_scope_denied = {capability, raw}};
        return false;
    }
    }
    UNREACHABLE("grant spec kind");
}

// lib.rs:461-513
bool module_door_new(uint64_t session_id, uint64_t generation, enum modules_target target,
                     struct module_schema_list schemas, struct session_grants grants, bool active_prewarm,
                     struct module_door *out, struct slice *error) {
    struct module_schema_ref_list refs = {};
    EACH (s, schemas)
        PUSH(&refs, s);
    struct host_support_table support_table = {};
    struct schema_error_list errors = {};
    if (!host_support_table_generate(refs, &support_table, &errors)) {
        struct builder b = {};
        for (uint32_t i = 0; i < errors.count; i++) {
            if (i)
                put(&b, TEXT("; "));
            put(&b, schema_error_text(&errors.at[i]));
        }
        *error = built(&b);
        return false;
    }
    struct slice_module_schema_map schema_map = {};
    struct slice_schema_index_map schema_indices = {};
    EACH (s, schemas) {
        struct schema_index index = schema_index_build(s);
        slice_schema_index_map_put(&schema_indices, s->package_id, index);
        slice_module_schema_map_put(&schema_map, s->package_id, *s);
    }
    *out = (struct module_door){
        .session_id = session_id,
        .generation = generation,
        .target = target,
        .active_prewarm = active_prewarm,
        .schemas = schema_map,
        .schema_indices = schema_indices,
        .support_table = support_table,
        .grants = grants,
    };
    return true;
}

// lib.rs:518-568
bool module_door_bind_package(struct module_door *self, struct slice package_id, struct slice provider,
                              enum door_binding binding, struct slice_set linked_slices, bool runtime_ready,
                              enum permission_state permission, struct door_error *error) {
    if (slice_package_session_binding_map_has(self->bindings, package_id)) {
        *error = (struct door_error){
            .kind = DOOR_ERROR_PROVIDER_FALLBACK_REFUSED,
            .provider_fallback_refused = {package_id, TEXT("package binding is atomic per "
                                                           "session and cannot change "
                                                           "mid-session")}};
        return false;
    }
    if (binding == DOOR_BINDING_REAL) {
        EACH (name, linked_slices) {
            const struct support_row *row = host_support_table_lookup_sorted(&self->support_table, package_id,
                                                                             provider, *name, self->target);
            if (!row) {
                *error = (struct door_error){
                    .kind = DOOR_ERROR_PROVIDER_FALLBACK_REFUSED,
                    .provider_fallback_refused = {
                        package_id, format("unknown slice {:?} on provider {:?}", *name, provider)}};
                return false;
            }
            if (row->status.kind == DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL) {
                *error = (struct door_error){
                    .kind = DOOR_ERROR_PROVIDER_FALLBACK_REFUSED,
                    .provider_fallback_refused = {
                        package_id, format("--bind real refused for unsupported target {} without fallback",
                                           modules_target_as_str(self->target))}};
                return false;
            }
        }
    }
    slice_package_session_binding_map_put(&self->bindings, package_id,
                                          (struct package_session_binding){
                                              .provider = provider,
                                              .binding = binding,
                                              .linked_slices = linked_slices,
                                              .runtime_ready = runtime_ready,
                                              .permission = permission,
                                          });
    return true;
}

// lib.rs:703-728
bool module_door_admit_call(struct module_door *self, struct host_coordinator_registry *coordinators,
                            struct slice package_id, struct slice operation_name, struct slice_json_map args,
                            uint64_t owner, enum door_call_origin origin, bool user_activation,
                            bool foreground, bool from_owner_sync, struct lease_id_option parent_lease,
                            struct u64_option presentation_id, struct call_context_lease_admission_pair *out,
                            struct door_error *error) {
    struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple call = {
        package_id, operation_name, args, {}};
    struct bool_bool_bool_triple gates = {user_activation, foreground, from_owner_sync};
    return module_door_admit_traced(self, coordinators, call, owner, origin, gates, parent_lease,
                                    presentation_id, out, error);
}

// lib.rs:731-773
bool module_door_admit_traced(struct module_door *self, struct host_coordinator_registry *coordinators,
                              struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple arg2,
                              uint64_t owner, enum door_call_origin origin, struct bool_bool_bool_triple arg5,
                              struct lease_id_option parent_lease, struct u64_option presentation_id,
                              struct call_context_lease_admission_pair *out, struct door_error *error) {
    if (self->destroyed) {
        *error = (struct door_error){.kind = DOOR_ERROR_SESSION_DESTROYED,
                                     .session_destroyed = {self->session_id}};
        return false;
    }
    self->next_request_id += 1;
    uint64_t request_id = self->next_request_id;
    if (module_door_admit_call_inner(self, coordinators, request_id, arg2.first, arg2.second, arg2.third,
                                     arg2.fourth, owner, origin, arg5.first, arg5.second, arg5.third,
                                     parent_lease, presentation_id, out, error))
        return true;
    struct builder text = {};
    door_error_debug(&text, error);
    struct door_trace_event event = {
        .kind = DOOR_TRACE_EVENT_CALL_REFUSED,
        .call_refused = {request_id, arg2.first, arg2.second, built(&text)},
    };
    PUSH(&self->trace, event);
    return false;
}
