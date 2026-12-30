// modules/packages/clipboard/src/lib.rs
#include "clipboard.h"

static struct field_decl_x2 clipboard_write_options(void);
static struct bundle_contribution_list clipboard_apple_sources(struct slice call);
static struct slice_decl clipboard_slice(struct slice name, struct slice link_unit, struct slice doc);
static struct field_decl clipboard_kind(struct slice name, struct slice doc);
static struct field_decl clipboard_string_field(struct slice name, bool optional, struct slice doc);
static struct modules_shape_decl_list clipboard_shapes(void);
static struct slice_decl_list clipboard_slices(void);
static struct target_support clipboard_target_support(enum modules_target target);
static struct provider_decl_list clipboard_providers(void);
static struct grant_spec_list clipboard_capability(struct slice name);
static struct resource_key_list clipboard_pasteboard(void);
static struct operation_decl clipboard_read_text(void);
static struct operation_decl clipboard_has_web_url(void);
static struct operation_decl clipboard_write_text(void);
static struct operation_decl clipboard_write_html(void);
static struct operation_decl clipboard_write_url(void);
static struct operation_decl clipboard_write_png(void);
static struct operation_decl_list clipboard_operations(void);
static struct stream_decl_list clipboard_streams(void);

// lib.rs:115-133
// The options that both writes take.
static struct field_decl_x2 clipboard_write_options(void) {
    return (struct field_decl_x2){{
        {
            .name = IDENTITY_SENSITIVE,
            .ty = {.kind = TYPE_REF_BOOL},
            .optional = true,
            .doc = TEXT("Keep the content out of the preview that Android shows after a copy."),
        },
        {
            .name = IDENTITY_EXPIRES_IN,
            .ty = {.kind = TYPE_REF_FLOAT},
            .optional = true,
            .doc = TEXT("Milliseconds until the system removes the content."),
        },
    }};
}

// lib.rs:136-143
static struct bundle_contribution clipboard_adapter_sources(enum modules_target target, struct slice call) {
    return (struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_ADAPTER_SOURCES,
        .adapter_sources = {target, LIST_OF(struct slice_list, TEXT("swift/Module.swift"), call)},
    };
}

// lib.rs:136-143
// `Module.swift` holds the class that each call extends.
static struct bundle_contribution_list clipboard_apple_sources(struct slice call) {
    return LIST_OF(struct bundle_contribution_list, clipboard_adapter_sources(MODULES_TARGET_IOS, call),
                   clipboard_adapter_sources(MODULES_TARGET_MACOS, call));
}

// lib.rs:146-155
static struct slice_decl clipboard_slice(struct slice name, struct slice link_unit, struct slice doc) {
    return (struct slice_decl){.name = name, .link_unit = link_unit, .doc = doc};
}

// lib.rs:156-161
static struct field_decl clipboard_kind(struct slice name, struct slice doc) {
    return (struct field_decl){.name = name, .ty = {.kind = TYPE_REF_BOOL}, .doc = doc};
}

// lib.rs:307-318 (the string fields of the operations)
static struct field_decl clipboard_string_field(struct slice name, bool optional, struct slice doc) {
    return (struct field_decl){
        .name = name, .ty = {.kind = TYPE_REF_STRING}, .optional = optional, .doc = doc};
}

// lib.rs:169-190
static struct modules_shape_decl_list clipboard_shapes(void) {
    return LIST_OF(
        struct modules_shape_decl_list,
        {
            .name = TEXT("ClipboardText"),
            .fields =
                LIST_OF(struct field_decl_list,
                        {
                            .name = TEXT("text"),
                            .ty = {.kind = TYPE_REF_OPTION,
                                   .option = {.inner = BOX((struct type_ref){.kind = TYPE_REF_STRING})}},
                            .doc = TEXT("Plain text read from the clipboard, or none when empty."),
                        }),
            .doc = TEXT("Result record for reading plain text from the clipboard."),
        },
        {
            .name = TEXT("ClipboardKinds"),
            .fields = LIST_OF(struct field_decl_list, clipboard_kind(TEXT("text"), TEXT("Plain text.")),
                              clipboard_kind(TEXT("url"), TEXT("An address or a list of files.")),
                              clipboard_kind(TEXT("html"), TEXT("HTML.")),
                              clipboard_kind(TEXT("image"), TEXT("A picture."))),
            .doc = TEXT("The kinds of content on the clipboard."),
        });
}

