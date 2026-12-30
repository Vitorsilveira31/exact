// Contract-typed native module schema IR, validator, digests, host-support table, closure-scoped
// packaging solver, and multi-target code generator (LLP 1172.008 E1, E2, E3, E4, E7, E8, E10,
// E11, E13, E14).
#ifndef COMPILER_MODULES_H
#define COMPILER_MODULES_H
#include "../helpers/helpers.h"

// How much of the map an app links. Points and positions each extend Layers independently.
enum level : uint8_t {
    LEVEL_CAMERA,
    // Markers, lines and areas.
    LEVEL_LAYERS,
    // The points of a file.
    LEVEL_POINTS,
    LEVEL_USER,
    LEVEL_POINTS_AND_USER,
};

// A validated library component. Filters contain only the canonical XML of admitted actions,
// categories and URI data.
struct android_component {
    struct slice element;
    struct slice name;
    struct slice_slice_map attributes;
    struct slice_slice_map metadata;
    // `<property>` elements, whose values are free text.
    struct slice_slice_map properties;
    struct slice_list filters;
};

struct modules_enum_decl_ref_list {
    const struct modules_enum_decl **at;
    uint32_t count, room;
};

struct modules_shape_decl_ref_list {
    const struct modules_shape_decl **at;
    uint32_t count, room;
};

// Reachable ID entities in lexical order and enums and shapes in declaration order.
struct reachable_types {
    struct slice_set ids;
    struct modules_enum_decl_ref_list enums;
    struct modules_shape_decl_ref_list shapes;
};

enum decl_source_kind : uint8_t {
    DECL_SOURCE_ID,
    DECL_SOURCE_ENUM,
    DECL_SOURCE_SHAPE,
    DECL_SOURCE_OP_ARGS,
    DECL_SOURCE_OP_CALLBACK,
    DECL_SOURCE_STREAM_ARGS,
    DECL_SOURCE_SLICE_INTERFACE,
    DECL_SOURCE_SLICE_TRAIT,
    DECL_SOURCE_PROVIDER,
    DECL_SOURCE_VIEW,
    DECL_SOURCE_SHARED_TYPES_FILE,
    DECL_SOURCE_SLICE_FILE,
};
struct decl_source {
    enum decl_source_kind kind;
    union {
        struct slice id;
        struct slice enum_;
        struct slice shape;
        struct {
            struct slice first;
            struct slice second;
        } op_args;
        struct {
            struct slice first;
            struct slice second;
            struct slice third;
        } op_callback;
        struct {
            struct slice first;
            struct slice second;
        } stream_args;
        struct slice slice_interface;
        struct slice slice_trait;
        struct slice provider;
        struct slice view;
        struct slice slice_file;
    };
};

enum codegen_language : uint8_t {
    CODEGEN_LANGUAGE_SWIFT,
    CODEGEN_LANGUAGE_KOTLIN,
    CODEGEN_LANGUAGE_RUST,
};

struct swift_type {
    const struct type_ref *first;
    bool second;
};

enum linux_access : uint8_t {
    LINUX_ACCESS_PLAIN,
    LINUX_ACCESS_CLIPBOARD_WRITE,
    LINUX_ACCESS_CAMERA,
};

enum names_position_kind : uint8_t {
    NAMES_POSITION_TYPE,
    NAMES_POSITION_NUMBER_TYPE,
    NAMES_POSITION_LIST_TYPE,
    NAMES_POSITION_OPTIONAL_TYPE,
    NAMES_POSITION_BYTES_TYPE,
    NAMES_POSITION_HANDLE_TYPE,
    NAMES_POSITION_ENUM_PROTOCOL,
    NAMES_POSITION_STREAM_LOOP,
    NAMES_POSITION_STREAM_SOURCE,
    NAMES_POSITION_VIEW_BASE,
    NAMES_POSITION_PRESENTATION,
    NAMES_POSITION_EFFECT,
    NAMES_POSITION_TYPE_KEYWORD,
    NAMES_POSITION_MEMBER,
    NAMES_POSITION_PAYLOAD_CASE,
    NAMES_POSITION_RECORD_RESULT,
    NAMES_POSITION_VIEW_TYPE,
    NAMES_POSITION_COMMAND_TYPE,
    NAMES_POSITION_ARGUMENT,
    NAMES_POSITION_VALIDATION,
    NAMES_POSITION_PROPERTY,
    NAMES_POSITION_FIELD,
    NAMES_POSITION_COMMAND_ARGUMENT,
    NAMES_POSITION_OPERATION,
    NAMES_POSITION_METHOD,
    NAMES_POSITION_VALUE,
    NAMES_POSITION_CASE,
};
struct names_position {
    enum names_position_kind kind;
    union {
        enum linux_access effect;
    };
};

struct names_position_slice_list_pair_list {
    struct names_position_slice_list_pair *at;
    uint32_t count, room;
};

struct names_host {
    struct slice language;
    struct slice_list keywords;
    struct names_position_slice_list_pair_list conflicts;
};

struct modules_names_scope {
    struct slice_slice_pair_slice_map value;
};

// The host in a refusal, and whether its calls carry bytes, and optional arguments and lists.
struct service_host {
    struct slice name;
    bool bytes;
    bool nested;
};

// Every host target in the native module support matrix (LLP 1172.008 E7).
enum modules_target : uint8_t {
    MODULES_TARGET_IOS,
    MODULES_TARGET_MACOS,
    MODULES_TARGET_TVOS,
    MODULES_TARGET_ANDROID,
    MODULES_TARGET_WEB,
    MODULES_TARGET_LINUX,
    MODULES_TARGET_WINDOWS,
};

// Target-specific prefix of the canonical `(provider, slice, target)` projection. Combined with
// `SliceProviderTail`, its serialized bytes match the full projection exactly.
struct target_schema_prefix {
    uint32_t schema_version;
    struct slice package_id;
    struct slice provider;
    struct slice slice;
    enum modules_target target;
    const struct target_support *target_support;
};

struct bundle_contribution_list {
    struct bundle_contribution *at;
    uint32_t count, room;
};

struct operation_decl_ref_list {
    const struct operation_decl **at;
    uint32_t count, room;
};

struct published_value_decl_ref_list {
    const struct published_value_decl **at;
    uint32_t count, room;
};

struct stream_decl_ref_list {
    const struct stream_decl **at;
    uint32_t count, room;
};

struct view_decl_ref_list {
    const struct view_decl **at;
    uint32_t count, room;
};

struct activation_root_ref_list {
    const struct activation_root **at;
    uint32_t count, room;
};

// Target-invariant tail shared across all targets of a `(provider, slice)` pair.
struct slice_provider_tail {
    const struct slice_decl *slice_decl;
    struct bundle_contribution_list provider_contributions;
    struct slice_list provider_required_config_keys;
    struct operation_decl_ref_list operations;
    struct published_value_decl_ref_list published_values;
    struct stream_decl_ref_list streams;
    struct view_decl_ref_list views;
    struct activation_root_ref_list activation_roots;
    struct modules_shape_decl_ref_list shapes;
    struct modules_enum_decl_ref_list enums;
};

