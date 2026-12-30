// Android providers for the system packages in modules/schema/src/local.rs.
#include "apk-stage-system.h"
#include "apk-provider-schema.h"

static const char device_declaration[] = {
#embed "../../../modules/registry/declarations/device.json"
};
static const char auth_declaration[] = {
#embed "../../../modules/registry/declarations/local-auth.json"
};
static const char network_declaration[] = {
#embed "../../../modules/registry/declarations/local-network.json"
};
static const char location_declaration[] = {
#embed "../../../modules/registry/declarations/location.json"
};
static const char passkeys_declaration[] = {
#embed "../../../modules/registry/declarations/passkeys.json"
};

static const struct type_ref boolean = {.kind = TYPE_REF_BOOL};

static struct type_ref text(uint32_t limit) {
    return (struct type_ref){.kind = TYPE_REF_STRING, .string.max_bytes = {limit != 0, limit}};
}

static struct type_ref list(struct slice item) {
    return (struct type_ref){.kind = TYPE_REF_LIST, .list.item = BOX(apk_named(item))};
}

static struct grant_spec capability(struct slice name) {
    return (struct grant_spec){.kind = GRANT_SPEC_CAPABILITY, .capability = {name}};
}

static void core(struct module_schema *schema, struct slice_decl slice, struct slice grant,
                 struct slice permission, struct slice_list sources, struct slice binding,
                 enum receipt_class receipt) {
    slice.name = TEXT("core");
    if (grant.length)
        PUSH(&slice.grants, capability(grant));
    if (permission.length)
        PUSH(&slice.contributions, ((struct bundle_contribution){
            .kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, .android_permission = {permission},
        }));
    PUSH(&slice.contributions, apk_sources(MODULES_TARGET_ANDROID, sources));
    PUSH(&schema->slices, slice);
    struct slice provider = slice_equal(schema->package_id, PASSKEYS_PACKAGE_ID) ? TEXT("android") : TEXT("default");
    PUSH(&schema->providers, apk_provider(provider, binding, receipt));
}

static struct operation_decl operation(struct slice name, struct type_ref result,
                                       enum execution_affinity affinity, struct slice doc) {
    return (struct operation_decl){
        .name = name, .slice = TEXT("core"), .affinity = affinity, .result = result,
        .contention = CONTENTION_POLICY_QUEUE, .doc = doc,
    };
}

static void shape(struct module_schema *schema, struct slice name, struct field_decl_list fields, struct slice doc) {
    PUSH(&schema->shapes, ((struct modules_shape_decl){name, fields, doc}));
}

static void enumeration(struct module_schema *schema, struct slice name, struct slice_list members,
                        struct slice doc) {
    PUSH(&schema->enums, ((struct modules_enum_decl){name, members, doc}));
}

static void device(struct module_schema *schema) {
    schema->doc = TEXT("Reactive 7-platform device, OS, battery, and network state.");
    struct slice_decl slice = {
        .link_unit = TEXT("exact_device_core"),
        .shared_rust_core = {true, TEXT("exact_pkg_device")},
        .doc = TEXT("Device info, battery, and network monitor."),
    };
    core(schema, slice, TEXT(""), TEXT("android.permission.ACCESS_NETWORK_STATE"),
         TEXTS(TEXT("android/ExactDevice.kt"), TEXT("android/DeviceProvider.kt")),
         TEXT("device_android"), RECEIPT_CLASS_UNATTENDED);
    struct type_ref cpus = {.kind = TYPE_REF_INT, .int_.min = {true, 1}};
    struct type_ref revision = {.kind = TYPE_REF_INT, .int_.min = {true, 0}};
    shape(schema, TEXT("DeviceInfo"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("os", text(32), false, "Operating system name."),
                  APK_FIELD("arch", text(32), false, "CPU architecture."),
                  APK_FIELD("logicalCpus", cpus, false, "Available logical CPU count.")),
          TEXT("Static device hardware/OS metadata."));
    shape(schema, TEXT("NetworkState"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("connection", apk_named(TEXT("ConnectionKind")), false, "Active interface type."),
                  APK_FIELD("isInternetReachable", apk_optional(boolean), true, "Reachability probe state."),
                  APK_FIELD("saveData", boolean, false, "Low-data / metered constraint."),
                  APK_FIELD("revision", revision, false, "Grows with each change, even if the other fields read the same.")),
          TEXT("Current network state."));
    enumeration(schema, TEXT("ConnectionKind"),
                TEXTS(TEXT("unknown"), TEXT("none"), TEXT("wifi"), TEXT("cellular"), TEXT("ethernet")),
                TEXT("Network transport category."));
    PUSH(&schema->operations, operation(TEXT("getInfo"), apk_named(TEXT("DeviceInfo")), EXECUTION_AFFINITY_POOL,
                                        TEXT("Read static OS, architecture, and CPU count.")));
    struct type_ref state = apk_named(TEXT("NetworkState"));
    struct operation_decl network = operation(TEXT("getNetwork"), state, EXECUTION_AFFINITY_POOL,
                                              TEXT("Read settled network state."));
    PUSH(&network.resources, ((struct resource_key){DEVICE_PACKAGE_ID, TEXT("network")}));
    PUSH(&schema->operations, network);
    PUSH(&schema->streams, ((struct stream_decl){
        .name = DEVICE_CHANGES, .slice = DEVICE_CORE, .item = state,
        .contract = {.kind = STREAM_CONTRACT_LATEST_VALUE, .latest_value.window_ms = 16},
        .doc = TEXT("Coalesced network state change stream."),
    }));
}

