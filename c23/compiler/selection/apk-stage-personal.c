// modules/schema/src/local.rs and modules/packages/{clipboard,contacts}/src/lib.rs
#include "apk-stage-personal.h"
#include "apk-provider-schema.h"

static const char clipboard_declaration[] = {
#embed "../../../modules/registry/declarations/clipboard.json"
};
static const char contacts_declaration[] = {
#embed "../../../modules/registry/declarations/contacts.json"
};

static struct type_ref list_of(struct type_ref item) {
    return (struct type_ref){.kind = TYPE_REF_LIST, .list.item = BOX(item)};
}

static void contacts(struct module_schema *schema) {
    struct type_ref strings = list_of((struct type_ref){.kind = TYPE_REF_STRING, .string.max_bytes = {true, 4096}});
    struct modules_shape_decl info = {.name = TEXT("ContactInfo")};
    PUSH(&info.fields, APK_FIELD("name", strings, false, "Display names."));
    PUSH(&info.fields, APK_FIELD("email", strings, false, "Email addresses."));
    PUSH(&info.fields, APK_FIELD("tel", strings, false, "Telephone numbers as written."));
    PUSH(&schema->shapes, info);
    struct modules_enum_decl property = {
        .name = TEXT("ContactProperty"),
        .members = TEXTS(TEXT("name"), TEXT("email"), TEXT("tel")),
    };
    PUSH(&schema->enums, property);
    struct slice_decl core = {.name = CONTACTS_CORE, .link_unit = TEXT("exact_pkg_contacts_core")};
    PUSH(&core.contributions, apk_sources(MODULES_TARGET_ANDROID, TEXTS(TEXT("android/Contacts.kt"))));
    PUSH(&schema->slices, core);
    PUSH(&schema->providers, apk_provider(TEXT("default"), TEXT("ACTION_PICK_CONTACTS"), RECEIPT_CLASS_ATTENDED));
    struct operation_decl op = {
        .name = SELECT,
        .slice = CONTACTS_CORE,
        .affinity = EXECUTION_AFFINITY_MAIN,
        .result = list_of(apk_named(info.name)),
        .errors = TEXTS(TEXT("InvalidArgument"), TEXT("Busy"), TEXT("Unavailable"), TEXT("Cancelled")),
        .contention = CONTENTION_POLICY_BUSY,
        .requires_user_activation = true,
        .requires_foreground = true,
    };
    PUSH(&op.args, APK_FIELD("properties", list_of(apk_named(property.name)), false, "At least one property."));
    struct type_ref boolean = {.kind = TYPE_REF_BOOL};
    PUSH(&op.args, APK_FIELD("multiple", boolean, true, "Let the person choose several contacts."));
    PUSH(&op.resources, {CONTACTS_PACKAGE_ID, TEXT("picker")});
    PUSH(&schema->operations, op);
}

static struct grant_spec capability(struct slice name) {
    return (struct grant_spec){.kind = GRANT_SPEC_CAPABILITY, .capability = {name}};
}