// Pre-sorted slice-scoped items reused across all `(provider, target)` digests of one slice.
struct slice_digest_inputs {
    struct slice package_id;
    const struct slice_decl *slice_decl;
    struct operation_decl_ref_list operations;
    struct published_value_decl_ref_list published_values;
    struct stream_decl_ref_list streams;
    struct view_decl_ref_list views;
    struct activation_root_ref_list activation_roots;
    struct modules_shape_decl_ref_list shapes;
    struct modules_enum_decl_ref_list enums;
};

// Whether a module is a first-party toolchain package or an app-local module (LLP 1172.008 E13).
enum modules_module_kind : uint8_t {
    MODULES_MODULE_KIND_FIRST_PARTY,
    MODULES_MODULE_KIND_APP_LOCAL,
};

// Distribution profile governing store-vs-direct admission (LLP 1172.014 E7, LLP 1172.008.000
// §3.4).
enum distribution_profile : uint8_t {
    DISTRIBUTION_PROFILE_DIRECT,
    DISTRIBUTION_PROFILE_APP_STORE,
    DISTRIBUTION_PROFILE_PLAY,
    DISTRIBUTION_PROFILE_ENTERPRISE,
    DISTRIBUTION_PROFILE_APP_DROP,
    DISTRIBUTION_PROFILE_MICROSOFT_STORE,
    DISTRIBUTION_PROFILE_FLATPAK,
};

// Operation execution affinity (LLP 1172.008 E2).
enum execution_affinity : uint8_t {
    // Runs on the platform main thread (UI views and UI framework operations).
    EXECUTION_AFFINITY_MAIN,
    // Runs on the module's bounded executor pool off main.
    EXECUTION_AFFINITY_POOL,
};

// Contention behavior for non-reentrant contenders on a busy resource (LLP 1172.008 E2).
enum contention_policy : uint8_t {
    CONTENTION_POLICY_QUEUE,
    CONTENTION_POLICY_BUSY,
};

// Contention behavior for a registered process-global OS coordinator (LLP 1172.008 E2, LLP
// 1172.017 E2).
enum coordinator_policy : uint8_t {
    COORDINATOR_POLICY_SHARE,
    COORDINATOR_POLICY_EXCLUSIVE_LEASE,
    COORDINATOR_POLICY_REFUSE_SECOND,
};

enum stream_contract_kind : uint8_t {
    STREAM_CONTRACT_LATEST_VALUE,
    STREAM_CONTRACT_LOSSLESS,
    STREAM_CONTRACT_LOSS_TOLERANT,
};
// Three explicit stream delivery contracts over the session clock (LLP 1172.008 E4).
struct stream_contract {
    enum stream_contract_kind kind;
    union {
        struct {
            uint32_t window_ms;
        } latest_value;
        struct {
            uint32_t capacity;
        } lossless;
        struct {
            uint32_t capacity;
        } loss_tolerant;
    };
};

// Closed replay policy governing journal rebuild and checkpoint restore for `view.send(cmd)` (LLP
// 1172.008 E4).
enum view_replay_policy : uint8_t {
    VIEW_REPLAY_POLICY_ONCE,
    VIEW_REPLAY_POLICY_REPLAY_SAFE,
    VIEW_REPLAY_POLICY_COALESCE_LATEST,
};

// Crash-recovery contract for `Durable` operations (LLP 1172.005 E11, LLP 1172.009 E15).
enum recovery_kind : uint8_t {
    RECOVERY_KIND_IDEMPOTENT,
    RECOVERY_KIND_UNKNOWN,
};

// Qualification receipt class per slice and target (LLP 1172.008 E7).
enum receipt_class : uint8_t {
    RECEIPT_CLASS_UNATTENDED,
    RECEIPT_CLASS_ATTENDED,
    RECEIPT_CLASS_PERIPHERAL_RIG,
};

// Resource identity ordered globally by `(package_id, resource_name)` (LLP 1172.008 E2).
struct resource_key {
    struct slice package_id;
    struct slice resource_name;
};

enum type_ref_kind : uint8_t {
    TYPE_REF_ID,
    TYPE_REF_UNIT,
    TYPE_REF_BOOL,
    TYPE_REF_INT,
    TYPE_REF_FLOAT,
    TYPE_REF_STRING,
    TYPE_REF_BYTES,
    TYPE_REF_OPTION,
    TYPE_REF_LIST,
    TYPE_REF_HANDLE,
    TYPE_REF_NAMED,
};
// Contract-typed field/value type reference (LLP 1172.008 E3).
struct type_ref {
    enum type_ref_kind kind;
    union {
        // A Contract identifier with a string carrier on the wire.
        struct {
            struct slice entity;
        } id;
        struct {
            struct i64_option min;
            struct i64_option max;
        } int_;
        struct {
            struct f64_option min;
            struct f64_option max;
        } float_;
        struct {
            struct u32_option max_bytes;
        } string;
        struct {
            struct u32_option max_bytes;
        } bytes;
        struct {
            struct type_ref *inner;
        } option;
        struct {
            struct type_ref *item;
            struct u32_option max_len;
        } list;
        // Owned or borrowed runtime-held native object handle (LLP 1172.008 E9).
        struct {
            struct slice handle_kind;
            bool borrowed;
        } handle;
        // Reference to a declared `ShapeDecl` or `EnumDecl` in the same schema.
        struct {
            struct slice name;
        } named;
    };
};

struct field_decl {
    struct slice name;
    struct type_ref ty;
    bool optional;
    struct slice doc;
};

struct field_decl_list {
    struct field_decl *at;
    uint32_t count, room;
};

struct modules_shape_decl {
    struct slice name;
    struct field_decl_list fields;
    struct slice doc;
};

struct modules_enum_decl {
    struct slice name;
    struct slice_list members;
    struct slice doc;
};

struct callback_decl {
    struct slice name;
    struct field_decl_list args;
    struct type_ref result;
    uint32_t budget_ms;
    // Operations permitted to be invoked reentrantly while this callback executes under a
    // retained outer lease (LLP 1172.008 E2).
    struct slice_list allowed_reentrant_ops;
};

struct resource_key_list {
    struct resource_key *at;
    uint32_t count, room;
};

struct callback_decl_list {
    struct callback_decl *at;
    uint32_t count, room;
};

struct recovery_kind_option {
    bool some;
    enum recovery_kind value;
};

struct grant_spec_list {
    struct grant_spec *at;
    uint32_t count, room;
};

struct operation_decl {
    struct slice name;
    struct slice slice;
    enum execution_affinity affinity;
    // A resource may repeat this one-shot operation when its arguments change.
    bool read_only;
    // Owner threads may never synchronously call a `Main`-affinity operation (LLP 1172.008
    // E2).
    bool sync_from_owner;
    struct field_decl_list args;
    struct type_ref result;
    struct slice_list errors;
    struct resource_key_list resources;
    struct slice_list coordinators;
    enum contention_policy contention;
    // Whether this operation retains its lease across declared callbacks for subset-bounded
    // reentrancy (LLP 1172.008 E2).
    bool retain_lease_across_callbacks;
    struct callback_decl_list callbacks;
    // If present, this operation issues a `Durable` capability rather than one-shot UI work.
    struct recovery_kind_option durable;
    struct grant_spec_list grants;
    bool requires_user_activation;
    bool requires_foreground;
    struct slice doc;
};

struct published_value_decl {
    struct slice name;
    struct slice slice;
    struct type_ref ty;
    struct slice doc;
};