static void local_auth(struct module_schema *schema) {
    schema->doc = TEXT("Ask the person at the device for biometry or its passcode.");
    struct slice_decl slice = {
        .link_unit = TEXT("exact_pkg_local_auth_core"),
        .shared_rust_core = {true, TEXT("exact-pkg-local-auth")},
        .doc = TEXT("Local biometric and passcode authentication."),
    };
    core(schema, slice, TEXT("local-auth"), TEXT("android.permission.USE_BIOMETRIC"),
         TEXTS(TEXT("android/LocalAuth.kt")), TEXT("BiometricPrompt"), RECEIPT_CLASS_ATTENDED);
    shape(schema, TEXT("LocalAuthCapabilities"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("available", boolean, false, "Whether the device has a passcode, so `authenticate` can ask."),
                  APK_FIELD("biometry", apk_named(TEXT("BiometricStrength")), false,
                            "Strongest enrolled biometry that this app can use.")),
          TEXT("What `authenticate` can ask for."));
    shape(schema, TEXT("LocalAuthResult"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("status", apk_named(TEXT("LocalAuthStatus")), false, "How the request ended."),
                  APK_FIELD("method", apk_named(TEXT("LocalAuthMethod")), true,
                            "What the person used, where the system says.")),
          TEXT("The answer to one request."));
    enumeration(schema, TEXT("BiometricStrength"), TEXTS(TEXT("none"), TEXT("weak-class2"), TEXT("strong-class3")),
                TEXT("Biometric authentication strength tier."));
    enumeration(schema, TEXT("LocalAuthMethod"), TEXTS(TEXT("biometry"), TEXT("passcode")), TEXT("What the person used."));
    enumeration(schema, TEXT("LocalAuthStatus"),
                TEXTS(TEXT("authenticated"), TEXT("cancelled"), TEXT("locked-out"), TEXT("unavailable"), TEXT("failed")),
                TEXT("How a request ended."));
    PUSH(&schema->operations, operation(TEXT("canAuthenticate"), apk_named(TEXT("LocalAuthCapabilities")),
                                        EXECUTION_AFFINITY_POOL, TEXT("Read what the device can ask for, without asking.")));
    struct operation_decl prompt = operation(TEXT("authenticate"), apk_named(TEXT("LocalAuthResult")),
                                             EXECUTION_AFFINITY_MAIN, TEXT("Ask the person for biometry or the device passcode."));
    PUSH(&prompt.args, APK_FIELD("reason", text(256), false, "Localized prompt message explaining why authentication is requested."));
    PUSH(&prompt.resources, ((struct resource_key){LOCAL_AUTH_PACKAGE_ID, TEXT("prompt")}));
    PUSH(&prompt.grants, capability(TEXT("local-auth")));
    prompt.contention = CONTENTION_POLICY_BUSY;
    prompt.requires_user_activation = true;
    prompt.requires_foreground = true;
    PUSH(&schema->operations, prompt);
}