// lib.rs:192-208
static struct slice_decl_list clipboard_slices(void) {
    struct slice_decl core = {
        .name = TEXT("core"),
        .link_unit = TEXT("exact_clipboard_core"),
        .shared_rust_core = {true, TEXT("exact_pkg_clipboard")},
        // The reader. The Apple hosts link the writer themselves.
        .contributions = clipboard_apple_sources(TEXT("swift/ReadText.swift")),
        .doc = TEXT("Text, sanitized HTML, and sanitized PNG/APNG clipboard read/write."),
    };
    struct slice_decl detect =
        clipboard_slice(IDENTITY_DETECT, TEXT("exact_clipboard_detect"),
                        TEXT("What the clipboard probably holds, without its contents."));
    detect.contributions = clipboard_apple_sources(TEXT("swift/WebURL.swift"));
    return LIST_OF(struct slice_decl_list, core,
                   clipboard_slice(IDENTITY_LINK, TEXT("exact_clipboard_link"), TEXT("Write an address.")),
                   clipboard_slice(IDENTITY_KINDS, TEXT("exact_clipboard_kinds"),
                                   TEXT("Follow the kinds of content on the clipboard.")),
                   detect);
}

// lib.rs:222-257
static struct target_support clipboard_target_support(enum modules_target target) {
    if (target == MODULES_TARGET_TVOS)
        return (struct target_support){
            .target = target,
            .refusal_reason = {true, TEXT("tvOS has no system pasteboard")},
            .receipt_class = RECEIPT_CLASS_UNATTENDED,
        };
    struct target_support out = {
        .target = target,
        .supported = true,
        .receipt_class = RECEIPT_CLASS_UNATTENDED,
    };
    struct slice refusal = {};
    struct slice_list served = {};
    switch (target) {
    case MODULES_TARGET_LINUX:
        served = LIST_OF(struct slice_list, IDENTITY_CORE, IDENTITY_LINK, IDENTITY_KINDS);
        refusal = TEXT("hasProbableWebURL works on iOS and macOS. On Linux, clipboardKinds tells what the "
                       "clipboard holds.");
        break;
    case MODULES_TARGET_WEB:
        served = LIST_OF(struct slice_list, IDENTITY_CORE, IDENTITY_LINK);
        refusal = TEXT("A page cannot see what the clipboard holds without asking to read it.");
        break;
    case MODULES_TARGET_IOS:
    case MODULES_TARGET_MACOS:
        served = LIST_OF(struct slice_list, IDENTITY_CORE, IDENTITY_DETECT);
        refusal = TEXT("writeUrl works on Linux and the web, and clipboardKinds on Linux.");
        break;
    default:
        served = LIST_OF(struct slice_list, IDENTITY_CORE);
        refusal =
            TEXT("writeUrl works on Linux and the web, clipboardKinds on Linux, and hasProbableWebURL on iOS "
                 "and macOS.");
        break;
    }
    out.refusal_reason = (struct slice_option){true, refusal};
    out.binding = (struct slice_option){true, format("clipboard_{}", modules_target_as_str(target))};
    PUSH(&out.predicates, {.field = SLICE_PREDICATE, .allowed_values = served});
    return out;
}

