// One common runtime door for native modules (LLP 1172.008 E1, E2, E3, E4, E7, E9, E11, E12).
#ifndef COMPILER_DOOR_H
#define COMPILER_DOOR_H
#include "../grants/grants.h"
#include "../modules/modules.h"
#include "../model/model.h"
#include "../api/api.h"

struct handle_id {
    uint64_t value;
};

// Atomic per-package session binding resolved at session open (LLP 1172.008 E12).
enum door_binding : uint8_t {
    DOOR_BINDING_DOUBLE,
    DOOR_BINDING_FIXTURE,
    DOOR_BINDING_REAL,
};

struct shared_handle_record {
    struct handle_id id;
    struct slice kind;
    struct slice package_id;
    struct slice provider;
    enum door_binding binding;
    uint64_t session_id;
    uint64_t generation;
    uint32_t ref_count;
};

struct handle_id_shared_handle_record_map {
    struct handle_id_shared_handle_record_map_entry *at;
    uint32_t count, room;
};

struct handle_id_list {
    struct handle_id *at;
    uint32_t count, room;
};

struct handle_table {
    uint64_t next_id;
    struct handle_id_shared_handle_record_map handles;
    struct handle_id_list released_order;
};

struct lease_id {
    uint64_t value;
};

struct waiter_id {
    uint64_t value;
};

enum lease_admission_kind : uint8_t {
    LEASE_ADMISSION_ACQUIRED,
    LEASE_ADMISSION_INHERITED,
    LEASE_ADMISSION_QUEUED,
};
struct lease_admission {
    enum lease_admission_kind kind;
    union {
        struct lease_id acquired;
        struct lease_id inherited;
        struct waiter_id queued;
    };
};

// Explicit checked registry of process-global OS facilities (LLP 1172.017 E2, LLP 1172.008 E2).
// Zero process-wide mutable statics: instances live on the host process and key all state by
// `SessionId`.
struct host_coordinator_registry {
    struct resource_key_coordinator_policy_map policies;
    // Active holders per coordinator resource, keyed by `SessionId`.
    struct resource_key_u64_set_map holders;
};

struct lease_record {
    struct lease_id id;
    uint64_t session_id;
    uint64_t request_id;
    struct resource_key_shared_list resources;
    bool retain_across_callbacks;
    struct slice_set *allowed_reentrant_ops;
    uint32_t depth;
};

struct waiter_record {
    struct waiter_id waiter_id;
    uint64_t session_id;
    uint64_t request_id;
    struct resource_key_shared_list resources;
    bool retain_across_callbacks;
    struct slice_set *allowed_reentrant_ops;
};

struct lease_id_lease_record_map {
    struct lease_id_lease_record_map_entry *at;
    uint32_t count, room;
};

struct resource_key_shared_lease_id_map {
    struct resource_key_shared_lease_id_map_entry *at;
    uint32_t count, room;
};

struct waiter_record_list {
    struct waiter_record *at;
    uint32_t count, room;
};

// Manages globally ordered resource leases, reentrant subset inheritance, and lease-free
// cancellation.
struct lease_manager {
    uint64_t next_lease;
    uint64_t next_waiter;
    struct lease_id_lease_record_map active;
    // Owner lease currently holding each resource (sorted deterministically by
    // `ResourceKey`).
    struct resource_key_shared_lease_id_map resource_owner;
    // Monotonic mutation epoch per resource for `StaleLease` detection on non-reentrant
    // resume.
    struct resource_key_shared_u64_map resource_epoch;
    struct waiter_record_list queue;
    // Cancelled requests recorded without acquiring any resource lease (E2).
    struct u64_set cancelled_requests;
};

enum door_call_origin : uint8_t {
    DOOR_CALL_ORIGIN_APP,
    DOOR_CALL_ORIGIN_USER_GESTURE,
    DOOR_CALL_ORIGIN_TOOL,
    DOOR_CALL_ORIGIN_SYSTEM_WAKE,
    DOOR_CALL_ORIGIN_INTERNAL,
};

