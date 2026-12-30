// android/tool/src/native_views.rs
#include "apk-stage-packages.h"
#include "apk-provider-schema.h"
#include "apk-stage-bindings.h"
#include "apk-stage-maps.h"
#include "apk-stage-media.h"
#include "apk-stage-permission.h"
#include "apk-stage-record.h"
#include "../base/file.h"

static const char info_source[] = {
#embed "../../../modules/packages/device/android/ExactDevice.kt"
};
static const char provider_source[] = {
#embed "../../../modules/packages/device/android/DeviceProvider.kt"
};
static const char reminder_source[] = {
#embed "../../../modules/packages/notifications/android/ReminderProvider.kt"
};
static const char browser_source[] = {
#embed "../../../modules/packages/in-app-browser/android/Browser.kt"
};
static const char read_text_source[] = {
#embed "../../../modules/packages/clipboard/android/ReadText.kt"
};
static const char write_text_source[] = {
#embed "../../../modules/packages/clipboard/android/Write.kt"
};
static const char write_options_source[] = {
#embed "../../../modules/packages/clipboard/android/WriteOptions.kt"
};
static const char write_clip_source[] = {
#embed "../../../modules/packages/clipboard/android/ClipboardText.kt"
};
static const char write_html_source[] = {
#embed "../../../modules/packages/clipboard/android/WriteHtml.kt"
};
static const char sanitizer_source[] = {
#embed "../../../modules/packages/clipboard/android/Sanitizer.kt"
};
static const char contacts_source[] = {
#embed "../../../modules/packages/contacts/android/Contacts.kt"
};
static const char auth_source[] = {
#embed "../../../modules/packages/local-auth/android/LocalAuth.kt"
};
static const char network_source[] = {
#embed "../../../modules/packages/local-network/android/LocalNetwork.kt"
};
static const char location_source[] = {
#embed "../../../modules/packages/location/android/Location.kt"
};
static const char passkeys_source[] = {
#embed "../../../modules/packages/passkeys/android/Passkeys.kt"
};

static bool calls(const struct module_schema *schema, struct slice name) {
    EACH (op, schema->operations)
        if (slice_equal(op->name, name))
            return true;
    return false;
}

static void permissions(struct apk_stage_context *s, struct slice_list asked) {
    EACH (name, asked)
        slice_set_add(&s->permissions, *name);
}

static void prompt(struct apk_stage_context *s, struct slice id, struct slice op, struct slice permission) {
    put_format(&s->prompts, "        \"{}/{}\" -> setOf(\"{}\")\n", id, op, permission);
}

static void call(struct apk_stage_context *s, struct slice id, struct slice receiver) {
    put_format(&s->calls, "        \"{}\" -> {}(context, operation, arguments, command) "
               "{{ bytes, latest -> emitSample(context, bytes, latest) }}\n", id, receiver);
}

static bool device(struct apk_stage_context *s, struct slice id, struct slice *error) {
    struct module_schema schema;
    struct slice permission;
    TRY(apk_stage_permitted(s, id, &schema, &permission, error));
    slice_set_add(&s->permissions, permission);
    TRY(apk_stage_device_slice(&schema, s->dir, error));
    TRY(apk_stage_write(s->dir, TEXT("ExactDevice.kt"), APK_SOURCE(info_source), error));
    TRY(apk_stage_write(s->dir, TEXT("DeviceProvider.kt"), APK_SOURCE(provider_source), error));
    put(&s->held, TEXT("    private val device = exact.modules.exact_device.DeviceProvider()\n"));
    PUSH(&s->closes, TEXT("device.close()"));
    struct slice_option bindings;
    TRY(apk_stage_bindings(&schema, TEXT("exact.android.app"), TEXT("DeviceProvider"),
                           TEXT("exact.modules.exact_device"), &bindings, error));
    if (!bindings.some) {
        *error = TEXT("Missing device operations");
        return false;
    }
    TRY(apk_stage_write(s->dir, TEXT("DeviceBindings.kt"), bindings.value, error));
    s->sources += 5;
    call(s, id, TEXT("device.invokeExact"));
    return true;
}