static void clipboard(struct module_schema *schema, struct slice_set calls) {
    struct type_ref string = {.kind = TYPE_REF_STRING}, boolean = {.kind = TYPE_REF_BOOL};
    struct modules_shape_decl text = {.name = TEXT("ClipboardText")};
    PUSH(&text.fields, APK_FIELD("text", apk_optional(string), false, "Plain text read from the clipboard."));
    PUSH(&schema->shapes, text);
    struct modules_shape_decl kinds = {.name = TEXT("ClipboardKinds")};
    PUSH(&kinds.fields, APK_FIELD("text", boolean, false, "Plain text."));
    PUSH(&kinds.fields, APK_FIELD("url", boolean, false, "An address or a list of files."));
    PUSH(&kinds.fields, APK_FIELD("html", boolean, false, "HTML."));
    PUSH(&kinds.fields, APK_FIELD("image", boolean, false, "A picture."));
    PUSH(&schema->shapes, kinds);
    struct slice_decl core = {
        .name = CLIPBOARD_CORE,
        .link_unit = TEXT("exact_clipboard_core"),
        .shared_rust_core = {true, TEXT("exact_pkg_clipboard")},
    };
    struct grant_spec read = capability(TEXT("clipboard.read")), write = capability(TEXT("clipboard.write"));
    if (slice_set_has(calls, READ_TEXT)) {
        PUSH(&core.grants, read);
        struct operation_decl op = {
            .name = READ_TEXT,
            .slice = CLIPBOARD_CORE,
            .affinity = EXECUTION_AFFINITY_POOL,
            .result = apk_named(text.name),
            .errors = TEXTS(TEXT("PermissionDenied"), TEXT("PERMISSION_DENIED")),
            .contention = CONTENTION_POLICY_QUEUE,
            .requires_user_activation = true,
            .requires_foreground = true,
        };
        PUSH(&op.grants, read);
        PUSH(&schema->operations, op);
    }
    if (slice_set_has(calls, WRITE_TEXT) || slice_set_has(calls, WRITE_HTML))
        PUSH(&core.grants, write);
    EACH (name, TEXTS(WRITE_TEXT, WRITE_HTML)) {
        if (!slice_set_has(calls, *name))
            continue;
        bool html = slice_equal(*name, WRITE_HTML);
        struct operation_decl op = {
            .name = *name,
            .slice = CLIPBOARD_CORE,
            .affinity = EXECUTION_AFFINITY_POOL,
            .result = html ? string : (struct type_ref){.kind = TYPE_REF_UNIT},
            .errors = TEXTS(TEXT("PAYLOAD_TOO_LARGE"), CLIPBOARD_TOO_LARGE),
            .contention = CONTENTION_POLICY_QUEUE,
            .requires_foreground = true,
        };
        if (html)
            PUSH(&op.args, APK_FIELD("html", string, false, "HTML markup sanitized before writing."));
        PUSH(&op.args, APK_FIELD("text", string, html, "UTF-8 text."));
        PUSH(&op.args, ((struct field_decl){SENSITIVE, boolean, true, TEXT("Hide the clipboard preview.")}));
        struct type_ref number = {.kind = TYPE_REF_FLOAT};
        PUSH(&op.args, ((struct field_decl){EXPIRES_IN, number, true, TEXT("Milliseconds until expiry.")}));
        PUSH(&op.grants, write);
        PUSH(&op.resources, {CLIPBOARD_PACKAGE_ID, TEXT("pasteboard")});
        PUSH(&schema->operations, op);
    }
    PUSH(&schema->slices, core);
    PUSH(&schema->providers, apk_provider(TEXT("default"), TEXT("clipboard_android"), RECEIPT_CLASS_UNATTENDED));
}

bool apk_stage_personal_schema(const struct plan *plan, struct slice id, struct module_schema *schema,
                               struct slice *error) {
    struct slice package = local_provider_interface(id);
    bool copy = slice_equal(package, CLIPBOARD_PACKAGE_ID);
    if (!copy && !slice_equal(package, CONTACTS_PACKAGE_ID)) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    struct slice declaration = copy ? APK_SOURCE(clipboard_declaration) : APK_SOURCE(contacts_declaration);
    struct slice request = format("schema:core:{}", apk_declaration_digest(declaration));
    struct slice_set calls = {};
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        if (!local_links_call(package, TEXT("core"), name, TEXT("android"))) {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        if (!row->send || row->live || !slice_equal(plan_str(plan, row->request), request)) {
            *error = format("Recompile {} with the installed core schema", id);
            return false;
        }
        slice_set_add(&calls, name);
    }
    if (!calls.count) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    *schema = (struct module_schema){
        .package_id = package,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
    };
    if (copy)
        clipboard(schema, calls);
    else
        contacts(schema);
    return true;
}