// Complete OS permission state machine checked by the door (LLP 1172.008 E7, E12).
enum permission_state : uint8_t {
    PERMISSION_STATE_PROMPT,
    PERMISSION_STATE_GRANTED,
    PERMISSION_STATE_DENIED,
    PERMISSION_STATE_RESTRICTED,
};

struct lease_id_option {
    bool some;
    struct lease_id value;
};

// Immutable per-call context passed explicitly to every operation (LLP 1172.008 E3, E9).
struct call_context {
    uint64_t session_id;
    uint64_t generation;
    uint64_t owner;
    uint64_t request_id;
    enum door_call_origin origin;
    bool user_activation;
    bool foreground;
    struct lease_id_option parent_lease;
    struct u64_option presentation_id;
};

// Mandatory `(session, generation, owner, lease_id)` stamp on outliving callbacks (E4, E9).
struct callback_authority {
    uint64_t session_id;
    uint64_t generation;
    uint64_t owner;
    uint64_t request_id;
    struct lease_id_option lease_id;
};

enum door_error_kind : uint8_t {
    DOOR_ERROR_DECLARED_REFUSAL,
    DOOR_ERROR_UNLINKED,
    DOOR_ERROR_GRANT_DENIED,
    DOOR_ERROR_PROGRAM_DENIED,
    DOOR_ERROR_PATH_SCOPE_DENIED,
    DOOR_ERROR_URL_SCOPE_DENIED,
    DOOR_ERROR_USER_ACTIVATION_REQUIRED,
    DOOR_ERROR_FOREGROUND_REQUIRED,
    DOOR_ERROR_INVALID_ARGUMENT,
    DOOR_ERROR_BUSY,
    DOOR_ERROR_LEASE_PENDING,
    DOOR_ERROR_STALE_LEASE,
    DOOR_ERROR_REENTRANCY_ERROR,
    DOOR_ERROR_CANCELLED,
    DOOR_ERROR_OVERFLOW_ERROR,
    DOOR_ERROR_COMMIT_REFUSED,
    DOOR_ERROR_HANDLE_MISMATCH,
    DOOR_ERROR_SESSION_DESTROYED,
    DOOR_ERROR_SYNC_MAIN_CALL_REFUSED,
    DOOR_ERROR_PROVIDER_FALLBACK_REFUSED,
    DOOR_ERROR_CALLBACK_STALE,
    DOOR_ERROR_DUPLICATE_RESOLUTION,
    DOOR_ERROR_PROTOCOL_VIOLATION,
    DOOR_ERROR_CUSTOM,
};
// Typed door refusal and runtime failure codes (P13, E2, E4, E7, E9, E11, E12, LLP 1196 D4).
struct door_error {
    enum door_error_kind kind;
    union {
        struct {
            struct slice package_id;
            struct slice reason;
        } declared_refusal;
        struct {
            struct slice package_id;
            struct slice slice;
        } unlinked;
        struct {
            struct slice capability;
        } grant_denied;
        struct {
            struct slice capability;
            struct slice program;
        } program_denied;
        struct {
            struct slice capability;
            struct slice path;
        } path_scope_denied;
        struct {
            struct slice capability;
            struct slice url;
        } url_scope_denied;
        struct {
            struct slice operation;
        } user_activation_required;
        struct {
            struct slice operation;
        } foreground_required;
        struct {
            struct slice field;
            struct slice reason;
        } invalid_argument;
        struct {
            struct slice resource;
        } busy;
        struct {
            uint64_t request_id;
        } lease_pending;
        struct {
            uint64_t lease_id;
        } stale_lease;
        struct {
            struct slice reason;
        } reentrancy_error;
        struct {
            uint64_t request_id;
        } cancelled;
        struct {
            size_t capacity;
        } overflow_error;
        struct {
            struct slice cause;
        } commit_refused;
        struct {
            struct slice reason;
        } handle_mismatch;
        struct {
            uint64_t session_id;
        } session_destroyed;
        struct {
            struct slice operation;
        } sync_main_call_refused;
        struct {
            struct slice package_id;
            struct slice reason;
        } provider_fallback_refused;
        struct {
            struct callback_authority authority;
        } callback_stale;
        struct {
            uint64_t request_id;
        } duplicate_resolution;
        struct {
            struct slice code;
            struct slice package_id;
            struct slice operation;
            struct slice predicate;
            struct slice reason;
        } protocol_violation;
        struct {
            struct slice code;
            struct slice message;
        } custom;
    };
};

