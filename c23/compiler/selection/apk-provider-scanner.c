// modules/packages/barcode-scanner/src/schema.rs
#include "apk-provider-schema.h"

static const char scanner_contract[] = {
#embed "../../../modules/packages/barcode-scanner/module.contract"
};
static const char scanner_declaration[] = {
#embed "../../../modules/registry/declarations/barcode-scanner.json"
};

bool apk_scanner(const struct plan *plan, struct module_schema *out, struct slice *error) {
    struct local_interface_use_decl_list_pair parsed;
    TRY(parse_read(APK_SOURCE(scanner_contract), SCANNER_PACKAGE_ID, &parsed, error));
    struct module_schema schema = parsed.first.schema;
    struct slice hash = apk_declaration_digest(APK_SOURCE(scanner_declaration));
    struct slice core = format("schema:{}:{}", SCANNER_VIEW, hash);
    struct slice formats = format("schema:{}:{}", SCANNER_NAMES, hash);
    struct slice tag = local_view_tag(SCANNER_PROVIDER, schema.views.at[0].name);
    bool view = false, calls = false;
    EACH (row, plan->views) {
        if (!slice_equal(plan_str(plan, row->package), SCANNER_PROVIDER))
            continue;
        if (view || !slice_equal(plan_str(plan, row->extension), core)
            || !slice_equal(plan_str(plan, row->tag), tag))
            goto stale;
        view = true;
    }
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), SCANNER_PROVIDER))
            continue;
        if (!slice_equal(plan_str(plan, row->request), formats)
            || !slice_equal(plan_str(plan, row->declared), SCANNER_SUPPORTED))
            goto stale;
        calls = true;
    }
    if (!view && !calls)
        goto stale;

    schema.kind = MODULES_MODULE_KIND_FIRST_PARTY;
    schema.version = TEXT("0.1.0");
    schema.doc = TEXT("A live camera view that reports the codes it sees.");
    PUSH(&schema.enums, ((struct modules_enum_decl){TEXT("BarcodeFormat"), FORMATS, TEXT("A kind of barcode.")}));
    PUSH(&schema.enums, ((struct modules_enum_decl){
        TEXT("FacingMode"), TEXTS(TEXT("environment"), TEXT("user")),
        TEXT("The camera that looks away from the person, or at the person."),
    }));
    PUSH(&schema.enums, ((struct modules_enum_decl){
        TEXT("ScannerReason"), TEXTS(TEXT("denied"), TEXT("missing"), TEXT("failed")),
        TEXT("No permission, no camera, or a camera that does not start."),
    }));
    schema.providers.at[0] = apk_provider(TEXT("default"), TEXT("CameraDevice"), RECEIPT_CLASS_ATTENDED);
    struct slice_decl slice = schema.slices.at[0];
    schema.slices.count = 0;
    if (view) {
        slice.link_unit = TEXT("exact_pkg_barcode_scanner_core");
        PUSH(&slice.contributions, ((struct bundle_contribution){
            .kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, .android_permission = {TEXT("android.permission.CAMERA")},
        }));
        PUSH(&slice.contributions, apk_sources(MODULES_TARGET_IOS,
             TEXTS(TEXT("swift/BarcodeScanner.swift"), TEXT("swift/Camera.swift"),
                   TEXT("swift/Formats.swift"), TEXT("swift/Sightings.swift"))));
        PUSH(&slice.contributions, apk_sources(MODULES_TARGET_ANDROID,
             TEXTS(TEXT("android/BarcodeScanner.kt"), TEXT("android/Camera.kt"), TEXT("android/Codes.kt"),
                   TEXT("android/Formats.kt"), TEXT("android/Sightings.kt"))));
        PUSH(&schema.slices, slice);
    } else {
        schema.views.count = 0;
    }
    if (calls) {
        struct slice_decl names = {
            .name = SCANNER_NAMES,
            .link_unit = TEXT("exact_pkg_barcode_scanner_formats"),
        };
        PUSH(&names.contributions, apk_sources(MODULES_TARGET_IOS,
             TEXTS(TEXT("swift/Formats.swift"), TEXT("swift/SupportedFormats.swift"), TEXT("swift/Viewless.swift"))));
        PUSH(&names.contributions, apk_sources(MODULES_TARGET_ANDROID, TEXTS(TEXT("android/Formats.kt"))));
        PUSH(&schema.slices, names);
        schema.operations.at[0].slice = SCANNER_NAMES;
    } else {
        schema.operations.count = 0;
    }
    *out = schema;
    return true;
stale:
    *error = format("Recompile the app with the installed {} schema.", SCANNER_PACKAGE_ID);
    return false;
}
