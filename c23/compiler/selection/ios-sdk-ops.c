// modules/schema/src/local/apple.rs and modules/packages/*/src/{schema,lib}.rs
#include "ios-providers.h"
#include "apk-provider-schema.h"
#include "apk-stage-personal.h"
#include "apk-stage-system.h"

static const char dictionary_contract[] = {
#embed "../../../modules/packages/dictionary/module.contract"
};
static const char dictionary_declaration[] = {
#embed "../../../modules/registry/declarations/dictionary.json"
};
static const char translation_contract[] = {
#embed "../../../modules/packages/translation/module.contract"
};
static const char translation_declaration[] = {
#embed "../../../modules/registry/declarations/translation.json"
};

static struct provider_decl *provider(struct module_schema *schema, struct slice binding, enum receipt_class receipt) {
    struct provider_decl ios = ios_provider(binding, receipt);
    schema->providers = LIST_OF(struct provider_decl_list, ios);
    return schema->providers.at;
}

static struct bundle_contribution purpose(struct slice key, struct slice text) {
    return (struct bundle_contribution){.kind = BUNDLE_CONTRIBUTION_INFO_PLIST, .info_plist = {key, text}};
}

// These six packages have the same declaration digest, calls, resources and stream
// selection on both mobile targets. Only the contributions and providers differ.
static bool system_schema(const struct plan *plan, struct slice id, struct module_schema *schema, struct slice *error) {
    struct slice package = local_provider_interface(id);
    bool contacts = slice_equal(package, CONTACTS_PACKAGE_ID);
    if (contacts) {
        TRY(apk_stage_personal_schema(plan, id, schema, error));
    } else if (slice_equal(package, DEVICE_PACKAGE_ID) || slice_equal(package, LOCAL_AUTH_PACKAGE_ID)
               || slice_equal(package, LOCAL_NETWORK_PACKAGE_ID) || slice_equal(package, LOCATION_PACKAGE_ID)
               || slice_equal(package, PASSKEYS_PACKAGE_ID)) {
        TRY(apk_stage_system_schema(plan, id, schema, error));
    } else {
        *error = format("No iOS provider for {}", id);
        return false;
    }
    struct slice_decl *core = &schema->slices.at[0];
    core->contributions = (struct bundle_contribution_list){};
    struct slice_list sources;
    if (contacts) {
        schema->doc = TEXT("Let a person choose contacts in the system's picker.");
        schema->shapes.at[0].doc = TEXT("The requested properties of one contact. The others are empty.");
        schema->enums.at[0].doc = TEXT("What the app receives of each contact.");
        core->doc = TEXT("Choose contacts without access to the others.");
        schema->operations.at[0].doc = TEXT("Open the picker. Closing it answers an empty list.");
        provider(schema, TEXT("CNContactPickerViewController"), RECEIPT_CLASS_ATTENDED);
        sources = TEXTS(TEXT("swift/Contacts.swift"));
    } else if (slice_equal(package, DEVICE_PACKAGE_ID)) {
        provider(schema, TEXT("device_ios"), RECEIPT_CLASS_UNATTENDED);
        sources = TEXTS(TEXT("swift/ExactDevice.swift"), TEXT("swift/DeviceProvider.swift"));
    } else if (slice_equal(package, LOCAL_AUTH_PACKAGE_ID)) {
        struct provider_decl *auth = provider(schema, TEXT("LocalAuthentication"), RECEIPT_CLASS_ATTENDED);
        PUSH(&auth->contributions, purpose(TEXT("NSFaceIDUsageDescription"),
                                           TEXT("Authenticate to protect sensitive data.")));
        sources = TEXTS(TEXT("swift/ExactLocalAuth.swift"), TEXT("swift/LocalAuthProvider.swift"));
    } else if (slice_equal(package, LOCAL_NETWORK_PACKAGE_ID)) {
        provider(schema, TEXT("NWBrowser"), RECEIPT_CLASS_ATTENDED);
        PUSH(&core->contributions, purpose(TEXT("NSLocalNetworkUsageDescription"),
                                           TEXT("Finds devices on your network.")));
        sources = TEXTS(TEXT("swift/LocalNetwork.swift"));
    } else if (slice_equal(package, LOCATION_PACKAGE_ID)) {
        provider(schema, TEXT("CLLocationManager"), RECEIPT_CLASS_UNATTENDED);
        PUSH(&core->contributions, purpose(TEXT("NSLocationWhenInUseUsageDescription"),
                                           TEXT("Shows what is near you.")));
        sources = TEXTS(TEXT("swift/Location.swift"));
    } else {
        struct provider_decl *passkeys = provider(schema, TEXT("ASAuthorizationController"), RECEIPT_CLASS_ATTENDED);
        passkeys->required_config_keys = TEXTS(TEXT("passkeys.rpId"));
        sources = TEXTS(TEXT("swift/Passkeys.swift"), TEXT("swift/PasskeyOptions.swift"));
    }
    PUSH(&core->contributions, apk_sources(MODULES_TARGET_IOS, sources));
    return true;
}