static void local_network(struct module_schema *schema) {
    schema->doc = TEXT("Find devices on the local network by the service they announce.");
    struct slice_decl slice = {
        .link_unit = TEXT("exact_pkg_local_network_core"),
        .doc = TEXT("Follow the services of one type."),
    };
    core(schema, slice, LOCAL_NETWORK_GRANT, TEXT("android.permission.CHANGE_WIFI_MULTICAST_STATE"),
         TEXTS(TEXT("android/LocalNetwork.kt")), TEXT("NsdManager"), RECEIPT_CLASS_ATTENDED);
    struct type_ref port = {.kind = TYPE_REF_INT, .int_ = {{true, 0}, {true, 65535}}};
    shape(schema, TEXT("NearbyServices"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("status", apk_named(TEXT("NearbyStatus")), false, "Whether the search runs."),
                  APK_FIELD("services", list(TEXT("NearbyService")), false, "Sorted by name.")),
          TEXT("The services that are there now."));
    shape(schema, TEXT("NearbyService"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("name", text(0), false, "The name that the device announces."),
                  APK_FIELD("host", text(0), false, "Its address or `.local` name, as a URL writes it."),
                  APK_FIELD("port", port, false, "The port of the service."),
                  APK_FIELD("txt", list(TEXT("NearbyServiceText")), false, "Sorted by key.")),
          TEXT("One service with a known address."));
    shape(schema, TEXT("NearbyServiceText"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("key", text(0), false, "The key of a TXT value."),
                  APK_FIELD("value", text(0), false, "Its text, empty for a key alone.")),
          TEXT("One value of the service's TXT record."));
    enumeration(schema, TEXT("NearbyStatus"), TEXTS(TEXT("searching"), TEXT("denied"), TEXT("unavailable")),
                TEXT("`denied` without permission, `unavailable` without Wi-Fi or a wired network."));
    PUSH(&schema->streams, ((struct stream_decl){
        .name = NEARBY, .slice = LOCAL_NETWORK_CORE, .item = apk_named(TEXT("NearbyServices")),
        .args = LIST_OF(struct field_decl_list, APK_FIELD("type", text(0), false, "A service type such as `_http._tcp`.")),
        .contract = {.kind = STREAM_CONTRACT_LATEST_VALUE, .latest_value.window_ms = 16},
        .doc = TEXT("The services of this type, again whenever one comes, changes or goes."),
    }));
}

static void location(struct module_schema *schema) {
    schema->doc = TEXT("Find where the device is while the app is open.");
    struct slice_decl slice = {
        .link_unit = TEXT("exact_pkg_location_core"),
        .doc = TEXT("Read the position once."),
    };
    core(schema, slice, TEXT("geolocation"), TEXT("android.permission.ACCESS_COARSE_LOCATION"),
         TEXTS(TEXT("android/Location.kt")), TEXT("LocationManager"), RECEIPT_CLASS_UNATTENDED);
    struct type_ref latitude = {.kind = TYPE_REF_FLOAT, .float_ = {{true, -90}, {true, 90}}};
    struct type_ref longitude = {.kind = TYPE_REF_FLOAT, .float_ = {{true, -180}, {true, 180}}};
    struct type_ref accuracy = {.kind = TYPE_REF_FLOAT, .float_.min = {true, 0}};
    shape(schema, TEXT("GeolocationCoordinates"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("latitude", latitude, false, "Degrees north."),
                  APK_FIELD("longitude", longitude, false, "Degrees east."),
                  APK_FIELD("accuracy", accuracy, false, "Radius of uncertainty in metres.")),
          TEXT("A position on the ground."));
    shape(schema, TEXT("GeolocationResult"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("status", apk_named(TEXT("GeolocationStatus")), false, "The outcome."),
                  APK_FIELD("coords", apk_named(TEXT("GeolocationCoordinates")), true,
                            "The position when `status` is `located`.")),
          TEXT("The answer to one request."));
    shape(schema, TEXT("GeolocationPermission"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("state", apk_named(TEXT("GeolocationPermissionState")), false,
                            "Whether a request would ask, succeed or be refused.")),
          TEXT("The person's current choice."));
    enumeration(schema, TEXT("GeolocationStatus"),
                TEXTS(TEXT("located"), TEXT("prompt"), TEXT("denied"), TEXT("unavailable"), TEXT("timeout")),
                TEXT("How a request ended."));
    enumeration(schema, TEXT("GeolocationPermissionState"), TEXTS(TEXT("prompt"), TEXT("granted"), TEXT("denied")),
                TEXT("The Permissions API's states."));
    PUSH(&schema->operations, operation(POSITION, apk_named(TEXT("GeolocationResult")), EXECUTION_AFFINITY_MAIN,
                                        TEXT("Ask for permission if needed, then read the position.")));
    PUSH(&schema->operations, operation(PERMISSION, apk_named(TEXT("GeolocationPermission")), EXECUTION_AFFINITY_MAIN,
                                        TEXT("Read the permission without asking for it.")));
    EACH (op, schema->operations) {
        op->requires_foreground = true;
        op->errors = TEXTS(TEXT("Cancelled"));
    }
}