struct stream_decl {
    struct slice name;
    struct slice slice;
    struct field_decl_list args;
    struct type_ref item;
    struct stream_contract contract;
    struct grant_spec_list grants;
    struct slice doc;
};

struct view_command_decl {
    struct slice name;
    struct field_decl_list args;
    // What the view answers its caller. Only a `once` command can answer, because a replay
    // has no caller.
    struct type_ref result;
    enum view_replay_policy replay;
    struct slice doc;
};

struct view_event_decl {
    struct slice name;
    struct type_ref payload;
    struct slice doc;
};

struct view_command_decl_list {
    struct view_command_decl *at;
    uint32_t count, room;
};

struct view_event_decl_list {
    struct view_event_decl *at;
    uint32_t count, room;
};

struct view_decl {
    struct slice name;
    struct slice slice;
    struct field_decl_list props;
    struct view_command_decl_list commands;
    struct view_event_decl_list events;
    struct grant_spec_list grants;
    struct slice doc;
};

enum grant_spec_kind : uint8_t {
    GRANT_SPEC_CAPABILITY,
    GRANT_SPEC_PATH_PREFIX,
    GRANT_SPEC_URL_ORIGIN,
};
struct grant_spec {
    enum grant_spec_kind kind;
    union {
        struct {
            struct slice name;
        } capability;
        struct {
            struct slice capability;
            struct slice arg;
        } path_prefix;
        struct {
            struct slice capability;
            struct slice arg;
        } url_origin;
    };
};

enum activation_kind : uint8_t {
    ACTIVATION_KIND_BOOT,
    ACTIVATION_KIND_DELEGATE_HOOK,
    ACTIVATION_KIND_BACKGROUND_WAKE,
};

struct activation_root {
    struct slice id;
    struct slice slice;
    enum activation_kind kind;
    bool prewarm_safe;
    struct slice_option delegate_hook;
};

enum bundle_contribution_kind : uint8_t {
    BUNDLE_CONTRIBUTION_ENTITLEMENT,
    BUNDLE_CONTRIBUTION_INFO_PLIST,
    BUNDLE_CONTRIBUTION_PRIVACY_MANIFEST,
    BUNDLE_CONTRIBUTION_XCFRAMEWORK,
    BUNDLE_CONTRIBUTION_SWIFT_PM,
    BUNDLE_CONTRIBUTION_ANDROID_PERMISSION,
    BUNDLE_CONTRIBUTION_ANDROID_FEATURE,
    BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION,
    BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE,
    BUNDLE_CONTRIBUTION_ANDROID_METADATA,
    BUNDLE_CONTRIBUTION_ANDROID_APPLICATION,
    BUNDLE_CONTRIBUTION_ANDROID_COMPONENT,
    BUNDLE_CONTRIBUTION_ANDROID_FOREGROUND_SERVICE,
    BUNDLE_CONTRIBUTION_ANDROID_MAVEN_REPO,
    BUNDLE_CONTRIBUTION_APP_GROUP,
    BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE,
    BUNDLE_CONTRIBUTION_OS_EXTENSION,
    BUNDLE_CONTRIBUTION_APP_INTENTS_METADATA,
    BUNDLE_CONTRIBUTION_ADAPTER_SOURCES,
    BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT,
};
// Bundle and extension contributions declared per capability slice / provider (LLP 1172.008 E10).
struct bundle_contribution {
    enum bundle_contribution_kind kind;
    union {
        struct {
            struct slice key;
            struct slice value;
            bool privileged;
        } entitlement;
        struct {
            struct slice key;
            struct slice value;
        } info_plist;
        struct {
            struct slice category;
            struct slice_list reasons;
        } privacy_manifest;
        struct {
            struct slice name;
            bool dynamic;
        } xcframework;
        struct {
            struct slice package;
            struct slice product;
            struct slice revision;
        } swift_pm;
        struct {
            struct slice name;
        } android_permission;
        struct {
            struct slice name;
            bool required;
        } android_feature;
        struct {
            struct slice name;
        } android_query_action;
        struct {
            struct slice name;
        } android_query_package;
        struct {
            struct slice name;
            struct slice value;
        } android_metadata;
        // An attribute of the application element, such as its layout direction.
        struct {
            struct slice attribute;
            struct slice value;
        } android_application;
        struct android_component android_component;
        struct {
            struct slice service_type;
        } android_foreground_service;
        struct {
            struct slice url;
        } android_maven_repo;
        struct {
            struct slice group_id;
        } app_group;
        struct {
            struct slice protocol;
        } cooperative_delegate;
        struct {
            struct slice extension_kind;
            struct slice target_name;
        } os_extension;
        struct {
            struct slice module_name;
        } app_intents_metadata;
        // The implementation files a slice compiles from on `target`, relative to the
        // package directory. A standalone build of the slice compiles exactly these with
        // the slice's generated interface, and its `target_impl_digest` hashes exactly
        // these.
        struct {
            enum modules_target target;
            struct slice_list paths;
        } adapter_sources;
        // An Android library manifest, at `path` in the package directory, whose
        // `<application>` children join the application manifest of an app that links the
        // slice (`android::assemble_android_manifest`).
        struct {
            struct slice path;
            struct slice xml;
        } android_manifest_fragment;
    };
};

// Optional predicate narrowing support on a target (never a Cartesian product, LLP 1172.008 E7).
struct support_predicate {
    struct slice field;
    struct slice_list allowed_values;
};

struct support_predicate_list {
    struct support_predicate *at;
    uint32_t count, room;
};

struct target_support {
    enum modules_target target;
    bool supported;
    struct slice_option min_os;
    struct slice_option refusal_reason;
    // Implementation binding identifier present for this target (required whenever `supported
    // == true`).
    struct slice_option binding;
    struct support_predicate_list predicates;
    enum receipt_class receipt_class;
};

struct coordinator_decl {
    struct slice name;
    enum coordinator_policy policy;
};

struct slice_decl {
    struct slice name;
    struct slice link_unit;
    struct slice_option shared_rust_core;
    struct slice_list host_services;
    struct grant_spec_list grants;
    struct bundle_contribution_list contributions;
    struct slice_list required_config_keys;
    struct slice doc;
};

struct modules_target_list {
    enum modules_target *at;
    uint32_t count, room;
};

struct target_support_list {
    struct target_support *at;
    uint32_t count, room;
};

struct provider_decl {
    struct slice name;
    struct modules_target_list default_for_targets;
    struct target_support_list targets;
    struct bundle_contribution_list contributions;
    struct slice_list required_config_keys;
};

struct distribution_profile_list {
    enum distribution_profile *at;
    uint32_t count, room;
};

struct coordinator_decl_list {
    struct coordinator_decl *at;
    uint32_t count, room;
};

struct modules_shape_decl_list {
    struct modules_shape_decl *at;
    uint32_t count, room;
};

struct modules_enum_decl_list {
    struct modules_enum_decl *at;
    uint32_t count, room;
};

struct slice_decl_list {
    struct slice_decl *at;
    uint32_t count, room;
};

struct provider_decl_list {
    struct provider_decl *at;
    uint32_t count, room;
};

struct operation_decl_list {
    struct operation_decl *at;
    uint32_t count, room;
};

