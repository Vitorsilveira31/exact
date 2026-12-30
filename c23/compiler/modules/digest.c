// modules/schema/src/digest.rs
#include "schema-wire.h"

// A comparison of two pointers to values by one text field, as `sort_by(|a, b| a.field.cmp(&b.field))`.
#define SORT_BY_FIELD(name, type, field)                                                                     \
    static int name(const void *a, const void *b) {                                                          \
        return slice_order(&(*(type *const *)a)->field, &(*(type *const *)b)->field);                        \
    }
SORT_BY_FIELD(operation_decl_by_name, const struct operation_decl, name)
SORT_BY_FIELD(published_value_decl_by_name, const struct published_value_decl, name)
SORT_BY_FIELD(stream_decl_by_name, const struct stream_decl, name)
SORT_BY_FIELD(view_decl_by_name, const struct view_decl, name)
SORT_BY_FIELD(activation_root_by_id, const struct activation_root, id)
SORT_BY_FIELD(shape_decl_by_name, const struct modules_shape_decl, name)
SORT_BY_FIELD(enum_decl_by_name, const struct modules_enum_decl, name)

// digest.rs:54-108
struct slice_digest_inputs slice_digest_inputs_new(const struct module_schema *schema,
                                                   const struct slice_decl *slice_decl) {
    struct slice slice_name = slice_decl->name;
    struct operation_decl_ref_list operations = {};
    EACH (op, schema->operations)
        if (slice_equal(op->slice, slice_name))
            PUSH(&operations, op);
    SORT(&operations, operation_decl_by_name);

    struct published_value_decl_ref_list published_values = {};
    EACH (value, schema->published_values)
        if (slice_equal(value->slice, slice_name))
            PUSH(&published_values, value);
    SORT(&published_values, published_value_decl_by_name);

    struct stream_decl_ref_list streams = {};
    EACH (stream, schema->streams)
        if (slice_equal(stream->slice, slice_name))
            PUSH(&streams, stream);
    SORT(&streams, stream_decl_by_name);

    struct view_decl_ref_list views = {};
    EACH (view, schema->views)
        if (slice_equal(view->slice, slice_name))
            PUSH(&views, view);
    SORT(&views, view_decl_by_name);

    struct activation_root_ref_list activation_roots = {};
    EACH (root, schema->activation_roots)
        if (slice_equal(root->slice, slice_name))
            PUSH(&activation_roots, root);
    SORT(&activation_roots, activation_root_by_id);

    struct slice_list names = {};
    PUSH(&names, slice_name);
    struct reachable_types reached = codegen_reachable_types(schema, names);
    struct modules_shape_decl_ref_list shapes = reached.shapes;
    SORT(&shapes, shape_decl_by_name);
    struct modules_enum_decl_ref_list enums = reached.enums;
    SORT(&enums, enum_decl_by_name);

    return (struct slice_digest_inputs){
        .package_id = schema->package_id,
        .slice_decl = slice_decl,
        .operations = operations,
        .published_values = published_values,
        .streams = streams,
        .views = views,
        .activation_roots = activation_roots,
        .shapes = shapes,
        .enums = enums,
    };
}

// Keep fields in Rust declaration order. The digest sees this order directly, while the
// declaration export converts these same values to sorted JSON maps.
#define WIRE_FIELDS(...)                                                                                     \
    .fields = (const struct serde_field[]){__VA_ARGS__},                                                     \
    .count = sizeof((const struct serde_field[]){__VA_ARGS__}) / sizeof(struct serde_field)