enum door_trace_event_kind : uint8_t {
    DOOR_TRACE_EVENT_CALL_ADMITTED,
    DOOR_TRACE_EVENT_CALL_REFUSED,
    DOOR_TRACE_EVENT_CALL_COMPLETED,
    DOOR_TRACE_EVENT_CALL_CANCELLED,
    DOOR_TRACE_EVENT_CALLBACK_INVOKED,
    DOOR_TRACE_EVENT_CALLBACK_DROPPED_STALE,
    DOOR_TRACE_EVENT_PUBLISHED,
    DOOR_TRACE_EVENT_VIEW_COMMAND_RECORDED,
    DOOR_TRACE_EVENT_VIEW_COMMAND_DELIVERED,
    DOOR_TRACE_EVENT_VIEW_COMMAND_DISCARDED,
    DOOR_TRACE_EVENT_DURABLE_ISSUED,
    DOOR_TRACE_EVENT_DURABLE_SETTLED,
    DOOR_TRACE_EVENT_ACTIVATION_DEFERRED_PREWARM,
    DOOR_TRACE_EVENT_ACTIVATION_STARTED,
    DOOR_TRACE_EVENT_BUSY_STARTED,
    DOOR_TRACE_EVENT_BUSY_ENDED,
    DOOR_TRACE_EVENT_SESSION_DESTROYED,
};
// Closed door-alphabet trace event recorded across `double`, `fixture`, and `real` for parity
// (E12).
struct door_trace_event {
    enum door_trace_event_kind kind;
    union {
        struct {
            uint64_t request_id;
            struct slice package_id;
            struct slice operation;
            enum door_binding binding;
            bool inherited_lease;
        } call_admitted;
        struct {
            uint64_t request_id;
            struct slice package_id;
            struct slice operation;
            struct slice error;
        } call_refused;
        struct {
            uint64_t request_id;
            struct slice package_id;
            struct slice operation;
        } call_completed;
        struct {
            uint64_t request_id;
        } call_cancelled;
        struct {
            struct callback_authority authority;
            struct slice callback_name;
        } callback_invoked;
        struct {
            struct callback_authority authority;
            struct slice callback_name;
        } callback_dropped_stale;
        struct {
            struct slice package_id;
            struct slice name;
        } published;
        struct {
            uint64_t command_seq;
            struct slice command_name;
        } view_command_recorded;
        struct {
            uint64_t command_seq;
            struct slice command_name;
        } view_command_delivered;
        struct {
            uint64_t command_seq;
            struct slice command_name;
        } view_command_discarded;
        struct {
            uint64_t operation_id;
            struct slice idempotency_key;
            enum recovery recovery;
        } durable_issued;
        struct {
            uint64_t operation_id;
            bool ok;
        } durable_settled;
        struct {
            struct slice package_id;
            struct slice root_id;
        } activation_deferred_prewarm;
        struct {
            struct slice package_id;
            struct slice root_id;
        } activation_started;
        struct {
            uint64_t token;
            struct slice label;
        } busy_started;
        struct {
            uint64_t token;
        } busy_ended;
        struct {
            uint64_t session_id;
        } session_destroyed;
    };
};

// Session-scoped grant table enforced by the door (LLP 1172.008 E11).
struct session_grants {
    struct slice_set capabilities;
    struct slice_path_prefix_list_map path_prefixes;
    struct slice_grants_origin_list_map url_origins;
    // What a call that requires `process.run` may start.
    struct slice_set programs;
};

// Active call record tracked inside the door for single-resolution and cancellation enforcement.
struct pending_call {
    struct call_context context;
    struct slice package_id;
    struct slice provider;
    struct slice operation;
    struct slice_json_map args;
    struct lease_id_option lease;
    struct u64_option durable_op_id;
};

struct package_session_binding {
    struct slice provider;
    enum door_binding binding;
    struct slice_set linked_slices;
    bool runtime_ready;
    enum permission_state permission;
};