struct published_value_decl_list {
    struct published_value_decl *at;
    uint32_t count, room;
};

struct stream_decl_list {
    struct stream_decl *at;
    uint32_t count, room;
};

struct view_decl_list {
    struct view_decl *at;
    uint32_t count, room;
};

struct activation_root_list {
    struct activation_root *at;
    uint32_t count, room;
};

// Complete Contract-typed native module interface schema (LLP 1172.008 E3).
struct module_schema {
    struct slice package_id;
    enum modules_module_kind kind;
    struct slice version;
    struct slice doc;
    // When non-empty, restricts admission to these distribution profiles (e.g., `direct`
    // only).
    struct distribution_profile_list allowed_profiles;
    struct coordinator_decl_list coordinators;
    struct modules_shape_decl_list shapes;
    struct modules_enum_decl_list enums;
    struct slice_decl_list slices;
    struct provider_decl_list providers;
    struct operation_decl_list operations;
    struct published_value_decl_list published_values;
    struct stream_decl_list streams;
    struct view_decl_list views;
    struct activation_root_list activation_roots;
};

struct schema_error {
    struct slice code;
    struct slice path;
    struct slice message;
    struct slice fix;
};

struct local_interface {
    struct module_schema schema;
    struct slice_slice_map origins;
    struct slice_slice_json_map_map defaults;
    struct u32_option push_line;
};

// A standard view whose plan row pins the package's declaration as `schema:<slice>:<digest>`. The
// map has prefixes of its own, which also say whether its layers are linked.
struct standard_view {
    struct slice package;
    struct slice provider;
    struct slice slice;
    struct slice name;
};

struct slice_local_interface_map {
    struct slice_local_interface_map_entry *at;
    uint32_t count, room;
};

struct workspace {
    struct slice app;
    struct json manifest;
    struct slice_list stack;
    struct slice_set consulted;
    struct slice_local_interface_map cache;
    struct slice_option bound;
};

struct build_provider {
    // The folder of `lib.rs`.
    struct slice directory;
    struct slice_set inputs;
};

// Comparison operator admitted in relational response predicates (D3b equality/linear fragment).
enum predicate_op : uint8_t {
    PREDICATE_OP_EQ,
    PREDICATE_OP_NE,
    PREDICATE_OP_LT,
    PREDICATE_OP_LE,
    PREDICATE_OP_GT,
    PREDICATE_OP_GE,
};

enum predicate_term_kind : uint8_t {
    PREDICATE_TERM_REQUEST_FIELD,
    PREDICATE_TERM_REPLY_FIELD,
    PREDICATE_TERM_INT_LIT,
    PREDICATE_TERM_STR_LIT,
    PREDICATE_TERM_BOOL_LIT,
};
// Operand of a relational response predicate referencing `request`, `reply`, or a literal.
struct predicate_term {
    enum predicate_term_kind kind;
    union {
        struct {
            struct slice field;
        } request_field;
        struct {
            struct slice field;
        } reply_field;
        struct {
            int64_t value;
        } int_lit;
        struct {
            struct slice value;
        } str_lit;
        struct {
            bool value;
        } bool_lit;
    };
};

// One optional relational response predicate attached to a module/actor operation (`LLP 1196`
// D4).
struct response_predicate {
    struct slice name;
    struct slice operation;
    struct predicate_term lhs;
    enum predicate_op op;
    struct predicate_term rhs;
    // When true, enforced fail-closed at `deliver` (`protocol.violation`) in both dev and
    // release.
    bool admission;
};

enum resolved_term_kind : uint8_t {
    RESOLVED_TERM_JSON,
    RESOLVED_TERM_INT,
    RESOLVED_TERM_STR,
    RESOLVED_TERM_BOOL,
};
struct resolved_term {
    enum resolved_term_kind kind;
    union {
        const struct json *json;
        int64_t int_;
        struct slice str;
        bool bool_;
    };
};

enum declared_support_status_kind : uint8_t {
    DECLARED_SUPPORT_STATUS_SUPPORTED,
    DECLARED_SUPPORT_STATUS_DECLARED_REFUSAL,
};
struct declared_support_status {
    enum declared_support_status_kind kind;
    union {
        struct {
            struct slice binding;
        } supported;
        struct {
            struct slice reason;
        } declared_refusal;
    };
};

struct support_row {
    struct slice package_id;
    struct slice provider;
    struct slice slice;
    enum modules_target target;
    struct declared_support_status status;
    struct slice_option min_os;
    struct support_predicate_list predicates;
    enum receipt_class receipt_class;
    struct slice target_schema_digest;
};

struct support_row_list {
    struct support_row *at;
    uint32_t count, room;
};

struct host_support_table {
    struct support_row_list rows;
};

struct names_position_slice_list_pair {
    struct names_position first;
    struct slice_list second;
};

struct names_host_list {
    struct names_host *at;
    uint32_t count, room;
};

struct schema_error_list {
    struct schema_error *at;
    uint32_t count, room;
};

struct names_position_list {
    struct names_position *at;
    uint32_t count, room;
};

struct type_ref_ref_list {
    const struct type_ref **at;
    uint32_t count, room;
};

struct stream_decl_ref_slice_pair_list {
    struct stream_decl_ref_slice_pair *at;
    uint32_t count, room;
};

struct stream_decl_ref_slice_pair {
    const struct stream_decl *first;
    struct slice second;
};

struct slice_decl_source_pair_list {
    struct slice_decl_source_pair *at;
    uint32_t count, room;
};

struct slice_decl_source_pair {
    struct slice first;
    struct decl_source second;
};

struct slice_field_decl_list_slice_triple {
    struct slice first;
    struct field_decl_list second;
    struct slice third;
};

struct local_interface_use_decl_list_pair {
    struct local_interface first;
    struct use_decl_list second;
};

struct standard_view_x2 {
    struct standard_view at[2];
};

struct resolved_term_option {
    bool some;
    struct resolved_term value;
};

struct resource_key_set {
    struct resource_key *at;
    uint32_t count, room;
};

struct local_interface_slice_list_pair {
    struct local_interface first;
    struct slice_list second;
};

struct modules_target_x7 {
    enum modules_target at[7];
};

struct module_schema_ref_list {
    const struct module_schema **at;
    uint32_t count, room;
};

struct resource_key_shared_list {
    struct resource_key **at;
    uint32_t count, room;
};

struct resource_key_coordinator_policy_map {
    struct resource_key_coordinator_policy_map_entry *at;
    uint32_t count, room;
};

struct resource_key_u64_set_map {
    struct resource_key_u64_set_map_entry *at;
    uint32_t count, room;
};

struct resource_key_shared_u64_map {
    struct resource_key_shared_u64_map_entry *at;
    uint32_t count, room;
};

struct slice_module_schema_map {
    struct slice_module_schema_map_entry *at;
    uint32_t count, room;
};

struct slice_slice_response_predicate_list_map_map {
    struct slice_slice_response_predicate_list_map_map_entry *at;
    uint32_t count, room;
};

struct slice_response_predicate_list_map {
    struct slice_response_predicate_list_map_entry *at;
    uint32_t count, room;
};

struct response_predicate_list {
    struct response_predicate *at;
    uint32_t count, room;
};

struct module_schema_list {
    struct module_schema *at;
    uint32_t count, room;
};