// lib.rs:209-261
static struct provider_decl_list clipboard_providers(void) {
    return LIST_OF(
        struct provider_decl_list,
        {
            .name = TEXT("default"),
            .default_for_targets = LIST_OF(struct modules_target_list, MODULES_TARGET_IOS,
                                           MODULES_TARGET_MACOS, MODULES_TARGET_ANDROID, MODULES_TARGET_WEB,
                                           MODULES_TARGET_LINUX, MODULES_TARGET_WINDOWS),
            .targets = LIST_OF(
                struct target_support_list, clipboard_target_support(MODULES_TARGET_IOS),
                clipboard_target_support(MODULES_TARGET_MACOS), clipboard_target_support(MODULES_TARGET_TVOS),
                clipboard_target_support(MODULES_TARGET_ANDROID),
                clipboard_target_support(MODULES_TARGET_WEB), clipboard_target_support(MODULES_TARGET_LINUX),
                clipboard_target_support(MODULES_TARGET_WINDOWS)),
        });
}

// lib.rs:264-287 (the capability grants of the operations)
static struct grant_spec_list clipboard_capability(struct slice name) {
    return LIST_OF(struct grant_spec_list,
                   (struct grant_spec){.kind = GRANT_SPEC_CAPABILITY, .capability = {name}});
}

// lib.rs:274
static struct resource_key_list clipboard_pasteboard(void) {
    return LIST_OF(struct resource_key_list, (struct resource_key){IDENTITY_PACKAGE_ID, TEXT("pasteboard")});
}

// lib.rs:263-287
static struct operation_decl clipboard_read_text(void) {
    return (struct operation_decl){
        .name = IDENTITY_READ_TEXT,
        .slice = IDENTITY_CORE,
        .affinity = EXECUTION_AFFINITY_POOL,
        .args = {},
        .result = {.kind = TYPE_REF_NAMED, .named = {TEXT("ClipboardText")}},
        // The Apple hosts answer with the first, the web with the second.
        .errors = LIST_OF(struct slice_list, TEXT("PermissionDenied"), TEXT("PERMISSION_DENIED")),
        .resources = clipboard_pasteboard(),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.read")),
        .requires_user_activation = true,
        .requires_foreground = true,
        .doc = TEXT("Read plain text from clipboard."),
    };
}

// lib.rs:288-309
static struct operation_decl clipboard_has_web_url(void) {
    return (struct operation_decl){
        .name = IDENTITY_HAS_WEB_URL,
        .slice = IDENTITY_DETECT,
        .affinity = EXECUTION_AFFINITY_POOL,
        .result = {.kind = TYPE_REF_BOOL},
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.read")),
        .requires_foreground = true,
        .doc = TEXT("Whether the clipboard probably holds a web address."),
    };
}

// lib.rs:310-339
static struct operation_decl clipboard_write_text(void) {
    struct field_decl_x2 options = clipboard_write_options();
    return (struct operation_decl){
        .name = IDENTITY_WRITE_TEXT,
        .slice = IDENTITY_CORE,
        .affinity = EXECUTION_AFFINITY_POOL,
        .args =
            LIST_OF(struct field_decl_list, clipboard_string_field(TEXT("text"), false, TEXT("UTF-8 text.")),
                    options.at[0], options.at[1]),
        .result = {.kind = TYPE_REF_UNIT},
        .errors = LIST_OF(struct slice_list, TEXT("PAYLOAD_TOO_LARGE"), IDENTITY_TOO_LARGE),
        .resources = clipboard_pasteboard(),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.write")),
        .requires_foreground = true,
        .doc = TEXT("Write plain text to clipboard."),
    };
}