struct slice_schema_index_map {
    struct slice_schema_index_map_entry *at;
    uint32_t count, room;
};

struct slice_package_session_binding_map {
    struct slice_package_session_binding_map_entry *at;
    uint32_t count, room;
};

struct view_command_intent_list {
    struct view_command_intent *at;
    uint32_t count, room;
};

struct view_incarnation_set {
    struct view_incarnation *at;
    uint32_t count, room;
};

struct discarded_view_command_list {
    struct discarded_view_command *at;
    uint32_t count, room;
};

// Manages Gate 1 (commit-acceptance recording), Gate 2 (mount-revision delivery), incarnation
// retirement / plan reload discard, and closed replay semantics.
struct view_command_gate {
    uint64_t next_seq;
    // Pending undelivered intents waiting for mount-revision acknowledgement.
    struct view_command_intent_list pending;
    // Journal of accepted intents eligible for checkpoint/journal rebuild replay.
    struct view_command_intent_list journal;
    // Retired view incarnations whose undelivered commands are immediately discarded.
    struct view_incarnation_set retired;
    // Turn-record log of discarded commands (P13, E4).
    struct discarded_view_command_list discarded;
};

// Turn-snapshotted published values read synchronously by the engine and `measure()` without
// acquiring any reservation or executing module code (LLP 1172.008 E2).
struct published_snapshots {
    struct slice_slice_pair_json_map staged;
    struct slice_slice_pair_json_map frozen;
};

struct u64_pending_call_map {
    struct u64_pending_call_map_entry *at;
    uint32_t count, room;
};

// Inclusive runs of resolved requests. A refusal or cancellation leaves a gap, so the next run
// must compact even if that gap never closes.
struct compact_id_set {
    struct u64_u64_map runs;
};

struct door_trace_event_list {
    struct door_trace_event *at;
    uint32_t count, room;
};

// Session-scoped runtime module door (LLP 1172.008 E1–E12, P12 zero global state).
struct module_door {
    uint64_t session_id;
    uint64_t generation;
    enum modules_target target;
    bool active_prewarm;
    bool destroyed;
    uint64_t next_request_id;
    uint64_t next_busy_token;
    uint64_t next_durable_op_id;
    struct slice_module_schema_map schemas;
    struct slice_schema_index_map schema_indices;
    struct host_support_table support_table;
    struct slice_package_session_binding_map bindings;
    struct session_grants grants;
    struct lease_manager leases;
    struct view_command_gate views;
    struct published_snapshots snapshots;
    struct handle_table handles;
    struct u64_pending_call_map pending_calls;
    struct compact_id_set resolved_calls;
    struct u64_slice_map active_busy;
    struct slice_slice_pair_list deferred_boot_roots;
    struct slice_slice_set_map started_roots;
    struct slice_durable_completion_map durable_results;
    struct slice_slice_response_predicate_list_map_map response_predicates;
    struct door_trace_event_list trace;
};

struct precomputed_op {
    size_t op_idx;
    struct size_option slice_idx;
    struct resource_key_shared_list resources;
    struct slice_set *allowed_reentrant_ops;
};

struct slice_precomputed_op_map {
    struct slice_precomputed_op_map_entry *at;
    uint32_t count, room;
};

struct schema_index {
    struct slice_precomputed_op_map ops;
    struct slice_size_map enums;
    struct slice_size_map shapes;
};

enum field_path_kind : uint8_t {
    FIELD_PATH_ROOT,
    FIELD_PATH_NESTED,
};
struct field_path {
    enum field_path_kind kind;
    union {
        struct slice root;
        struct {
            const struct field_path *first;
            struct slice second;
        } nested;
    };
};

// Identity of a mounted native view incarnation targeted by `view.send(cmd)`.
struct view_incarnation {
    uint64_t session_id;
    uint64_t generation;
    uint64_t view_id;
    uint64_t incarnation;
};

// Door-level recorded `view.send(cmd)` intent (Gate 1: commit acceptance).
struct view_command_intent {
    uint64_t command_seq;
    struct view_incarnation target;
    uint64_t required_mount_revision;
    struct slice command_name;
    struct json payload;
    enum view_replay_policy replay;
};