static bool notifications(struct apk_stage_context *s, struct slice id, struct slice *error) {
    struct module_schema schema;
    struct slice_list asked;
    TRY(apk_stage_granted(s, id, &schema, &asked, error));
    TRY(apk_stage_write(s->dir, TEXT("ReminderProvider.kt"), APK_SOURCE(reminder_source), error));
    struct slice_option settings = {};
    if (s->pushes) {
        struct slice package, ignored;
        struct slice_option build = environment(TEXT("EXACT_ANDROID_PACKAGE"));
        if (!build.some || !android_package(build.value, &package, &ignored)) {
            struct manifest manifest = {.json = s->config};
            TRY(android_identity(&manifest, true, &package, nullptr, nullptr, error));
        }
        TRY(apk_push_settings(s->app, package, &settings.value, error));
        settings.some = true;
    }
    struct slice channels;
    TRY(apk_stage_notifications(s->app, s->dir, settings, &channels, error));
    struct slice pkg = TEXT("exact.modules.exact_notifications");
    if (s->pushes) {
        TRY(apk_push_sources(s->dir, channels, error));
        channels = format("{}.pushChannels", pkg);
    }
    put_format(&s->held, "    private val reminders = {}.ReminderProvider({})\n", pkg, channels);
    PUSH(&s->closes, TEXT("reminders.close()"));
    struct slice_list targets = {};
    for (uint32_t i = 0; i < 2; i++) {
        bool push = i == 1;
        struct module_schema part = schema;
        part.slices = (struct slice_decl_list){};
        part.operations = (struct operation_decl_list){};
        EACH (slice, schema.slices)
            if (slice_is(slice->name, "push") == push)
                PUSH(&part.slices, *slice);
        EACH (op, schema.operations)
            if (slice_is(op->slice, "push") == push)
                PUSH(&part.operations, *op);
        struct slice name = push ? TEXT("Push") : TEXT("Reminder");
        struct slice_option bindings;
        TRY(apk_stage_bindings(&part, TEXT("exact.android.app"), format("{}Provider", name),
                               pkg, &bindings, error));
        if (bindings.some) {
            TRY(apk_stage_write(s->dir, format("{}Bindings.kt", name), bindings.value, error));
            PUSH(&targets, push ? TEXT("push") : TEXT("reminders"));
            s->sources += 2;
        }
    }
    if (s->pushes)
        put_format(&s->held, "    private val push = {}.PushProvider(reminders)\n", pkg);
    EACH (permission, asked) {
        if (calls(&schema, SCHEDULE))
            prompt(s, id, SCHEDULE, *permission);
        if (calls(&schema, SUBSCRIBE))
            prompt(s, id, SUBSCRIBE, *permission);
        slice_set_add(&s->permissions, *permission);
    }
    if (!targets.count) {
        *error = TEXT("Missing reminder operations");
        return false;
    }
    struct slice receiver = targets.count == 2
        ? TEXT("(if (operation.endsWith(\"Push\")) push::invokeExact else reminders::invokeExact)")
        : format("{}.invokeExact", targets.at[0]);
    call(s, id, receiver);
    return true;
}

static bool source(struct apk_stage_context *s, struct slice name, struct slice data, struct slice *error) {
    TRY(apk_stage_write(s->dir, name, data, error));
    s->sources++;
    return true;
}

static bool clipboard(struct apk_stage_context *s, const struct module_schema *schema, struct slice *error) {
    if (calls(schema, READ_TEXT))
        TRY(source(s, TEXT("ReadText.kt"), APK_SOURCE(read_text_source), error));
    if (calls(schema, WRITE_TEXT) || calls(schema, WRITE_HTML)) {
        TRY(source(s, TEXT("Write.kt"), APK_SOURCE(write_text_source), error));
        TRY(source(s, TEXT("WriteOptions.kt"), APK_SOURCE(write_options_source), error));
        TRY(source(s, TEXT("WriteClip.kt"), APK_SOURCE(write_clip_source), error));
    }
    if (calls(schema, WRITE_HTML)) {
        TRY(source(s, TEXT("WriteHtml.kt"), APK_SOURCE(write_html_source), error));
        TRY(source(s, TEXT("Sanitizer.kt"), APK_SOURCE(sanitizer_source), error));
    }
    return true;
}

static const char browser_declaration[] = {
#embed "../../../modules/registry/declarations/in-app-browser.json"
};

static bool browser(const struct plan *plan, struct slice id, struct module_schema *schema, struct slice *error) {
    struct slice request = format("schema:{}:{}", BROWSER_CORE, apk_declaration_digest(APK_SOURCE(browser_declaration)));
    bool selected = false;
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        if (!slice_equal(name, OPEN)) {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        if (!row->send || row->live || !slice_equal(plan_str(plan, row->request), request)) {
            *error = format("Recompile {} with the installed {} schema", id, BROWSER_CORE);
            return false;
        }
        selected = true;
    }
    if (!selected) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    schema->package_id = BROWSER_PACKAGE_ID;
    schema->kind = MODULES_MODULE_KIND_FIRST_PARTY;
    PUSH(&schema->slices, ((struct slice_decl){.name = BROWSER_CORE}));
    struct modules_shape_decl result = {.name = TEXT("BrowserResult")};
    PUSH(&result.fields, ((struct field_decl){.name = TEXT("dismissed"), .ty.kind = TYPE_REF_BOOL}));
    PUSH(&schema->shapes, result);
    struct operation_decl open = {
        .name = OPEN, .slice = BROWSER_CORE, .result = apk_named(result.name),
        .requires_user_activation = true, .requires_foreground = true,
    };
    PUSH(&open.args, ((struct field_decl){
        .name = TEXT("url"), .ty = {.kind = TYPE_REF_STRING, .string.max_bytes = {true, 4096}},
    }));
    PUSH(&schema->operations, open);
    return true;
}