// lib.rs:340-378
static struct operation_decl clipboard_write_html(void) {
    struct field_decl_x2 options = clipboard_write_options();
    return (struct operation_decl){
        .name = IDENTITY_WRITE_HTML,
        .slice = IDENTITY_CORE,
        .affinity = EXECUTION_AFFINITY_POOL,
        .args = LIST_OF(
            struct field_decl_list,
            clipboard_string_field(TEXT("html"), false, TEXT("HTML markup sanitized before writing.")),
            clipboard_string_field(TEXT("text"), true,
                                   TEXT("What a plain-text field gets. Without it, the text of the HTML.")),
            options.at[0], options.at[1]),
        .result = {.kind = TYPE_REF_STRING},
        .errors = LIST_OF(struct slice_list, TEXT("PAYLOAD_TOO_LARGE"), IDENTITY_TOO_LARGE),
        .resources = clipboard_pasteboard(),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.write")),
        .requires_foreground = true,
        .doc = TEXT("Sanitize and write HTML to clipboard."),
    };
}

// lib.rs:379-413
static struct operation_decl clipboard_write_url(void) {
    return (struct operation_decl){
        .name = IDENTITY_WRITE_URL,
        .slice = IDENTITY_LINK,
        .affinity = EXECUTION_AFFINITY_POOL,
        .args = LIST_OF(struct field_decl_list,
                        clipboard_string_field(TEXT("url"), false, TEXT("Absolute address.")),
                        clipboard_string_field(TEXT("title"), true,
                                               TEXT("Name that formatted text shows for the address."))),
        .result = {.kind = TYPE_REF_UNIT},
        .errors = LIST_OF(struct slice_list, TEXT("INVALID_URL"), TEXT("PAYLOAD_TOO_LARGE")),
        .resources = clipboard_pasteboard(),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.write")),
        .requires_foreground = true,
        .doc = TEXT("Write an address that other apps take as a link."),
    };
}

// lib.rs:414-446
static struct operation_decl clipboard_write_png(void) {
    return (struct operation_decl){
        .name = TEXT("writePng"),
        .slice = IDENTITY_CORE,
        .affinity = EXECUTION_AFFINITY_POOL,
        .args = LIST_OF(
            struct field_decl_list,
            {
                .name = TEXT("png"),
                .ty = {.kind = TYPE_REF_BYTES, .bytes = {.max_bytes = {true, (uint32_t)MAX_CLIPBOARD_BYTES}}},
                .doc = TEXT("PNG or APNG bytes sanitized before writing."),
            }),
        .result = {.kind = TYPE_REF_UNIT},
        .errors =
            LIST_OF(struct slice_list, TEXT("PAYLOAD_TOO_LARGE"), TEXT("INVALID_PNG"), TEXT("SPILL_FAILED")),
        .resources = clipboard_pasteboard(),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = clipboard_capability(TEXT("clipboard.write")),
        .requires_foreground = true,
        .doc = TEXT("Sanitize a PNG/APNG and write it to clipboard."),
    };
}

// lib.rs:262-447
static struct operation_decl_list clipboard_operations(void) {
    return LIST_OF(struct operation_decl_list, clipboard_read_text(), clipboard_has_web_url(),
                   clipboard_write_text(), clipboard_write_html(), clipboard_write_url(),
                   clipboard_write_png());
}

// lib.rs:449-459
static struct stream_decl_list clipboard_streams(void) {
    return LIST_OF(struct stream_decl_list,
                   {
                       .name = IDENTITY_CHANGES,
                       .slice = IDENTITY_KINDS,
                       .item = {.kind = TYPE_REF_NAMED, .named = {TEXT("ClipboardKinds")}},
                       .contract = {.kind = STREAM_CONTRACT_LATEST_VALUE, .latest_value = {16}},
                       .doc = TEXT("The kinds of content on the clipboard, never the content."),
                   });
}

// lib.rs:145-463
struct module_schema clipboard_schema(void) {
    return (struct module_schema){
        .package_id = IDENTITY_PACKAGE_ID,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
        .doc = TEXT("W3C Async Clipboard with shared Rust HTML and PNG/APNG sanitization."),
        .shapes = clipboard_shapes(),
        .slices = clipboard_slices(),
        .providers = clipboard_providers(),
        .operations = clipboard_operations(),
        .streams = clipboard_streams(),
    };
}