struct field_decl_x2 {
    struct field_decl at[2];
};

struct level_syntax_span_option_pair {
    enum level first;
    struct syntax_span_option second;
};

struct standard_view_list {
    struct standard_view *at;
    uint32_t count, room;
};

struct slice_local_interface_map_entry {
    struct slice key;
    struct local_interface value;
};

struct resource_key_coordinator_policy_map_entry {
    struct resource_key key;
    enum coordinator_policy value;
};

struct resource_key_u64_set_map_entry {
    struct resource_key key;
    struct u64_set value;
};

struct resource_key_shared_u64_map_entry {
    struct resource_key *key;
    uint64_t value;
};

struct slice_module_schema_map_entry {
    struct slice key;
    struct module_schema value;
};

struct slice_slice_response_predicate_list_map_map_entry {
    struct slice key;
    struct slice_response_predicate_list_map value;
};

struct slice_response_predicate_list_map_entry {
    struct slice key;
    struct response_predicate_list value;
};

#include "support.h"

// ---- modules/schema/src/../../packages/barcode-scanner/src/schema.rs ---------------------------

#define SCANNER_PACKAGE_ID TEXT("@exact/barcode-scanner")
#define SCANNER_VIEW TEXT("core")
// The slice of `SUPPORTED`. It needs no grant and links no camera.
#define SCANNER_NAMES TEXT("formats")
#define SCANNER_SUPPORTED TEXT("getSupportedFormats")
// The names of the Barcode Detection API (<https://wicg.github.io/shape-detection-api/>).
extern const struct slice_list FORMATS;
// ---- modules/schema/src/../../packages/clipboard/src/identity.rs -------------------------------

#define CLIPBOARD_PACKAGE_ID TEXT("@exact/clipboard")
#define CLIPBOARD_CORE TEXT("core")
// The slice of `writeUrl`.
#define CLIPBOARD_LINK TEXT("link")
// The slice of `clipboardKinds`.
#define CLIPBOARD_KINDS TEXT("kinds")
// The slice of the call that finds an address without reading the clipboard.
#define DETECT TEXT("detect")
#define READ_TEXT TEXT("readText")
#define HAS_WEB_URL TEXT("hasProbableWebURL")
#define WRITE_TEXT TEXT("writeText")
#define WRITE_HTML TEXT("writeHtml")
#define WRITE_URL TEXT("writeUrl")
#define CLIPBOARD_CHANGES TEXT("clipboardKinds")
#define SENSITIVE TEXT("sensitive")
#define EXPIRES_IN TEXT("expiresIn")
// The code of a write that Android cannot hand to the system.
#define CLIPBOARD_TOO_LARGE TEXT("TooLarge")
// ---- modules/schema/src/../../packages/contacts/src/identity.rs --------------------------------

#define CONTACTS_PACKAGE_ID TEXT("@exact/contacts")
#define SELECT TEXT("selectContacts")
#define CONTACTS_CORE TEXT("core")
// ---- modules/schema/src/../../packages/device/src/identity.rs ----------------------------------

#define DEVICE_PACKAGE_ID TEXT("@exact/device")
#define DEVICE_CORE TEXT("core")
#define DEVICE_CHANGES TEXT("networkChanges")
extern const struct slice_list DEVICE_CALLS;
// ---- modules/schema/src/../../packages/dictionary/src/schema.rs --------------------------------

#define DICTIONARY_PACKAGE_ID TEXT("@exact/dictionary")
#define DICTIONARY_CORE TEXT("core")
#define LOOK_UP TEXT("lookUp")
extern const struct slice_list DICTIONARY_CALLS;
// ---- modules/schema/src/../../packages/in-app-browser/src/identity.rs --------------------------

#define BROWSER_PACKAGE_ID TEXT("@exact/in-app-browser")
#define OPEN TEXT("openBrowser")
#define BROWSER_CORE TEXT("core")
// ---- modules/schema/src/../../packages/local-auth/src/identity.rs ------------------------------

#define LOCAL_AUTH_PACKAGE_ID TEXT("@exact/local-auth")
#define LOCAL_AUTH_CORE TEXT("core")
extern const struct slice_list LOCAL_AUTH_CALLS;
// ---- modules/schema/src/../../packages/local-network/src/identity.rs ---------------------------

#define LOCAL_NETWORK_PACKAGE_ID TEXT("@exact/local-network")
#define NEARBY TEXT("nearbyServices")
#define LOCAL_NETWORK_CORE TEXT("core")
// One `app.json` grant names one service type, as in `net.dns-sd _example._tcp`.
#define LOCAL_NETWORK_GRANT TEXT("net.dns-sd")
// ---- modules/schema/src/../../packages/location/src/identity.rs --------------------------------

#define LOCATION_PACKAGE_ID TEXT("@exact/location")
#define POSITION TEXT("getCurrentPosition")
#define PERMISSION TEXT("geolocationPermission")
#define LOCATION_CORE TEXT("core")
// ---- modules/schema/src/../../packages/maps/src/schema.rs --------------------------------------

#define MAPS_PACKAGE_ID TEXT("@exact/maps")
// How the extension of the placed view starts. The digest of the declaration follows.
struct slice level_prefix(enum level self);
bool level_has_user(enum level self);
enum level level_of(const struct plan *plan);
enum level level_from_extension(struct slice extension);
#define CAMERA TEXT("local/@exact/maps:camera:")
#define OVERLAYS TEXT("local/@exact/maps:layers:")
#define POINTS TEXT("local/@exact/maps:points:")
extern const struct u8_list MAPS_LAYERS;
extern const struct u8_list MAPS_SWIFT;
extern const struct type_ref MAPS_TEXT;
// ---- modules/schema/src/../../packages/media/src/identity.rs -----------------------------------

#define MEDIA_PACKAGE_ID TEXT("@exact/media")
#define MODULES_MEDIA_START TEXT("startAudioRecording")
#define MEDIA_STOP TEXT("stopAudioRecording")
#define MODULES_MEDIA_AUDIO TEXT("audio")
#define MEDIA_LEVEL TEXT("audioLevel")
#define PLAYBACK TEXT("playback")
#define PLAYBACK_LEVEL TEXT("playbackLevel")
#define VIDEO TEXT("video")
#define START_VIDEO TEXT("startVideoRecording")
#define STOP_VIDEO TEXT("stopVideoRecording")
#define MUTE_VIDEO TEXT("setVideoRecordingMuted")
// The options of `startVideoRecording`, which only Android takes. A plan records whether a call
// passes them.
extern const struct slice_list VIDEO_OPTIONS;
// ---- modules/schema/src/../../packages/passkeys/src/identity.rs --------------------------------

#define PASSKEYS_PACKAGE_ID TEXT("@exact/passkeys")
#define PASSKEYS_CORE TEXT("core")
#define CREATE TEXT("create")
#define GET TEXT("get")
#define PASSKEYS_SUPPORTED TEXT("isSupported")
extern const struct slice_list PASSKEYS_CALLS;
#define PASSKEYS_GRANT TEXT("passkeys")
// ---- modules/schema/src/../../packages/shader/src/schema.rs ------------------------------------

#define SHADER_PACKAGE_ID TEXT("@exact/shader")
// The name a `canvas` writes, `surface=shader(…)`.
#define SURFACE TEXT("shader")
// ---- modules/schema/src/../../packages/translation/src/schema.rs -------------------------------