struct discarded_view_command {
    uint64_t command_seq;
    struct view_incarnation target;
    struct slice command_name;
    struct slice reason;
};

struct waiter_id_u64_lease_id_triple_list {
    struct waiter_id_u64_lease_id_triple *at;
    uint32_t count, room;
};

struct waiter_id_u64_lease_id_triple {
    struct waiter_id first;
    uint64_t second;
    struct lease_id third;
};

struct u64_lease_id_pair_list {
    struct u64_lease_id_pair *at;
    uint32_t count, room;
};

struct u64_lease_id_pair {
    uint64_t first;
    struct lease_id second;
};

struct unit_door_error_result {
    bool ok;
    union {
        struct door_error error;
    };
};

struct unit_door_error_result_u64_lease_id_pair_list_pair {
    struct unit_door_error_result first;
    struct u64_lease_id_pair_list second;
};

struct call_context_lease_admission_pair {
    struct call_context first;
    struct lease_admission second;
};

struct slice_precomputed_op_map_entry {
    struct slice key;
    struct precomputed_op value;
};

struct lease_id_lease_record_map_entry {
    struct lease_id key;
    struct lease_record value;
};

struct resource_key_shared_lease_id_map_entry {
    struct resource_key *key;
    struct lease_id value;
};

struct slice_schema_index_map_entry {
    struct slice key;
    struct schema_index value;
};

struct slice_package_session_binding_map_entry {
    struct slice key;
    struct package_session_binding value;
};

struct handle_id_shared_handle_record_map_entry {
    struct handle_id key;
    struct shared_handle_record value;
};

struct u64_pending_call_map_entry {
    uint64_t key;
    struct pending_call value;
};

#include "support.h"
#include "debug.h"

// ---- modules/door/src/bytes.rs -----------------------------------------------------------------

// Checks the typed buffers of a call against `op`'s arguments.
bool bytes_validate_byte_args(const struct operation_decl *op, struct slice_json_map args, struct slice_u8_list_pair_list bytes, struct door_error *error);
// ---- modules/door/src/handles.rs ---------------------------------------------------------------

struct handle_id_list handle_table_destroy_session(struct handle_table *self, uint64_t session_id);
// ---- modules/door/src/lease.rs -----------------------------------------------------------------

void host_coordinator_registry_destroy_session(struct host_coordinator_registry *self, uint64_t session_id);
bool lease_manager_admit_shared(struct lease_manager *self, struct host_coordinator_registry *coordinators, uint64_t session_id, uint64_t request_id, struct slice operation_name, struct resource_key_shared_list resources, enum contention_policy contention, bool retain_across_callbacks, struct slice_set *allowed_reentrant_ops, struct lease_id_option parent_lease, struct lease_admission *out, struct door_error *error);
// Completes a nested inherited step or releases an outer lease, waking eligible queued waiters.
struct waiter_id_u64_lease_id_triple_list lease_manager_release(struct lease_manager *self, struct host_coordinator_registry *coordinators, struct lease_id lease_id, bool mutated);
bool lease_manager_is_cancelled(const struct lease_manager *self, uint64_t request_id);
void lease_manager_destroy_session(struct lease_manager *self, struct host_coordinator_registry *coordinators, uint64_t session_id);
// ---- modules/door/src/lib.rs -------------------------------------------------------------------