bool apk_stage_package(struct apk_stage_context *s, struct slice id, uint32_t idx, struct slice *error) {
    struct slice package = local_provider_interface(id);
    struct module_schema schema = {};
    struct slice_list asked = {}, approved = {};
    if (slice_equal(package, MEDIA_PACKAGE_ID)) {
        TRY(apk_stage_granted(s, id, &schema, &asked, error));
        TRY(apk_stage_media(s, id, &schema, asked, error));
        permissions(s, asked);
        return true;
    }
    if (slice_equal(package, DEVICE_PACKAGE_ID))
        return device(s, id, error);
    if (slice_equal(package, NOTIFICATIONS))
        return notifications(s, id, error);

    struct slice pkg;
    if (slice_equal(package, BROWSER_PACKAGE_ID)) {
        TRY(browser(s->plan, id, &schema, error));
        TRY(source(s, TEXT("Browser.kt"), APK_SOURCE(browser_source), error));
        s->custom_tabs = true;
        pkg = TEXT("exact.modules.exact_in_app_browser");
    } else if (slice_equal(package, CLIPBOARD_PACKAGE_ID)) {
        TRY(apk_stage_granted(s, id, &schema, &asked, error));
        TRY(clipboard(s, &schema, error));
        pkg = TEXT("exact.modules.exact_clipboard");
    } else if (slice_equal(package, CONTACTS_PACKAGE_ID)) {
        TRY(apk_stage_granted(s, id, &schema, &asked, error));
        TRY(source(s, TEXT("Contacts.kt"), APK_SOURCE(contacts_source), error));
        pkg = TEXT("exact.modules.exact_contacts");
    } else if (slice_equal(package, LOCAL_AUTH_PACKAGE_ID) || slice_equal(package, LOCAL_NETWORK_PACKAGE_ID)) {
        struct slice permission;
        TRY(apk_stage_permitted(s, id, &schema, &permission, error));
        slice_set_add(&s->permissions, permission);
        if (slice_equal(package, LOCAL_AUTH_PACKAGE_ID)) {
            TRY(source(s, TEXT("LocalAuth.kt"), APK_SOURCE(auth_source), error));
            pkg = TEXT("exact.modules.exact_local_auth");
        } else {
            TRY(source(s, TEXT("LocalNetwork.kt"), APK_SOURCE(network_source), error));
            pkg = TEXT("exact.modules.exact_local_network");
        }
    } else if (slice_equal(package, LOCATION_PACKAGE_ID)) {
        struct slice permission;
        TRY(apk_stage_permitted(s, id, &schema, &permission, error));
        TRY(source(s, TEXT("Location.kt"), APK_SOURCE(location_source), error));
        prompt(s, id, POSITION, permission);
        PUSH(&approved, permission);
        pkg = TEXT("exact.modules.exact_location");
    } else if (slice_equal(package, PASSKEYS_PACKAGE_ID)) {
        TRY(source(s, TEXT("Passkeys.kt"), APK_SOURCE(passkeys_source), error));
        TRY(apk_stage_granted(s, id, &schema, &asked, error));
        pkg = TEXT("exact.modules.exact_passkeys");
    } else if (slice_equal(id, SCANNER_PROVIDER)) {
        if (s->scanned)
            return true;
        s->scanned = true;
        TRY(apk_stage_granted(s, id, &schema, &asked, error));
        permissions(s, asked);
        struct slice_list names = TEXTS(TEXT("Formats.kt"), TEXT("BarcodeScanner.kt"), TEXT("Camera.kt"),
                                       TEXT("Codes.kt"), TEXT("Sightings.kt"));
        struct slice_list files = apk_scanner_sources(schema.views.count != 0);
        for (uint32_t i = 0; i < files.count; i++)
            TRY(source(s, names.at[i], files.at[i], error));
        pkg = TEXT("exact.modules.exact_barcode_scanner");
    } else if (slice_equal(id, MAPS_PROVIDER)) {
        TRY(apk_stage_maps(s, error));
        TRY(apk_map_schema(level_of(s->plan), &schema, error));
        pkg = TEXT("exact.modules.exact_maps");
    } else {
        *error = format("No Android provider for {}", id);
        return false;
    }
    return apk_stage_provider(s, idx, id, &schema, pkg, approved, error);
}