#define TRANSLATION_PACKAGE_ID TEXT("@exact/translation")
extern const struct slice_slice_list_pair_list TRANSLATION_CALLS;
// ---- modules/schema/src/../../packages/webview/src/schema.rs -----------------------------------

#define WEBVIEW_PACKAGE_ID TEXT("@exact/webview")
#define BROWSER TEXT("browser")
#define WEBVIEW_VIEW TEXT("Browser")
// ---- modules/schema/src/codegen.rs -------------------------------------------------------------

struct type_ref_ref_list codegen_view_types(const struct view_decl *view);
struct type_ref_ref_list codegen_nested(const struct type_ref *ty);
// The types `slices` reach: each type named by their operations (arguments, result and
// callbacks), published values, streams and views, and each type named by a field of a reached
// shape, to a fixed point. This is a slice's type projection in its `target_schema_digest` too,
// so a type no requested slice reaches is neither generated nor hashed for it (P9).
struct reachable_types codegen_reachable_types(const struct module_schema *schema, struct slice_list slices);
// The type that keeps the IDs of `entity` apart from other strings, in every language.
struct slice codegen_id_type(struct slice entity);
// Swift and Kotlin argument types preserve underscores in operation identifiers.
struct slice codegen_args_name(const struct module_schema *schema, const struct operation_decl *op);
struct slice codegen_callback_name(struct slice type_prefix, const struct operation_decl *op, struct slice callback);
void decl_source_put(struct builder *b, const struct decl_source *self);
static inline struct slice decl_source_text(const struct decl_source *self) {
    struct builder b = {};
    decl_source_put(&b, self);
    return built(&b);
}
bool codegen_check_declarations(const struct module_schema *schema, struct slice_list slices, const struct reachable_types *types, enum codegen_language language, struct slice *error);
bool codegen_has_swift_validation(const struct type_ref *ty);
void swift_type_put(struct builder *b, const struct swift_type *self);
static inline struct slice swift_type_text(const struct swift_type *self) {
    struct builder b = {};
    swift_type_put(&b, self);
    return built(&b);
}
struct slice codegen_swift_type(const struct type_ref *ty, bool optional);
// ---- modules/schema/src/codegen/linux.rs -------------------------------------------------------

extern const struct service_host LINUX_HOST;
// ---- modules/schema/src/codegen/names.rs -------------------------------------------------------

extern const struct names_host NAMES_SWIFT;
extern const struct names_host KOTLIN;
extern const struct names_host TYPESCRIPT;
extern const struct names_host RUST;
extern const struct names_host_list NAMES_HOSTS;
struct slice names_quoted(const struct names_host *host, struct slice name, struct names_position at);
struct slice names_swift_type_name(struct slice name);
struct slice names_rust(struct slice name);
struct scalar_list names_capitalized(struct slice s);
struct slice names_pascal_slug(struct slice s);
struct slice names_pascal_ident(struct slice s);
struct slice names_snake_case(struct slice s);
struct slice names_snake_ident(struct slice s);
struct slice names_swift_case(struct slice name);
struct slice names_kotlin_case(struct slice name);
struct slice names_rust_case(struct slice name);
struct slice names_swift_provider(struct slice module);
struct slice names_swift_view(struct slice module, struct slice tag);
struct slice names_swift_event(struct slice name);
struct slice names_rust_event(struct slice name);
struct slice names_rust_command(struct slice name);
struct slice names_rust_args(struct slice name);
struct slice names_rust_shim(const struct module_schema *schema, struct slice slice);
bool names_host_reserves(const struct names_host *self, struct slice name, struct names_position at);
const struct names_host *names_conflict(struct slice name, struct names_position at);
void names_check(struct slice name, struct names_position at, struct slice (*path)(void *context), void *context, struct schema_error_list *errors);
void modules_names_scope_add(struct modules_names_scope *self, const struct names_host *host, struct slice name, struct slice ident, struct slice (*path)(void *context), void *context, struct schema_error_list *errors);
struct names_position_list names_type_scopes(const struct module_schema *schema);
// What an operation or a view command returns to its caller.
struct type_ref_ref_list names_results(const struct module_schema *schema);
void names_bindings(const struct module_schema *schema, struct schema_error_list *errors);
void names_fields(struct field_decl_list fields, struct names_position at, struct slice_set known, struct slice (*path)(void *context, struct slice), void *context, struct schema_error_list *errors);
void names_variants(const struct modules_enum_decl *e, struct schema_error_list *errors);
// ---- modules/schema/src/digest.rs --------------------------------------------------------------

struct slice_digest_inputs slice_digest_inputs_new(const struct module_schema *schema, const struct slice_decl *slice_decl);
bool slice_digest_inputs_write_provider_tail(const struct slice_digest_inputs *self, const struct provider_decl *provider, struct u8_list *buf, struct slice *error);
bool slice_digest_inputs_digest_with_tail(const struct slice_digest_inputs *self, const struct provider_decl *provider, const struct target_support *target_support, struct u8_list tail_json, struct u8_list *prefix_buf, struct slice *out, struct slice *error);
// ---- modules/schema/src/export.rs --------------------------------------------------------------

bool export_declaration_json(const struct module_schema *schema, struct slice *out, struct slice *error);
void export_requirements(struct json *row, struct slice_list config, struct bundle_contribution_list contributions);
// A slice's per-target implementation files and its Android manifest fragments: what a standalone
// build of the slice compiles and packages.
void export_packaging_inputs(struct json *row, struct bundle_contribution_list contributions);
bool export_type_string(const struct type_ref *ty, struct slice_slice_list_map enums, struct slice *out, struct slice *error);
// ---- modules/schema/src/lib.rs -----------------------------------------------------------------

extern const struct modules_target_list MODULES_TARGET_ALL;
struct slice modules_target_as_str(enum modules_target self);
bool modules_target_is_apple(enum modules_target self);
uint32_t modules_default_latest_window_ms(void);
struct resource_key resource_key_new(struct slice package_id, struct slice resource_name);
// An operation that a resource can repeat, and that asks for nothing.
struct operation_decl operation_decl_reading(struct slice name, struct slice slice, struct field_decl_list args, struct type_ref result);
enum contention_policy modules_default_contention(void);
bool view_command_decl_answers(const struct view_command_decl *self);
struct type_ref modules_unit(void);
bool modules_is_unit(const struct type_ref *ty);
// Predicate field naming the slices a supported target serves. Any other slice is a declared
// refusal on that target, carrying the row's `refusal_reason` (LLP 1172.008 E7).
#define SLICE_PREDICATE TEXT("slice")
// The declared refusal reason for `slice` on this target, or `None` when it is served.
struct slice_option target_support_refusal_for_slice(const struct target_support *self, struct slice slice);
enum receipt_class modules_default_receipt_class(void);
void schema_error_put(struct builder *b, const struct schema_error *self);
static inline struct slice schema_error_text(const struct schema_error *self) {
    struct builder b = {};
    schema_error_put(&b, self);
    return built(&b);
}
bool module_schema_validate(const struct module_schema *self, struct schema_error_list *error);
void module_schema_validate_operations(const struct module_schema *self, struct slice_set type_names, struct slice_set slice_names, struct slice_set coord_names, struct schema_error_list *errors);
void module_schema_validate_published_and_streams(const struct module_schema *self, struct slice_set type_names, struct slice_set slice_names, struct schema_error_list *errors);
void module_schema_validate_views(const struct module_schema *self, struct slice_set type_names, struct slice_set slice_names, struct schema_error_list *errors);
void module_schema_validate_activation_roots(const struct module_schema *self, struct slice_set slice_names, struct schema_error_list *errors);
const struct provider_decl *module_schema_default_provider(const struct module_schema *self, enum modules_target target);
// Effective globally ordered resource set for an operation, combining its package resources and
// any host OS coordinators (addressed under synthetic `"host-coordinator"` package key).
struct resource_key_set modules_effective_resources(const struct module_schema *schema, const struct operation_decl *op);
void modules_validate_type_ref(const struct type_ref *ty, struct slice_set known, struct slice (*path)(void *context), void *context, struct schema_error_list *errors);
bool modules_is_slug(struct slice s);
// A module identifier starts with an ASCII letter and continues with letters, digits or
// underscores.
bool modules_is_ident(struct slice s);
// ---- modules/schema/src/local.rs ---------------------------------------------------------------