// Whether this origin may carry genuine user activation for interactive prompts/auth UI.
// Non-interactive origins (`Tool`, `SystemWake`, `Internal`) are never permitted to open
// interactive sessions even if a caller passes `user_activation = true`.
bool door_call_origin_allows_interactive_auth(enum door_call_origin self);
// Closed refusal row code for failed admission `response_predicates` at `deliver` (`LLP 1196`
// D4).
#define PROTOCOL_VIOLATION TEXT("protocol.violation")
void session_grants_allow_capability(struct session_grants *self, struct slice name);
bool session_grants_check_spec(const struct session_grants *self, const struct grant_spec *spec, struct slice_json_map args, struct door_error *error);
bool module_door_new(uint64_t session_id, uint64_t generation, enum modules_target target, struct module_schema_list schemas, struct session_grants grants, bool active_prewarm, struct module_door *out, struct slice *error);
// Resolves one package's session binding atomically at session open (never changed mid-session).
// When `binding == Binding::Real`, refuses immediately if the target is unsupported rather than
// silently falling back to a double (LLP 1172.008 E12).
bool module_door_bind_package(struct module_door *self, struct slice package_id, struct slice provider, enum door_binding binding, struct slice_set linked_slices, bool runtime_ready, enum permission_state permission, struct door_error *error);
// Admits an operation call through the single common door before any provider executes (E2, E3,
// E7, E11, E12).
bool module_door_admit_call(struct module_door *self, struct host_coordinator_registry *coordinators, struct slice package_id, struct slice operation_name, struct slice_json_map args, uint64_t owner, enum door_call_origin origin, bool user_activation, bool foreground, bool from_owner_sync, struct lease_id_option parent_lease, struct u64_option presentation_id, struct call_context_lease_admission_pair *out, struct door_error *error);
bool module_door_admit_traced(struct module_door *self, struct host_coordinator_registry *coordinators, struct slice_slice_slice_json_map_slice_u8_list_pair_list_tuple arg2, uint64_t owner, enum door_call_origin origin, struct bool_bool_bool_triple arg5, struct lease_id_option parent_lease, struct u64_option presentation_id, struct call_context_lease_admission_pair *out, struct door_error *error);
bool module_door_admit_call_inner(struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id, struct slice package_id, struct slice operation_name, struct slice_json_map args, struct slice_u8_list_pair_list bytes, uint64_t owner, enum door_call_origin origin, bool user_activation, bool foreground, bool from_owner_sync, struct lease_id_option parent_lease, struct u64_option presentation_id, struct call_context_lease_admission_pair *out, struct door_error *error);
// Releases `lease` and hands each lease it frees to the queued call it was granted to.
struct u64_lease_id_pair_list module_door_release_lease(struct module_door *self, struct host_coordinator_registry *coordinators, struct lease_id lease, bool mutated);
// Deterministic teardown (`destroy()`): releases all leases, coordinators, handles, and rejects
// any subsequent calls or stale callbacks on this session (LLP 1172.008 E9).
struct handle_id_list module_door_destroy(struct module_door *self, struct host_coordinator_registry *coordinators);
size_t module_door_pending_call_count(const struct module_door *self);
struct grants_origin_option door_parse_origin(struct slice url);
// ---- modules/door/src/reply.rs -----------------------------------------------------------------

struct schema_index schema_index_build(const struct module_schema *schema);
bool compact_id_set_contains(const struct compact_id_set *self, uint64_t id);
void compact_id_set_insert(struct compact_id_set *self, uint64_t id);
// Delivers a reply through the door, enforcing all `admission` relational `response_predicates`
// fail-closed with `protocol.violation` before committing completion (`LLP 1196` D4). Callers
// that can wake waiters must use `deliver_reply_waking`.
bool module_door_deliver_reply(struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id, const struct json_slice_result *reply, struct u64_lease_id_pair_list *out, struct door_error *error);
// `deliver_reply`, returning the calls woken by the released lease whether the reply was accepted
// or refused by a response predicate, so a host runs them either way.
struct unit_door_error_result_u64_lease_id_pair_list_pair module_door_deliver_reply_waking(struct module_door *self, struct host_coordinator_registry *coordinators, uint64_t request_id, const struct json_slice_result *reply);
// ---- modules/door/src/validation.rs ------------------------------------------------------------

bool validation_validate_operation_args(const struct module_schema *schema, const struct schema_index *index, const struct operation_decl *op, struct slice_json_map args, struct slice_u8_list_pair_list bytes, struct door_error *error);
void field_path_put(struct builder *b, struct field_path self);
static inline struct slice field_path_text(struct field_path self) {
    struct builder b = {};
    field_path_put(&b, self);
    return built(&b);
}
bool validation_validate_json_value_with_index(const struct module_schema *schema, const struct schema_index *index, struct slice field, const struct type_ref *ty, const struct json *val, struct door_error *error);
#endif
