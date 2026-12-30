// modules/schema/src/local/apple.rs and modules/packages/{in-app-browser,clipboard,barcode-scanner,webview}
#include "ios-providers.h"
#include "apk-provider-schema.h"
#include "../base/file.h"
#include "../clipboard/clipboard.h"

static const char browser_declaration[] = {
#embed "../../../modules/registry/declarations/in-app-browser.json"
};
static const char browser_swift[] = {
#embed "../../../modules/packages/in-app-browser/swift/Browser.swift"
};
static const char clipboard_declaration[] = {
#embed "../../../modules/registry/declarations/clipboard.json"
};

static struct module_schema browser_schema(void) {
    struct modules_shape_decl result = {
        .name = TEXT("BrowserResult"),
        .doc = TEXT("How the presentation ended."),
    };
    PUSH(&result.fields, APK_FIELD("dismissed", ((struct type_ref){.kind = TYPE_REF_BOOL}), false,
                                  "True after dismissal, false for a handoff to the default browser."));
    struct operation_decl open = {
        .name = OPEN,
        .slice = BROWSER_CORE,
        .affinity = EXECUTION_AFFINITY_MAIN,
        .result = apk_named(result.name),
        .errors = TEXTS(TEXT("InvalidURL"), TEXT("Busy"), TEXT("Unavailable"), TEXT("Cancelled")),
        .resources = LIST_OF(struct resource_key_list, resource_key_new(BROWSER_PACKAGE_ID, TEXT("browser"))),
        .contention = CONTENTION_POLICY_BUSY,
        .requires_user_activation = true,
        .requires_foreground = true,
        .doc = TEXT("Present a link from the calling screen."),
    };
    struct type_ref url = {.kind = TYPE_REF_STRING, .string.max_bytes = {true, 4096}};
    PUSH(&open.args, APK_FIELD("url", url, false, "Absolute HTTP or HTTPS URL."));
    // The digest includes the declaration's complete list of adapter sources in target order.
    struct slice_decl slice = {
        .name = BROWSER_CORE,
        .link_unit = TEXT("exact_pkg_in_app_browser_core"),
        .doc = TEXT("Read one source link."),
        .contributions = LIST_OF(struct bundle_contribution_list,
            apk_sources(MODULES_TARGET_IOS, TEXTS(TEXT("swift/Browser.swift"))),
            apk_sources(MODULES_TARGET_MACOS, TEXTS(TEXT("swift/Browser.swift"))),
            apk_sources(MODULES_TARGET_ANDROID, TEXTS(TEXT("android/Browser.kt"))),
            apk_sources(MODULES_TARGET_WEB, TEXTS(TEXT("web/in-app-browser.mjs")))),
    };
    return (struct module_schema){
        .package_id = BROWSER_PACKAGE_ID,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
        .doc = TEXT("Open a web link in the system browser."),
        .shapes = LIST_OF(struct modules_shape_decl_list, result),
        .slices = LIST_OF(struct slice_decl_list, slice),
        .providers = LIST_OF(struct provider_decl_list,
                             ios_provider(TEXT("SFSafariViewController"), RECEIPT_CLASS_UNATTENDED)),
        .operations = LIST_OF(struct operation_decl_list, open),
    };
}

static bool browser(const struct plan *plan, struct slice id, struct module_schema *schema, struct slice *error) {
    *schema = browser_schema();
    TRY(ios_linked_slice(plan, id, schema, APK_SOURCE(browser_declaration), error));
    struct slice file = path_join(ios_sdk_root(BROWSER_PACKAGE_ID), TEXT("swift/Browser.swift"));
    struct slice actual;
    struct file_error io;
    if (!file_read_text(file, &actual, &io) || !slice_equal(actual, APK_SOURCE(browser_swift))) {
        *error = format("openBrowser needs the matching Browser.swift. Reinstall the Apple toolchain with {}.",
                        BROWSER_PACKAGE_ID);
        return false;
    }
    return true;
}

static bool clipboard(const struct plan *plan, struct slice id, struct module_schema *schema, struct slice *error) {
    *schema = clipboard_schema();
    // Writes go through the session writer. Only these reads link a Swift call provider on iOS.
    struct operation_decl_list allowed = {};
    EACH (op, schema->operations) {
        if (local_links_call(CLIPBOARD_PACKAGE_ID, op->slice, op->name, TEXT("ios"))) {
            op->resources.count = 0;
            PUSH(&allowed, *op);
        }
    }
    schema->operations = allowed;
    schema->streams.count = 0;
    TRY(ios_linked_slice(plan, id, schema, APK_SOURCE(clipboard_declaration), error));
    EACH (slice, schema->slices)
        EACH (op, schema->operations)
            if (slice_equal(slice->name, op->slice))
                slice->grants = op->grants;
    return true;
}

static bool scanner(const struct plan *plan, struct ios_sdk *out, struct slice *error) {
    // Both hosts validate the same view tag and schema digest, even for a formats-only request.
    TRY(apk_scanner(plan, &out->schema, error));
    out->schema.providers.at[0] = ios_provider(TEXT("AVCaptureMetadataOutput"), RECEIPT_CLASS_ATTENDED);
    struct slice_set sources = {};
    EACH (slice, out->schema.slices) {
        EACH (item, slice->contributions) {
            if (item->kind != BUNDLE_CONTRIBUTION_ADAPTER_SOURCES || item->adapter_sources.target != MODULES_TARGET_IOS)
                continue;
            EACH (file, item->adapter_sources.paths)
                if (!out->schema.views.count || !slice_is(*file, "swift/Viewless.swift"))
                    slice_set_add(&sources, *file);
        }
    }
    out->sources = (struct slice_list){sources.at, sources.count, sources.room};
    return true;
}

bool ios_sdk_views(struct slice app, const struct plan *plan, struct slice id, struct ios_sdk *out,
                   struct slice *error) {
    (void)app;
    *out = (struct ios_sdk){};
    struct slice package = local_provider_interface(id);
    if (slice_equal(package, BROWSER_PACKAGE_ID))
        return browser(plan, id, &out->schema, error);
    if (slice_equal(package, CLIPBOARD_PACKAGE_ID))
        return clipboard(plan, id, &out->schema, error);
    if (slice_equal(id, SCANNER_PROVIDER))
        return scanner(plan, out, error);
    if (slice_equal(id, BROWSER_PROVIDER))
        *error = TEXT("Recompile for macOS with the installed @exact/webview schema.");
    else
        *error = format("No iOS provider for {}", id);
    return false;
}