#define BROWSER_PROVIDER TEXT("local/@exact/webview")
#define MAPS_PROVIDER TEXT("local/@exact/maps")
#define SCANNER_PROVIDER TEXT("local/@exact/barcode-scanner")
// The standard view of a package, by its public or its provider name.
const struct standard_view *local_standard_view(struct slice id);
struct slice standard_view_request(const struct standard_view *self, struct slice digest);
#define PUSH_REQUIREMENT TEXT("requires notifications.push")
#define PUSH_REFUSAL TEXT("Push registration events for app-owned modules are deferred to 1.0. Remove `requires notifications.push` from the module. On iOS and Android, call `subscribePush()` from `@exact/notifications` for one registration result.")
bool local_refuses_local_push(struct slice target);
// Map a local export to a host tag without collisions between hyphenated slugs.
struct slice local_view_tag(struct slice id, struct slice declared);
bool local_slug(struct slice id, struct slice *out, struct slice *error);
// Whether an app grants its provider access to the session's temporary files.
bool local_permits_temporary_files(const struct json *manifest, struct slice name);
// Whether the app grants this capability. An iCloud line can name a container, and a search for
// services names each type.
bool local_approves(const struct json *manifest, struct slice name);
// The service types that the app may search for, as in `net.dns-sd _example._tcp`.
struct slice_list local_service_types(const struct json *manifest);
// Lets a module start the programs that the app's grant names, as in `process.run git node`.
#define PROCESS_RUN TEXT("process.run")
// The module of `exact module install process`.
#define PROCESS TEXT("local/process")
// The argument that says which program a call starts.
#define PROGRAM TEXT("command")
// The names and absolute paths of the programs that the app may start.
struct slice_list local_programs(const struct json *manifest);
struct slice_list local_grant_lines(const struct json *manifest);
bool local_listed(const struct json *manifest, struct slice id);
bool local_child(struct slice base, struct slice name, struct slice *out, struct slice *error);
bool local_mac_framework_alias(struct slice path, struct slice *out, struct slice *error);
// The shapes a value of `ty` needs, with the entity of each `Id` that `shapes` declares.
void local_references(const struct type_ref *ty, struct modules_shape_decl_list shapes, struct slice_list *out);
bool local_import_shapes(struct local_interface *dst, const struct local_interface *src, struct slice name, struct slice *error);
bool workspace_read(struct slice app, struct slice id, struct local_interface_slice_list_pair *out, struct slice *error);
bool workspace_read_inputs(struct slice app, struct slice id, struct modules_target_list targets, struct local_interface_slice_list_pair *out, struct slice *error);
bool workspace_read_within(struct slice app, struct slice id, struct modules_target_list targets, struct slice_option bound, struct local_interface_slice_list_pair *out, struct slice *error);
bool workspace_visit(struct workspace *self, struct slice id, struct slice *error);
// Public compiler declaration. Provider source is compiled separately by its target.
bool local_declaration(struct slice app, struct slice package_id, struct slice *out, struct slice *error);
// The `inputs` for a reader that stays in the folder `bound`, which holds the app.
bool local_inputs_within(struct slice app, struct slice package_id, struct slice_option bound, struct slice_list *out, struct slice *error);
bool local_check_operation_modes(const struct plan *plan, const struct module_schema *schema, struct slice *error);
#define WEB_VAPID TEXT("web.vapidPublicKey")
#define VAPID_FORMAT TEXT("an uncompressed 65-byte P-256 public key encoded as unpadded base64url")
#define PUSH_EVENTS TEXT("pushEvents")
// The uncompressed P-256 point is 65 bytes starting with 04. Check the base64url prefix and
// unused final bits. The browser checks the point.
bool local_vapid_encoding(struct slice key);
#define NOTIFICATIONS TEXT("@exact/notifications")
extern const struct slice_list REMINDER_TIMES;
// The clipboard writes' options that only some hosts take. The compiler records their presence.
extern const struct slice_list CLIPBOARD_OPTIONS;
// Whether only some hosts take this option of a package's calls, so that target admission needs
// its presence even when the app computes the value.
bool local_records_presence(struct slice package, struct slice option);
// Whether a call that built this substitute passes an option whose presence the compiler records.
bool local_passes(struct slice substitute, struct slice option);
// The substitute of a clipboard write whose record is the text alone. It keeps which options the
// calls pass, for target admission.
struct slice local_without_clipboard_options(struct slice substitute);
// Whether a call of the plan passes this option of `scheduleLocal`.
bool local_reminds_with(const struct plan *plan, struct slice option);
bool local_routed_reminders(const struct plan *plan);
#define SCHEDULE TEXT("scheduleLocal")
#define CANCEL TEXT("cancelLocal")
#define SUBSCRIBE TEXT("subscribePush")
#define UNSUBSCRIBE TEXT("unsubscribePush")
extern const struct slice_slice_list_pair BADGE;
// A scoped name after `local/` is reserved for a linked provider. It cannot collide with an
// app-owned slug. Keep the declaration identity for target checks and exclude the provider from
// app source discovery.
struct slice local_provider_interface(struct slice id);
// Send a standard package's call to its linked provider.
void local_bind_provider(struct module_decl *m);
void local_bind_native_calls(struct ast_file *file, struct slice target);
// The slice that a package call's `schema:<slice>:<digest>` request names.
struct slice_option local_request_slice(struct slice request);
// Whether the target's host links a provider for this call of a standard package.
bool local_links_call(struct slice package, struct slice slice, struct slice declared, struct slice target);
// ---- modules/schema/src/local/apple.rs ---------------------------------------------------------

#define APPLE_CALLS TEXT("device.calls")
#define APPLE_PUSH TEXT("device.calls-push")
#define NO_PUSH TEXT("Remove device.calls-push. Exact cannot wake the app for a VoIP push. On iOS, use device.calls only for calls while the app is running.")
#define RECORDING TEXT("geolocation.background-updates")
// The provider runs at each start of the process, before a window opens.
#define APPLE_LAUNCH TEXT("app.launch")
bool apple_check_background_requirements(struct grant_spec_list grants, enum modules_target target, struct slice *error);
struct slice_list apple_capabilities(struct grant_spec_list grants);
// The table's row for a capability of a module. Location has rules of its own, and a device name
// without a row belongs to the app.
const struct device_device *apple_row(struct slice name);
// ---- modules/schema/src/local/install.rs -------------------------------------------------------