static void ceremony(struct module_schema *schema, struct slice name, struct slice options, struct slice doc) {
    struct operation_decl op = operation(name, apk_named(TEXT("PasskeyResult")), EXECUTION_AFFINITY_MAIN, doc);
    PUSH(&op.args, ((struct field_decl){TEXT("options"), text(65536), false, options}));
    op.errors = TEXTS(TEXT("invalidArgument"), TEXT("busy"));
    PUSH(&op.resources, ((struct resource_key){PASSKEYS_PACKAGE_ID, TEXT("sheet")}));
    op.contention = CONTENTION_POLICY_BUSY;
    op.requires_user_activation = true;
    op.requires_foreground = true;
    PUSH(&schema->operations, op);
}

static void passkeys(struct module_schema *schema) {
    schema->doc = TEXT("Register and sign in with a passkey.");
    struct slice_decl slice = {
        .link_unit = TEXT("exact_pkg_passkeys_core"),
        .doc = TEXT("Register and sign in with the system's sheet."),
    };
    core(schema, slice, PASSKEYS_GRANT, TEXT(""), TEXTS(TEXT("android/Passkeys.kt")),
         TEXT("CredentialManager"), RECEIPT_CLASS_ATTENDED);
    shape(schema, TEXT("PasskeyResult"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("status", apk_named(TEXT("PasskeyStatus")), false, "How the request ended."),
                  APK_FIELD("credential", text(65536), true, "WebAuthn's response JSON for the server when `status` is `completed`."),
                  APK_FIELD("prf", apk_named(TEXT("PasskeyPrf")), true, "The answer to `extensions.prf`. Keep it on the device."),
                  APK_FIELD("message", text(4096), true, "The system's reason when `status` is `refused`.")),
          TEXT("The answer to one request."));
    shape(schema, TEXT("PasskeyPrf"),
          LIST_OF(struct field_decl_list,
                  APK_FIELD("enabled", boolean, false, "Whether this passkey can derive values."),
                  APK_FIELD("first", text(64), true, "Secret value for the first input, in base64url."),
                  APK_FIELD("second", text(64), true, "Secret value for the second input, in base64url.")),
          TEXT("Values only this passkey can derive."));
    enumeration(schema, TEXT("PasskeyStatus"),
                TEXTS(TEXT("completed"), TEXT("cancelled"), TEXT("missing"), TEXT("exists"), TEXT("unsupported"), TEXT("refused")),
                TEXT("How a request ended."));
    ceremony(schema, CREATE, TEXT("The server's PublicKeyCredentialCreationOptionsJSON."),
             TEXT("Register a passkey for an account."));
    ceremony(schema, GET, TEXT("The server's PublicKeyCredentialRequestOptionsJSON."),
             TEXT("Sign the server's challenge with a passkey."));
    PUSH(&schema->operations, operation(PASSKEYS_SUPPORTED, boolean, EXECUTION_AFFINITY_MAIN,
                                        TEXT("Whether this app and system can use passkeys. Asks the person nothing.")));
}

// Each of these packages owns one core slice and at most one stream. The slice
// keeps every operation, while a stream is linked only when the plan uses it.
bool apk_stage_system_schema(const struct plan *plan, struct slice id, struct module_schema *schema,
                             struct slice *error) {
    static const struct {
        struct slice package, declaration;
        void (*build)(struct module_schema *);
    } packages[] = {
        {DEVICE_PACKAGE_ID, APK_SOURCE(device_declaration), device},
        {LOCAL_AUTH_PACKAGE_ID, APK_SOURCE(auth_declaration), local_auth},
        {LOCAL_NETWORK_PACKAGE_ID, APK_SOURCE(network_declaration), local_network},
        {LOCATION_PACKAGE_ID, APK_SOURCE(location_declaration), location},
        {PASSKEYS_PACKAGE_ID, APK_SOURCE(passkeys_declaration), passkeys},
    };
    struct slice package = local_provider_interface(id);
    struct module_schema linked = {
        .package_id = package,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
    };
    struct slice request = {};
    for (size_t i = 0; i < sizeof packages / sizeof *packages; i++) {
        if (slice_equal(package, packages[i].package)) {
            packages[i].build(&linked);
            request = format("schema:core:{}", apk_declaration_digest(packages[i].declaration));
            break;
        }
    }
    if (!request.length) {
        *error = format("No Android system provider for {}", id);
        return false;
    }
    bool selected = false, stream = false;
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        bool live = linked.streams.count && slice_equal(name, linked.streams.at[0].name);
        bool known = live;
        EACH (op, linked.operations)
            known |= slice_equal(name, op->name);
        if (!known) {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        if (row->send == live || row->live != live || !slice_equal(plan_str(plan, row->request), request)) {
            *error = format("Recompile {} with the installed core schema", id);
            return false;
        }
        selected = true;
        stream |= live;
    }
    if (!selected) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    if (!stream)
        linked.streams = (struct stream_decl_list){};
    *schema = linked;
    return true;
}