#define WIRE_RECORD(...) {.kind = SERDE_STRUCT, .shape = SERDE_NAMED, WIRE_FIELDS(__VA_ARGS__)}
#define MEMBER(row, field, wire) {.name = #field, .at = offsetof(struct row, field), .type = &wire}
#define OMIT(row, field, wire, test)                                                                         \
    {.name = #field, .at = offsetof(struct row, field), .type = &wire, .skip = test}
#define TEXT_FIELD(row, field) MEMBER(row, field, serde_text)
#define WIRE_LIST(row, wire) {.kind = SERDE_LIST, .step = sizeof(struct row), .of = &wire}
#define WIRE_OPTION(row, wire) {.kind = SERDE_OPTION, .at = offsetof(struct row, value), .of = &wire}
#define WIRE_VARIANTS(...)                                                                                   \
    .variants = (const struct serde_variant[]){__VA_ARGS__},                                                 \
    .count = sizeof((const struct serde_variant[]){__VA_ARGS__}) / sizeof(struct serde_variant)
#define WIRE_ENUM(row, ...)                                                                                  \
    {.kind = SERDE_ENUM, .name = #row, .kind_size = sizeof(enum row), WIRE_VARIANTS(__VA_ARGS__)}
#define WIRE_TAGGED(row, ...)                                                                                \
    {.kind = SERDE_ENUM, .name = #row, .kind_size = sizeof(enum row##_kind),                                 \
     .tagging = SERDE_INTERNAL, .tag = "kind", WIRE_VARIANTS(__VA_ARGS__)}
#define UNIT_CASE(code, key) {.kind = code, .name = key, .shape = SERDE_EMPTY}
#define NAMED_CASE(code, key, ...)                                                                           \
    {.kind = code, .name = key, .shape = SERDE_NAMED, WIRE_FIELDS(__VA_ARGS__)}
#define CASE_FIELD(row, arm, field, wire)                                                                    \
    {.name = #field, .at = offsetof(struct row, arm.field), .type = &wire}

static const struct serde_type texts = WIRE_LIST(slice, serde_text);
static const struct serde_type optional_text = WIRE_OPTION(slice_option, serde_text);
static const struct serde_type optional_i64 = WIRE_OPTION(i64_option, serde_i64);
static const struct serde_type optional_f64 = WIRE_OPTION(f64_option, serde_f64);
static const struct serde_type optional_u32 = WIRE_OPTION(u32_option, serde_u32);
static const struct serde_type boxed_type = {.kind = SERDE_BOX, .of = &module_wire_type};

#define TYPE_FIELD(arm, field, wire) CASE_FIELD(type_ref, arm, field, wire)
const struct serde_type module_wire_type = WIRE_TAGGED(
    type_ref,
    NAMED_CASE(TYPE_REF_ID, "id", TYPE_FIELD(id, entity, serde_text)),
    UNIT_CASE(TYPE_REF_UNIT, "unit"),
    UNIT_CASE(TYPE_REF_BOOL, "bool"),
    NAMED_CASE(TYPE_REF_INT, "int", TYPE_FIELD(int_, min, optional_i64), TYPE_FIELD(int_, max, optional_i64)),
    NAMED_CASE(TYPE_REF_FLOAT, "float", TYPE_FIELD(float_, min, optional_f64),
               TYPE_FIELD(float_, max, optional_f64)),
    NAMED_CASE(TYPE_REF_STRING, "string", TYPE_FIELD(string, max_bytes, optional_u32)),
    NAMED_CASE(TYPE_REF_BYTES, "bytes", TYPE_FIELD(bytes, max_bytes, optional_u32)),
    NAMED_CASE(TYPE_REF_OPTION, "option", TYPE_FIELD(option, inner, boxed_type)),
    NAMED_CASE(TYPE_REF_LIST, "list", TYPE_FIELD(list, item, boxed_type),
               TYPE_FIELD(list, max_len, optional_u32)),
    NAMED_CASE(TYPE_REF_HANDLE, "handle", TYPE_FIELD(handle, handle_kind, serde_text),
               TYPE_FIELD(handle, borrowed, serde_bool)),
    NAMED_CASE(TYPE_REF_NAMED, "named", TYPE_FIELD(named, name, serde_text)));

static const struct serde_type field = WIRE_RECORD(
    TEXT_FIELD(field_decl, name),
    {.name = "type", .at = offsetof(struct field_decl, ty), .type = &module_wire_type},
    MEMBER(field_decl, optional, serde_bool),
    TEXT_FIELD(field_decl, doc));
static const struct serde_type fields = WIRE_LIST(field_decl, field);
static const struct serde_type shape = WIRE_RECORD(
    TEXT_FIELD(modules_shape_decl, name),
    MEMBER(modules_shape_decl, fields, fields),
    TEXT_FIELD(modules_shape_decl, doc));
static const struct serde_type enumeration = WIRE_RECORD(
    TEXT_FIELD(modules_enum_decl, name),
    MEMBER(modules_enum_decl, members, texts),
    TEXT_FIELD(modules_enum_decl, doc));

static const struct serde_type grant = WIRE_TAGGED(
    grant_spec,
    NAMED_CASE(GRANT_SPEC_CAPABILITY, "capability", CASE_FIELD(grant_spec, capability, name, serde_text)),
    NAMED_CASE(GRANT_SPEC_PATH_PREFIX, "path-prefix",
               CASE_FIELD(grant_spec, path_prefix, capability, serde_text),
               CASE_FIELD(grant_spec, path_prefix, arg, serde_text)),
    NAMED_CASE(GRANT_SPEC_URL_ORIGIN, "url-origin",
               CASE_FIELD(grant_spec, url_origin, capability, serde_text),
               CASE_FIELD(grant_spec, url_origin, arg, serde_text)));
const struct serde_type module_wire_grants = WIRE_LIST(grant_spec, grant);

static const struct serde_type replay = WIRE_ENUM(
    view_replay_policy,
    UNIT_CASE(VIEW_REPLAY_POLICY_ONCE, "once"),
    UNIT_CASE(VIEW_REPLAY_POLICY_REPLAY_SAFE, "replay-safe"),
    UNIT_CASE(VIEW_REPLAY_POLICY_COALESCE_LATEST, "coalesce-latest"));

static bool skip_unit_result(const void *ty) {
    return modules_is_unit(ty);
}

static const struct serde_type command = WIRE_RECORD(
    TEXT_FIELD(view_command_decl, name),
    MEMBER(view_command_decl, args, fields),
    OMIT(view_command_decl, result, module_wire_type, skip_unit_result),
    MEMBER(view_command_decl, replay, replay),
    TEXT_FIELD(view_command_decl, doc));
static const struct serde_type commands = WIRE_LIST(view_command_decl, command);
static const struct serde_type event = WIRE_RECORD(
    TEXT_FIELD(view_event_decl, name),
    MEMBER(view_event_decl, payload, module_wire_type),
    TEXT_FIELD(view_event_decl, doc));
static const struct serde_type events = WIRE_LIST(view_event_decl, event);
const struct serde_type module_wire_view = WIRE_RECORD(
    TEXT_FIELD(view_decl, name),
    TEXT_FIELD(view_decl, slice),
    MEMBER(view_decl, props, fields),
    MEMBER(view_decl, commands, commands),
    MEMBER(view_decl, events, events),
    MEMBER(view_decl, grants, module_wire_grants),
    TEXT_FIELD(view_decl, doc));

static const struct serde_type contract = WIRE_TAGGED(
    stream_contract,
    NAMED_CASE(STREAM_CONTRACT_LATEST_VALUE, "latest-value",
               CASE_FIELD(stream_contract, latest_value, window_ms, serde_u32)),
    NAMED_CASE(STREAM_CONTRACT_LOSSLESS, "lossless",
               CASE_FIELD(stream_contract, lossless, capacity, serde_u32)),
    NAMED_CASE(STREAM_CONTRACT_LOSS_TOLERANT, "loss-tolerant",
               CASE_FIELD(stream_contract, loss_tolerant, capacity, serde_u32)));
const struct serde_type module_wire_stream = WIRE_RECORD(
    TEXT_FIELD(stream_decl, name),
    TEXT_FIELD(stream_decl, slice),
    OMIT(stream_decl, args, fields, serde_is_empty),
    MEMBER(stream_decl, item, module_wire_type),
    MEMBER(stream_decl, contract, contract),
    MEMBER(stream_decl, grants, module_wire_grants),
    TEXT_FIELD(stream_decl, doc));
static const struct serde_type published_value = WIRE_RECORD(
    TEXT_FIELD(published_value_decl, name),
    TEXT_FIELD(published_value_decl, slice),
    {.name = "type", .at = offsetof(struct published_value_decl, ty), .type = &module_wire_type},
    TEXT_FIELD(published_value_decl, doc));

static const struct serde_type affinity = WIRE_ENUM(
    execution_affinity,
    UNIT_CASE(EXECUTION_AFFINITY_MAIN, "main"),
    UNIT_CASE(EXECUTION_AFFINITY_POOL, "pool"));
static const struct serde_type contention = WIRE_ENUM(
    contention_policy,
    UNIT_CASE(CONTENTION_POLICY_QUEUE, "queue"),
    UNIT_CASE(CONTENTION_POLICY_BUSY, "busy"));
static const struct serde_type recovery = WIRE_ENUM(
    recovery_kind,
    UNIT_CASE(RECOVERY_KIND_IDEMPOTENT, "idempotent"),
    UNIT_CASE(RECOVERY_KIND_UNKNOWN, "unknown"));
static const struct serde_type durable = WIRE_OPTION(recovery_kind_option, recovery);
static const struct serde_type resource = WIRE_RECORD(
    TEXT_FIELD(resource_key, package_id), TEXT_FIELD(resource_key, resource_name));
static const struct serde_type resources = WIRE_LIST(resource_key, resource);
static const struct serde_type callback = WIRE_RECORD(
    TEXT_FIELD(callback_decl, name),
    MEMBER(callback_decl, args, fields),
    MEMBER(callback_decl, result, module_wire_type),
    MEMBER(callback_decl, budget_ms, serde_u32),
    MEMBER(callback_decl, allowed_reentrant_ops, texts));
static const struct serde_type callbacks = WIRE_LIST(callback_decl, callback);
static const struct serde_type operation = WIRE_RECORD(
    TEXT_FIELD(operation_decl, name),
    TEXT_FIELD(operation_decl, slice),
    MEMBER(operation_decl, affinity, affinity),
    OMIT(operation_decl, read_only, serde_bool, serde_is_false),
    MEMBER(operation_decl, sync_from_owner, serde_bool),
    MEMBER(operation_decl, args, fields),
    MEMBER(operation_decl, result, module_wire_type),
    MEMBER(operation_decl, errors, texts),
    MEMBER(operation_decl, resources, resources),
    MEMBER(operation_decl, coordinators, texts),
    MEMBER(operation_decl, contention, contention),
    MEMBER(operation_decl, retain_lease_across_callbacks, serde_bool),
    MEMBER(operation_decl, callbacks, callbacks),
    MEMBER(operation_decl, durable, durable),
    MEMBER(operation_decl, grants, module_wire_grants),
    MEMBER(operation_decl, requires_user_activation, serde_bool),
    MEMBER(operation_decl, requires_foreground, serde_bool),
    TEXT_FIELD(operation_decl, doc));

static const struct serde_type activation = WIRE_ENUM(
    activation_kind,
    UNIT_CASE(ACTIVATION_KIND_BOOT, "boot"),
    UNIT_CASE(ACTIVATION_KIND_DELEGATE_HOOK, "delegate-hook"),
    UNIT_CASE(ACTIVATION_KIND_BACKGROUND_WAKE, "background-wake"));
static const struct serde_type root = WIRE_RECORD(
    TEXT_FIELD(activation_root, id),
    TEXT_FIELD(activation_root, slice),
    MEMBER(activation_root, kind, activation),
    MEMBER(activation_root, prewarm_safe, serde_bool),
    MEMBER(activation_root, delegate_hook, optional_text));

static bool write_target(const void *value, struct serde_content *out, struct slice *error) {
    (void)error;
    *out = serde_string(modules_target_as_str(*(const enum modules_target *)value));
    return true;
}

static const struct serde_type target = {.kind = SERDE_CUSTOM, .write = write_target};
static const struct serde_type text_map = {
    .kind = SERDE_MAP,
    .step = sizeof(struct slice_slice_map_entry),
    .at = offsetof(struct slice_slice_map_entry, value),
    .key = &serde_text,
    .of = &serde_text,
};
#define BUNDLE_FIELD(arm, field, wire) CASE_FIELD(bundle_contribution, arm, field, wire)
#define BUNDLE_TEXT(arm, field) BUNDLE_FIELD(arm, field, serde_text)
static const struct serde_type contribution = WIRE_TAGGED(
    bundle_contribution,
    NAMED_CASE(BUNDLE_CONTRIBUTION_ENTITLEMENT, "entitlement", BUNDLE_TEXT(entitlement, key),
               BUNDLE_TEXT(entitlement, value), BUNDLE_FIELD(entitlement, privileged, serde_bool)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_INFO_PLIST, "info-plist", BUNDLE_TEXT(info_plist, key),
               BUNDLE_TEXT(info_plist, value)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_PRIVACY_MANIFEST, "privacy-manifest",
               BUNDLE_TEXT(privacy_manifest, category), BUNDLE_FIELD(privacy_manifest, reasons, texts)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_XCFRAMEWORK, "xcframework", BUNDLE_TEXT(xcframework, name),
               BUNDLE_FIELD(xcframework, dynamic, serde_bool)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_SWIFT_PM, "swift-pm", BUNDLE_TEXT(swift_pm, package),
               BUNDLE_TEXT(swift_pm, product), BUNDLE_TEXT(swift_pm, revision)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, "android-permission",
               BUNDLE_TEXT(android_permission, name)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_FEATURE, "android-feature", BUNDLE_TEXT(android_feature, name),
               BUNDLE_FIELD(android_feature, required, serde_bool)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_QUERY_ACTION, "android-query-action",
               BUNDLE_TEXT(android_query_action, name)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_QUERY_PACKAGE, "android-query-package",
               BUNDLE_TEXT(android_query_package, name)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_METADATA, "android-metadata", BUNDLE_TEXT(android_metadata, name),
               BUNDLE_TEXT(android_metadata, value)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_APPLICATION, "android-application",
               BUNDLE_TEXT(android_application, attribute), BUNDLE_TEXT(android_application, value)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_COMPONENT, "android-component",
               BUNDLE_TEXT(android_component, element), BUNDLE_TEXT(android_component, name),
               BUNDLE_FIELD(android_component, attributes, text_map),
               BUNDLE_FIELD(android_component, metadata, text_map),
               {.name = "properties", .type = &text_map, .skip = serde_is_empty,
                .at = offsetof(struct bundle_contribution, android_component.properties)},
               BUNDLE_FIELD(android_component, filters, texts)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_FOREGROUND_SERVICE, "android-foreground-service",
               BUNDLE_TEXT(android_foreground_service, service_type)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_MAVEN_REPO, "android-maven-repo",
               BUNDLE_TEXT(android_maven_repo, url)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_APP_GROUP, "app-group", BUNDLE_TEXT(app_group, group_id)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE, "cooperative-delegate",
               BUNDLE_TEXT(cooperative_delegate, protocol)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_OS_EXTENSION, "os-extension", BUNDLE_TEXT(os_extension, extension_kind),
               BUNDLE_TEXT(os_extension, target_name)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_APP_INTENTS_METADATA, "app-intents-metadata",
               BUNDLE_TEXT(app_intents_metadata, module_name)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ADAPTER_SOURCES, "adapter-sources",
               BUNDLE_FIELD(adapter_sources, target, target), BUNDLE_FIELD(adapter_sources, paths, texts)),
    NAMED_CASE(BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT, "android-manifest-fragment",
               BUNDLE_TEXT(android_manifest_fragment, path), BUNDLE_TEXT(android_manifest_fragment, xml)));
static const struct serde_type contributions = WIRE_LIST(bundle_contribution, contribution);
static const struct serde_type slice_declaration = WIRE_RECORD(
    TEXT_FIELD(slice_decl, name),
    TEXT_FIELD(slice_decl, link_unit),
    MEMBER(slice_decl, shared_rust_core, optional_text),
    MEMBER(slice_decl, host_services, texts),
    MEMBER(slice_decl, grants, module_wire_grants),
    MEMBER(slice_decl, contributions, contributions),
    MEMBER(slice_decl, required_config_keys, texts),
    TEXT_FIELD(slice_decl, doc));
static const struct serde_type slice_pointer = {.kind = SERDE_BOX, .of = &slice_declaration};

#define REFERENCES(field, wire)                                                                              \
    {.name = #field, .at = offsetof(struct slice_provider_tail, field),                                     \
     .type = &(const struct serde_type){.kind = SERDE_LIST, .step = sizeof(void *),                         \
                                        .of = &(const struct serde_type){.kind = SERDE_BOX, .of = &wire}}}
static const struct serde_type provider_tail = WIRE_RECORD(
    MEMBER(slice_provider_tail, slice_decl, slice_pointer),
    MEMBER(slice_provider_tail, provider_contributions, contributions),
    MEMBER(slice_provider_tail, provider_required_config_keys, texts),
    REFERENCES(operations, operation),
    REFERENCES(published_values, published_value),
    REFERENCES(streams, module_wire_stream),
    REFERENCES(views, module_wire_view),
    REFERENCES(activation_roots, root),
    REFERENCES(shapes, shape),
    REFERENCES(enums, enumeration));

// digest.rs:110-130
bool slice_digest_inputs_write_provider_tail(const struct slice_digest_inputs *self,
                                             const struct provider_decl *provider, struct u8_list *buf,
                                             struct slice *error) {
    buf->count = 0;
    struct slice_provider_tail tail = {
        .slice_decl = self->slice_decl,
        .provider_contributions = provider->contributions,
        .provider_required_config_keys = provider->required_config_keys,
        .operations = self->operations,
        .published_values = self->published_values,
        .streams = self->streams,
        .views = self->views,
        .activation_roots = self->activation_roots,
        .shapes = self->shapes,
        .enums = self->enums,
    };
    struct slice text, message;
    if (!serde_print(&provider_tail, &tail, &text, &message)) {
        *error = format("failed to serialize schema projection: {}", message);
        return false;
    }
    EXTEND(buf, bytes_of_text(text));
    return true;
}

// The JSON of an `Option<String>`: null, or the text.
static void digest_option_json(struct builder *b, struct slice_option text) {
    if (text.some)
        json_put(b, json_text(text.value));
    else
        put(b, TEXT("null"));
}

// The serde name of a receipt class (kebab case).
static struct slice digest_receipt_class_name(enum receipt_class receipt_class) {
    switch (receipt_class) {
    case RECEIPT_CLASS_UNATTENDED:
        return TEXT("unattended");
    case RECEIPT_CLASS_ATTENDED:
        return TEXT("attended");
    case RECEIPT_CLASS_PERIPHERAL_RIG:
        return TEXT("peripheral-rig");
    }
    UNREACHABLE("digest_receipt_class_name: unknown receipt class");
}

// The serde JSON of a `TargetSupport`, fields in declaration order.
static void digest_target_support_json(struct builder *b, const struct target_support *target_support) {
    put(b, TEXT("{\"target\":"));
    json_put(b, json_text(modules_target_as_str(target_support->target)));
    put(b, TEXT(",\"supported\":"));
    put(b, target_support->supported ? TEXT("true") : TEXT("false"));
    put(b, TEXT(",\"min_os\":"));
    digest_option_json(b, target_support->min_os);
    put(b, TEXT(",\"refusal_reason\":"));
    digest_option_json(b, target_support->refusal_reason);
    put(b, TEXT(",\"binding\":"));
    digest_option_json(b, target_support->binding);
    put(b, TEXT(",\"predicates\":["));
    for (uint32_t i = 0; i < target_support->predicates.count; i++) {
        const struct support_predicate *predicate = &target_support->predicates.at[i];
        if (i)
            put_byte(b, ',');
        put(b, TEXT("{\"field\":"));
        json_put(b, json_text(predicate->field));
        put(b, TEXT(",\"allowed_values\":["));
        for (uint32_t j = 0; j < predicate->allowed_values.count; j++) {
            if (j)
                put_byte(b, ',');
            json_put(b, json_text(predicate->allowed_values.at[j]));
        }
        put(b, TEXT("]}"));
    }
    put(b, TEXT("],\"receipt_class\":"));
    json_put(b, json_text(digest_receipt_class_name(target_support->receipt_class)));
    put(b, TEXT("}"));
}

// digest.rs:132-159
bool slice_digest_inputs_digest_with_tail(const struct slice_digest_inputs *self,
                                          const struct provider_decl *provider,
                                          const struct target_support *target_support,
                                          struct u8_list tail_json, struct u8_list *prefix_buf,
                                          struct slice *out, struct slice *error) {
    (void)error; // serde_json cannot fail on these types, so the Rust error arm is unreachable.
    struct builder b = {};
    put(&b, TEXT("{\"schema_version\":1,\"package_id\":"));
    json_put(&b, json_text(self->package_id));
    put(&b, TEXT(",\"provider\":"));
    json_put(&b, json_text(provider->name));
    put(&b, TEXT(",\"slice\":"));
    json_put(&b, json_text(self->slice_decl->name));
    put(&b, TEXT(",\"target\":"));
    json_put(&b, json_text(modules_target_as_str(target_support->target)));
    put(&b, TEXT(",\"target_support\":"));
    digest_target_support_json(&b, target_support);
    put(&b, TEXT("}"));

    struct slice prefix = built(&b);
    prefix_buf->count = 0;
    EXTEND(prefix_buf, bytes_of_text(prefix));
    prefix_buf->at[prefix_buf->count - 1] = ',';

    if (!tail_json.count)
        UNREACHABLE("slice_digest_inputs_digest_with_tail: empty tail");
    struct sha256 hasher = sha256_start();
    sha256_add(&hasher, text_of_bytes(*prefix_buf));
    sha256_add(&hasher, (struct slice){(const char *)tail_json.at + 1, tail_json.count - 1});
    struct u8_x32 digest = sha256_finish(&hasher);
    *out = hex_text(digest.at, sizeof digest.at);
    return true;
}