static bool dictionary(struct module_schema *schema, struct slice *error) {
    struct local_interface_use_decl_list_pair parsed;
    TRY(parse_read(APK_SOURCE(dictionary_contract), DICTIONARY_PACKAGE_ID, &parsed, error));
    *schema = parsed.first.schema;
    schema->kind = MODULES_MODULE_KIND_FIRST_PARTY;
    schema->version = TEXT("0.1.0");
    schema->doc = TEXT("Check for a definition and show it in the system dictionary.");
    provider(schema, TEXT("UIReferenceLibraryViewController, Dictionary Services"), RECEIPT_CLASS_UNATTENDED);
    struct slice_decl *core = &schema->slices.at[0];
    core->link_unit = TEXT("exact_pkg_dictionary");
    PUSH(&core->contributions, apk_sources(MODULES_TARGET_IOS, TEXTS(TEXT("swift/Dictionary.swift"))));
    EACH (op, schema->operations) {
        if (!slice_list_has(DICTIONARY_CALLS, op->name)) {
            *error = format("No iOS dictionary implementation for {}", op->name);
            return false;
        }
    }
    return true;
}

static bool translation(struct module_schema *schema, struct slice *error) {
    struct local_interface_use_decl_list_pair parsed;
    TRY(parse_read(APK_SOURCE(translation_contract), TRANSLATION_PACKAGE_ID, &parsed, error));
    *schema = parsed.first.schema;
    schema->kind = MODULES_MODULE_KIND_FIRST_PARTY;
    schema->version = TEXT("0.1.0");
    schema->doc = TEXT("Check language pairs, prepare downloads and translate offline.");
    struct provider_decl *ios = provider(schema, TEXT("Translation"), RECEIPT_CLASS_UNATTENDED);
    ios->targets.at[0].min_os = (struct slice_option){true, TEXT("26.0")};
    struct slice_decl core = schema->slices.at[0];
    schema->slices = (struct slice_decl_list){};
    EACH (op, schema->operations) {
        struct slice name = {};
        EACH (part, TRANSLATION_CALLS) {
            if (slice_list_has(part->second, op->name)) {
                name = part->first;
                break;
            }
        }
        if (!name.length) {
            *error = format("No iOS translation implementation for {}", op->name);
            return false;
        }
        op->slice = name;
        struct slice_decl part = core;
        part.name = name;
        part.link_unit = format("exact_pkg_translation_{}", name);
        struct slice file = format("swift/{}.swift", names_pascal_slug(name));
        PUSH(&part.contributions, apk_sources(MODULES_TARGET_IOS, TEXTS(TEXT("swift/Pair.swift"), file)));
        PUSH(&schema->slices, part);
    }
    return true;
}

bool ios_sdk_ops(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                 struct slice *error) {
    (void)app;
    *out = (struct ios_sdk){};
    struct slice package = local_provider_interface(id);
    if (slice_equal(package, DICTIONARY_PACKAGE_ID)) {
        TRY(dictionary(&out->schema, error));
        return ios_linked_slice(plan, id, &out->schema, APK_SOURCE(dictionary_declaration), error);
    }
    if (slice_equal(package, TRANSLATION_PACKAGE_ID)) {
        TRY(translation(&out->schema, error));
        return ios_linked_slice(plan, id, &out->schema, APK_SOURCE(translation_declaration), error);
    }
    return system_schema(plan, id, &out->schema, error);
}