struct slice_option install_group_id(struct slice grant);
// ---- modules/schema/src/local/linked.rs --------------------------------------------------------

// Whether the `workspaces` of a root's `package.json` name the folder `member`, a path below it.
bool linked_includes(const struct json *manifest, struct slice member);
// The folder of `modules/<slug>` in `app`. It keeps the name in the app, also when it is a link,
// because the hosts name a module's files by their place in the app. A reader that stays in the
// folder `bound` finds no workspace above it.
bool linked_module(struct slice app, struct slice slug, struct slice_option bound, struct slice *out, struct slice *error);
// ---- modules/schema/src/local/linux.rs ---------------------------------------------------------

bool linux_access(const struct module_schema *schema, enum linux_access *out, struct slice *error);
// ---- modules/schema/src/local/parse.rs ---------------------------------------------------------

bool parse_ty(const struct type_expr *expr, struct type_ref *out, struct slice *error);
bool parse_field(const struct ast_field *f, struct field_decl *out, struct slice *error);
bool parse_fields(struct slice text, struct field_decl_list *out, struct slice *error);
bool parse_single(struct slice text, struct field_decl *out, struct slice *error);
bool parse_result(struct slice text, struct type_ref *out, struct slice *error);
bool parse_signature(struct slice text, struct slice_field_decl_list_slice_triple *out, struct slice *error);
bool parse_member(struct module_schema *schema, struct slice line, struct slice_option *out, struct slice *error);
bool parse_read(struct slice text, struct slice id, struct local_interface_use_decl_list_pair *out, struct slice *error);
// ---- modules/schema/src/local/provider_sources.rs ----------------------------------------------

bool provider_sources_add_sources(struct slice root, struct modules_target_list targets, struct module_schema *schema, struct slice_set *consulted, struct slice *error);
// ---- modules/schema/src/local/rust.rs ----------------------------------------------------------

// The file that a host selects when the package has none in the host's own folder.
#define RUST_ENTRY TEXT("rust/lib.rs")
// Every file that decides what the provider under `root` compiles to: its folder, each crate that
// it reaches by `path`, Cargo's configuration and the toolchain file. `Cargo.lock` pins the other
// crates. The list also has the links among them and each folder where any new file would join
// them.
bool rust_inputs(struct slice root, struct slice_set *out, struct slice *error);
// The configuration and toolchain files that apply when Cargo runs in `dir`, up to those of the
// folder `top` above it. Of two configuration files, Cargo prefers the first.
bool rust_settings(struct slice dir, struct slice top, struct slice_list *out, struct slice *error);
// Add Cargo's configuration `file` and each file that it includes, in the order in which Cargo
// prefers them. Cargo reports a missing one.
bool rust_configuration(struct slice file, struct slice_list *files, struct slice *error);
// The nearest folder that holds the app and the crates in the `inputs` of its provider in `dir`.
// What is above it belongs to the computer.
bool rust_home(struct slice dir, struct slice_set inputs, struct slice *out, struct slice *error);
bool rust_read(struct slice file, struct json *out, struct slice *error);
// Whether the crate in `dir` has a build script.
bool rust_scripted(struct slice dir, const struct json *manifest);
// The tables of `manifest` that can name a local crate, each with its kind. Cargo also takes an
// underscore in a kind.
struct slice_json_mut_pair_list rust_dependencies(struct json *manifest);
struct slice_json_mut_pair_list rust_tables(struct json *table);
// The folder and `[workspace]` table of the workspace that the crate in `dir` belongs to.
bool rust_workspace(struct slice dir, const struct json *manifest, struct slice_json_pair_option *out, struct slice *error);
// Whether a manifest, or a part of one, takes a value from its workspace.
bool rust_inherits(const struct json *value);
// What no crate compiles in its folder: hidden files, another package, and the lock, which counts
// for the provider alone.
bool rust_foreign(struct slice path, struct slice name, uint8_t depth);
// What Git, Finder, Exact and Cargo keep in a folder.
extern const struct slice_list RUST_KEPT;
// Whether `path` is in `KEPT`. Only a folder with a manifest has Cargo's.
bool rust_generated(struct slice path, struct slice name, uint8_t arg2);
// Add the files and links under `dir` but those that `skip` leaves out, and each folder where it
// would take a new file whatever its name is.
bool rust_tree(struct slice dir, struct slice_set *files, uint8_t depth, bool (*skip)(void *context, struct slice, struct slice, uint8_t), void *context, struct slice *error);
bool rust_absolute(struct slice path, struct slice *out, struct slice *error);
bool rust_utf8(struct slice path, struct slice *out, struct slice *error);
// ---- modules/schema/src/local/rust/build.rs ----------------------------------------------------

// `stream.rs`, for a module with a stream.
extern const struct slice STREAM;
// `json.rs`, for a host that sends a call as text.
extern const struct slice JSON;
// The variables that a program on Windows needs, and those of a developer prompt, which name the
// C++ compiler, the linker and their libraries.
extern const struct slice_list BUILD_WINDOWS;
// ---- modules/schema/src/local/rust/desktop.rs --------------------------------------------------

// The start of each library's name.
#define DESKTOP_PREFIX TEXT("exact_module_")
#define DESKTOP_ENTRY TEXT("#[allow(dead_code)]\nmod api;\n#[path = \"ModuleSource\"]\nmod implementation;\n#[allow(dead_code)]\nmod interface;\nmod json;\nmod library;\n#[allow(dead_code)]\nmod module;\n\nstatic INTERFACE: interface::Interface = library::interface::<api::Provider>(ModuleBuild);\n\n#[unsafe(no_mangle)]\nextern \"C\" fn exact_module() -> *const interface::Interface {\n    &INTERFACE\n}\n")
// ---- modules/schema/src/predicates.rs ----------------------------------------------------------

struct f64_option resolved_term_as_f64(const struct resolved_term *self);
bool resolved_term_equals(const struct resolved_term *self, const struct resolved_term *other);
// Evaluate a relational response predicate against `(request_args, reply_json)`. Missing or
// non-numeric ordered fields fail closed (`false`).
bool predicates_evaluate_response_predicate(const struct response_predicate *pred, struct slice_json_map request, const struct json *reply);
// ---- modules/schema/src/support.rs -------------------------------------------------------------

// Generates the deterministic native-module rows of the host-support table purely from validated
// schemas and compiled binding declarations (LLP 1172.008 E7).
bool host_support_table_generate(struct module_schema_ref_list schemas, struct host_support_table *out, struct schema_error_list *error);
// Binary-search lookup for tables produced by `Self::generate`, whose rows are lexicographically
// ordered by `(package_id, provider, slice, target)`.
const struct support_row *host_support_table_lookup_sorted(const struct host_support_table *self, struct slice package_id, struct slice provider, struct slice slice, enum modules_target target);
// Evaluates a previously looked-up row against `options` without scanning `self.rows` again.
bool host_support_table_evaluate_row(const struct support_row *row, struct slice_slice_map options, struct slice *error);
#endif
