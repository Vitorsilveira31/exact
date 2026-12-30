// apple/tool/src/build/publication.rs and apple/stamp/src/plist.rs
#include "plist.h"
#include "apple-icons.h"
#include "queries.h"
#include "../stdlib/stdlib.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../driver/driver.h"
#include "../plan-analysis/plan-analysis.h"

static struct slice text(struct json object, const char *key, struct slice fallback) {
    struct json value = json_member(&object, slice_of(key));
    return value.kind == JSON_STRING ? value.string : fallback;
}

static bool flag(struct json object, const char *key, bool fallback) {
    struct json value = json_member(&object, slice_of(key));
    return value.kind == JSON_BOOL ? value.boolean : fallback;
}

static struct json_list plist_rows(struct json object, const char *key) {
    struct json value = json_member(&object, slice_of(key));
    return value.kind == JSON_ARRAY ? value.array : (struct json_list){};
}

static struct slice_list words(struct json object, const char *key) {
    struct slice_list list = {};
    EACH (row, plist_rows(object, key))
        if (row->kind == JSON_STRING)
            PUSH(&list, row->string);
    return list;
}

static bool valid_labels(struct slice id, bool task) {
    bool label = false, separator = false;
    for (uint32_t i = 0; i < id.length; ++i) {
        char c = id.at[i];
        if (c == '.') {
            if (!label)
                return false;
            label = false;
            separator = true;
        } else if (is_ascii_alphanumeric(c) || c == '-' || (task && c == '_')) {
            label = true;
        } else {
            return false;
        }
    }
    return label && (task || separator);
}

static bool version(struct slice raw, struct slice key, struct slice *error) {
    struct slice_list parts = slice_split(raw, TEXT("."));
    bool valid = parts.count >= 1 && parts.count <= 3;
    EACH (part, parts) {
        valid &= part->length > 0;
        for (uint32_t i = 0; i < part->length; ++i)
            valid &= is_ascii_digit(part->at[i]);
    }
    if (!valid)
        *error = format("invalid {} {:?}; expected 1 to 3 dot-separated numeric components", key, raw);
    return valid;
}

static bool plain(struct slice value) {
    for (uint32_t i = 0; i < value.length;) {
        uint32_t c = next_code_point(value, &i);
        if ((c < 32 && c != '\t' && c != '\n' && c != '\r') || c == 0xfffe || c == 0xffff)
            return false;
    }
    return true;
}

static void escape(struct builder *xml, struct slice value) {
    for (uint32_t i = 0; i < value.length; ++i) {
        switch (value.at[i]) {
        case '&': put_text(xml, "&amp;"); break;
        case '<': put_text(xml, "&lt;"); break;
        case '>': put_text(xml, "&gt;"); break;
        case '"': put_text(xml, "&quot;"); break;
        case '\'': put_text(xml, "&apos;"); break;
        default: put_byte(xml, value.at[i]); break;
        }
    }
}

static void xml_key(struct builder *xml, struct slice key) {
    put_text(xml, "<key>");
    escape(xml, key);
    put_text(xml, "</key>");
}

static void xml_string(struct builder *xml, struct slice value) {
    put_text(xml, "<string>");
    escape(xml, value);
    put_text(xml, "</string>");
}

static void entry(struct builder *xml, const char *key, struct slice value) {
    xml_key(xml, slice_of(key));
    xml_string(xml, value);
}

static void line(struct builder *xml, const char *key, struct slice value) {
    entry(xml, key, value);
    put_byte(xml, '\n');
}

static void strings(struct builder *xml, const char *key, struct slice_list values) {
    if (!values.count)
        return;
    xml_key(xml, slice_of(key));
    put_text(xml, "<array>");
    EACH (word, values)
        xml_string(xml, *word);
    put_text(xml, "</array>\n");
}

static struct slice product_name(struct slice raw) {
    struct builder name = {};
    for (uint32_t i = 0; i < raw.length;) {
        uint32_t c = next_code_point(raw, &i);
        if (c != '/' && c != '\\' && c != ':' && c != '$' && !is_control(c))
            put_code_point(&name, c);
    }
    struct slice cleaned = slice_trim(built(&name));
    while (cleaned.length && cleaned.at[0] == '.')
        cleaned = slice_trim_start(slice_from(cleaned, 1));
    if (!cleaned.length)
        return TEXT("Hello");
    if (cleaned.length > 240) {
        uint32_t end = 240;
        while ((cleaned.at[end] & 0xc0) == 0x80)
            --end;
        cleaned = slice_trim_end(slice_to(cleaned, end));
    }
    struct slice folded = text_caseless(cleaned);
    struct slice_option ext = path_extension(folded);
    if ((ext.some && slice_in(ext.value, "app", "framework", "appex", "dylib", "bundle"))
        || slice_in(folded, "info.plist", "privacyinfo.xcprivacy", "pkginfo", "_codesignature",
                    "assets.car", "frameworks", "assets", "haptics", "hello.plan", "hello.sites",
                    "hello.selections", "origin.plan", "vectors.bin", "font-stacks.json", "default.metallib",
                    "launch.exls", "fixtures.json", "canvas-drawers.json", "exactmodules.json", "app.ibc",
                    "delivery.json", "delivery-assets.json", "embedded.mobileprovision", "plugins", "watch",
                    "webviews", "appclips", "sc_info"))
        return format("{} App", cleaned);
    return cleaned;
}

static struct slice product_module(struct slice product) {
    product = unicode_normalize(product, UNICODE_FORM_NFC, SIZE_MAX).value;
    struct builder name = {};
    bool present = false;
    for (uint32_t i = 0; i < product.length;) {
        bool lead = i == 0;
        uint32_t c = next_code_point(product, &i);
        enum grapheme_break_class category = text_tables_grapheme_break_class(c);
        bool mark = category == GRAPHEME_BREAK_CLASS_EXTEND || category == GRAPHEME_BREAK_CLASS_SPACING_MARK;
        bool identifier = lead ? is_alphabetic(c) && !mark
                               : is_alphanumeric(c) || mark;
        if (c == '_' || identifier) {
            put_code_point(&name, c);
            present |= c != '_';
        } else {
            put_byte(&name, '_');
        }
    }
    if (!present)
        return TEXT("ExactApp");
    struct slice module = built(&name);
    if (slice_in(module, "Any", "Self", "as", "associatedtype", "break", "case", "catch", "class",
                 "continue", "default", "defer", "deinit", "do", "else", "enum", "extension", "fallthrough",
                 "false", "fileprivate", "for", "func", "guard", "if", "import", "in", "init", "inout",
                 "internal", "is", "let", "nil", "open", "operator", "precedencegroup", "private", "protocol",
                 "public", "repeat", "rethrows", "return", "self", "static", "struct", "subscript", "super",
                 "switch", "throw", "throws", "true", "try", "typealias", "var", "where", "while",
                 "AVFAudio", "AVFoundation", "AVKit", "Accelerate", "Accessibility", "ActivityKit",
                 "AppIntents", "AppKit", "AudioToolbox", "AuthenticationServices", "BackgroundTasks",
                 "Builtin", "CoreFoundation", "CoreGraphics", "CoreHaptics", "CoreImage", "CoreMedia",
                 "CoreText", "CryptoKit", "Darwin", "Dispatch", "ExactAppModules", "ExactBackgroundAdapter",
                 "ExactClipboardAdapter", "ExactClipboardFFI", "ExactMedia", "ExactModules", "ExactRegistration",
                 "ExactTransport", "ExactVectors", "Foundation", "GameController", "ImageIO", "LinkPresentation",
                 "MapKit", "MediaPlayer", "MediaToolbox", "Metal", "MetalKit", "ObjectiveC", "QuartzCore",
                 "SQLite3", "SafariServices", "Security", "Swift", "SwiftUI", "UIKit", "UniformTypeIdentifiers",
                 "WatchConnectivity", "WatchKit", "WebKit", "WidgetKit", "XCTest", "_Concurrency",
                 "_StringProcessing", "_SwiftConcurrencyShims", "os"))
        return format("{}App", module);
    return module;
}

static struct slice app_scheme(struct slice id) {
    struct slice tail;
    if (slice_strip_prefix(id, TEXT("org.exact.skeleton."), &tail)
        || slice_strip_prefix(id, TEXT("org.exact3."), &tail)
        || slice_strip_prefix(id, TEXT("org.exact."), &tail))
        id = tail;
    struct builder scheme = {};
    put_text(&scheme, "exact3");
    bool dash = true;
    for (uint32_t i = 0; i < id.length; ++i) {
        if (!is_ascii_alphanumeric(id.at[i])) {
            dash = true;
            continue;
        }
        if (dash)
            put_byte(&scheme, '-');
        put_byte(&scheme, ascii_lower(id.at[i]));
        dash = false;
    }
    return built(&scheme).length == 6 ? TEXT("exact3-app") : built(&scheme);
}

static void url_types(struct builder *xml, struct slice id, struct json ios) {
    struct slice_list schemes = {};
    PUSH(&schemes, app_scheme(id));
    PUSH(&schemes, TEXT("exact3"));
    EACH (scheme, words(ios, "urlSchemes")) {
        bool seen = false;
        EACH (registered, schemes)
            seen |= slice_equal_ignore_case(*scheme, *registered);
        if (!seen)
            PUSH(&schemes, *scheme);
    }
    put_text(xml, "<key>CFBundleURLTypes</key><array><dict><key>CFBundleURLSchemes</key><array>");
    EACH (scheme, schemes)
        xml_string(xml, *scheme);
    put_text(xml, "</array></dict></array>\n");
}

static bool open_window(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_is(name, "openWindow");
}

static bool multiple_scenes(const struct plan *plan) {
    if (!plan->router.some)
        return false;
    if (plan->route_windows.count || queries_any_command(plan, open_window, nullptr))
        return true;
    EACH (node, plan->nodes) {
        if (!node->parent.some && !node->arm.some && !node->surface.some && node->order == 0) {
            if (sites_handles(plan, node, EVENT_KIND_NAVIGATE))
                return false;
            break;
        }
    }
    // Only a literal can rule out an internal link or a target that opens a window.
    EACH (node, plan->nodes) {
        bool internal = false, target = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_HREF)) {
                struct slice_option href = native_tables_literal_string(plan, binding->expr);
                internal = !href.some || (slice_starts(href.value, TEXT("/")) && !slice_starts(href.value, TEXT("//")));
            } else if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TARGET)) {
                struct slice_option name = native_tables_literal_string(plan, binding->expr);
                target = !name.some || native_tables_new_window_target(name.value);
            }
        }
        if (internal && target)
            return true;
    }
    return false;
}

static void scene_manifest(struct builder *xml, const struct plan *plan, struct slice module) {
    put_text(xml, "<key>UIApplicationSceneManifest</key><dict><key>UIApplicationSupportsMultipleScenes</key>");
    put_text(xml, multiple_scenes(plan) ? "<true/>\n" : "<false/>\n");
    put_text(xml, "<key>UISceneConfigurations</key><dict><key>UIWindowSceneSessionRoleApplication</key><array><dict>\n"
                  "<key>UISceneConfigurationName</key><string>Exact</string><key>UISceneClassName</key>"
                  "<string>UIWindowScene</string>\n");
    entry(xml, "UISceneDelegateClassName", format("{}.SceneDelegate", module));
    put_text(xml, "</dict></array></dict></dict>\n");
}

static void orientations(struct builder *xml, struct slice word, bool ipad) {
    struct slice all[] = {TEXT("UIInterfaceOrientationPortrait"), TEXT("UIInterfaceOrientationPortraitUpsideDown"),
                          TEXT("UIInterfaceOrientationLandscapeLeft"), TEXT("UIInterfaceOrientationLandscapeRight")};
    struct slice_list phone;
    if (slice_is(word, "any"))
        phone = (struct slice_list){all, 4, 4};
    else if (slice_in(word, "natural", "portrait-primary"))
        phone = (struct slice_list){all, 1, 1};
    else if (slice_is(word, "portrait-secondary"))
        phone = (struct slice_list){all + 1, 1, 1};
    else if (slice_is(word, "portrait"))
        phone = (struct slice_list){all, 2, 2};
    else if (slice_is(word, "landscape"))
        phone = (struct slice_list){all + 2, 2, 2};
    else if (slice_is(word, "landscape-primary"))
        phone = (struct slice_list){all + 3, 1, 1};
    else if (slice_is(word, "landscape-secondary"))
        phone = (struct slice_list){all + 2, 1, 1};
    else
        return;
    strings(xml, "UISupportedInterfaceOrientations", phone);
    if (ipad && phone.count < 4)
        strings(xml, "UISupportedInterfaceOrientations~ipad", (struct slice_list){all, 4, 4});
}

static bool device_family(struct builder *xml, struct json ios, bool launch, bool *ipad, struct slice *error) {
    struct json_list family = plist_rows(ios, "deviceFamily");
    put_text(xml, "<key>UIDeviceFamily</key><array>");
    if (!family.count) {
        put_text(xml, "<integer>1</integer><integer>2</integer>");
        *ipad = true;
    }
    EACH (device, family) {
        if (device->kind == JSON_STRING && slice_is(device->string, "iphone")) {
            put_text(xml, "<integer>1</integer>");
        } else if (device->kind == JSON_STRING && slice_is(device->string, "ipad")) {
            put_text(xml, "<integer>2</integer>");
            *ipad = true;
        } else {
            *error = TEXT("Use iphone or ipad in host.ios.deviceFamily.");
            return false;
        }
    }
    put_text(xml, "</array>\n<key>UILaunchScreen</key>");
    if (launch)
        put_text(xml, "<dict><key>UIColorName</key><string>LaunchBackground</string></dict>");
    else
        put_text(xml, "<dict/>");
    if (flag(ios, "statusBarHidden", false))
        put_text(xml, "<key>UIStatusBarHidden</key><true/><key>UIViewControllerBasedStatusBarAppearance</key><false/>");
    put_byte(xml, '\n');
    return true;
}

static void icon_names(struct builder *xml, const struct apple_catalog *catalog, bool ipad) {
    if (!catalog->count)
        return;
    struct builder icons = {};
    put_text(&icons, "<dict><key>CFBundlePrimaryIcon</key><dict>");
    entry(&icons, "CFBundleIconName", catalog->at[0].name);
    put_text(&icons, "</dict>");
    if (catalog->count > 1) {
        put_text(&icons, "<key>CFBundleAlternateIcons</key><dict>");
        for (uint32_t i = 1; i < catalog->count; ++i) {
            xml_key(&icons, catalog->at[i].name);
            put_text(&icons, "<dict>");
            entry(&icons, "CFBundleIconName", catalog->at[i].name);
            put_text(&icons, "</dict>");
        }
        put_text(&icons, "</dict>");
    }
    put_format(xml, "<key>CFBundleIcons</key>{}</dict>\n", built(&icons));
    if (ipad && catalog->count > 1)
        put_format(xml, "<key>CFBundleIcons~ipad</key>{}</dict>\n", built(&icons));
}

static void alternative_names(struct builder *xml, struct json ios) {
    bool first = true;
    EACH (row, plist_rows(ios, "alternativeNames")) {
        struct json name = json_member(row, TEXT("name"));
        struct json hint = json_member(row, TEXT("pronunciationHint"));
        if (name.kind != JSON_STRING)
            continue;
        if (first)
            put_text(xml, "<key>INAlternativeAppNames</key><array>");
        first = false;
        put_text(xml, "<dict>");
        entry(xml, "INAlternativeAppName", name.string);
        if (hint.kind == JSON_STRING)
            entry(xml, "INAlternativeAppNamePronunciationHint", hint.string);
        put_text(xml, "</dict>");
    }
    if (!first)
        put_text(xml, "</array>\n");
}

static void font_path(struct slice_set *fonts, struct slice root, struct slice source) {
    struct slice lower = slice_ascii_lower(source);
    if ((!slice_ends(lower, TEXT(".ttf")) && !slice_ends(lower, TEXT(".otf")))
        || !plan_is_portable_asset_path(source))
        return;
    struct slice path;
    if (apple_asset_path(root, source, &path) && path_is_file(path))
        slice_set_add(fonts, source);
}

struct slice_list apple_font_paths(const struct plan *plan, struct slice app) {
    struct slice root;
    if (!path_canonical(app, &root, nullptr))
        return (struct slice_list){};
    struct slice_set fonts = {};
    EACH (face, plan->faces)
        font_path(&fonts, root, slice_trim(plan_str(plan, face->source)));
    struct slice_list pending = {};
    PUSH(&pending, TEXT("assets/fonts"));
    while (pending.count) {
        struct slice relative = pending.at[--pending.count];
        struct slice path;
        struct directory_entry_list entries;
        if (!apple_asset_path(root, relative, &path) || !directory_entries(path, &entries, nullptr))
            continue;
        EACH (item, entries) {
            if (!text_is_utf8(item->name))
                continue;
            struct slice source = path_join(relative, item->name);
            if (item->kind == FILE_DIRECTORY)
                PUSH(&pending, source);
            else if (item->kind == FILE_REGULAR && !slice_starts(item->name, TEXT(".")))
                font_path(&fonts, root, source);
        }
    }
    return (struct slice_list){fonts.at, fonts.count, fonts.room};
}

static bool languages(struct builder *xml, struct slice app, const struct manifest *manifest,
                      struct json info, struct slice *error) {
    struct slice_list tags = {};
    if (json_get(&info, TEXT("CFBundleLocalizations"))) {
        tags = words(info, "CFBundleLocalizations");
    } else {
        struct strings_strings *tables = nullptr;
        struct compile_error_list errors = {};
        if (!strings_load_with_manifest(app, manifest, &tables, &errors)) {
            struct slice_list reasons = {};
            EACH (reason, errors)
                PUSH(&reasons, reason->message);
            *error = slice_join(reasons, TEXT("\n"));
            return false;
        }
        if (tables) {
            PUSH(&tags, tables->base);
            EACH (table, tables->tables)
                if (!slice_equal(table->key, tables->base))
                    PUSH(&tags, table->key);
        } else {
            struct json lang = json_member(&manifest->json, TEXT("lang"));
            if (lang.kind == JSON_STRING)
                PUSH(&tags, lang.string);
        }
    }
    if (tags.count) {
        line(xml, "CFBundleDevelopmentRegion", tags.at[0]);
        strings(xml, "CFBundleLocalizations", tags);
    }
    return true;
}

static bool plist_value(struct builder *xml, struct json value) {
    switch (value.kind) {
    case JSON_NULL:
        return false;
    case JSON_STRING:
        xml_string(xml, value.string);
        break;
    case JSON_BOOL:
        put_text(xml, value.boolean ? "<true/>" : "<false/>");
        break;
    case JSON_UNSIGNED:
    case JSON_SIGNED:
    case JSON_DOUBLE:
        put_text(xml, value.kind == JSON_DOUBLE ? "<real>" : "<integer>");
        json_put(xml, value);
        put_text(xml, value.kind == JSON_DOUBLE ? "</real>" : "</integer>");
        break;
    case JSON_ARRAY:
        put_text(xml, "<array>");
        EACH (item, value.array)
            TRY(plist_value(xml, *item));
        put_text(xml, "</array>");
        break;
    case JSON_OBJECT:
        put_text(xml, "<dict>");
        EACH (item, value.object) {
            xml_key(xml, item->key);
            TRY(plist_value(xml, item->value));
        }
        put_text(xml, "</dict>");
        break;
    }
    return true;
}

// A platform or device variant must have the same owner as its unqualified key.
static struct slice plist_root(struct slice key) {
    slice_split_once(key, TEXT("~"), &key, nullptr);
    struct slice root;
    if (slice_strip_suffix(key, TEXT("-iphoneos"), &root) || slice_strip_suffix(key, TEXT("-macos"), &root)
        || slice_strip_suffix(key, TEXT("-macosx"), &root))
        return root;
    return key;
}

static bool host_key(struct slice key) {
    if (slice_in(key, "BGTaskSchedulerPermittedIdentifiers", "CADisableMinimumFrameDurationOnPhone",
                 "CFBundleDevelopmentRegion", "CFBundleDisplayName", "CFBundleExecutable", "CFBundleIdentifier",
                 "CFBundleInfoDictionaryVersion", "CFBundleName", "CFBundlePackageType", "CFBundleShortVersionString",
                 "CFBundleSupportedPlatforms", "CFBundleURLTypes", "CFBundleVersion", "INAlternativeAppNames",
                 "LSApplicationCategoryType", "LSApplicationQueriesSchemes", "LSRequiresIPhoneOS", "LSSupportsGameMode",
                 "MinimumOSVersion", "NSAppClip", "NSAppTransportSecurity", "NSExtension", "UIAppFonts",
                 "UIApplicationSceneManifest", "UIBackgroundModes", "UIDeviceFamily", "UILaunchScreen",
                 "UIStatusBarHidden", "UISupportedInterfaceOrientations", "UIUserInterfaceStyle",
                 "UIViewControllerBasedStatusBarAppearance", "NSLocalNetworkUsageDescription",
                 "NSRemindersFullAccessUsageDescription")
        || slice_starts(key, TEXT("CFBundleIcon")) || slice_starts(key, TEXT("DTPlatform"))
        || slice_starts(key, TEXT("DTSDK")) || slice_starts(key, TEXT("DTXcode"))
        || slice_starts(key, TEXT("Exact")) || slice_starts(key, TEXT("NSLocationAlways")))
        return true;
    EACH (row, DEVICE_DEVICES)
        if (slice_list_has(row->ios, key) || slice_list_has(row->ios_optional, key)
            || (!slice_starts(row->name, TEXT("geolocation")) && slice_list_has(row->ios_flags, key)))
            return true;
    return false;
}

static bool documents(struct json json, struct slice id, struct json containers, struct slice *error) {
    if (containers.kind != JSON_OBJECT) {
        *error = TEXT("host.ios.infoPlist.NSUbiquitousContainers: use an object whose keys are iCloud container names");
        return false;
    }
    struct slice granted = {};
    EACH (grant, words(json, "grants")) {
        struct slice_list line = slice_split_whitespace(*grant);
        if (!line.count || !slice_equal(line.at[0], ICLOUD_DOCUMENTS))
            continue;
        if (granted.length || line.count > 2
            || (line.count == 2 && (!slice_starts(line.at[1], TEXT("iCloud.")) || !valid_labels(line.at[1], false)))) {
            *error = TEXT("Use a single device.icloud-documents grant and one iCloud container.");
            return false;
        }
        granted = line.count == 2 ? line.at[1] : format("iCloud.{}", id);
    }
    EACH (container, containers.object) {
        if (!granted.length || !slice_equal(container->key, granted)) {
            *error = format("host.ios.infoPlist.NSUbiquitousContainers names {}, which the app does not have.",
                            container->key);
            return false;
        }
    }
    return true;
}

static bool literal_keys(struct builder *xml, struct json json, struct slice id, struct json info, struct slice *error) {
    if (info.kind == JSON_NULL)
        return true;
    if (info.kind != JSON_OBJECT) {
        *error = TEXT("host.ios.infoPlist must be an object of Info.plist keys");
        return false;
    }
    EACH (item, info.object) {
        struct slice key = plist_root(item->key);
        if (host_key(key)) {
            *error = format("Remove {} from host.ios.infoPlist. Exact writes it.", item->key);
            return false;
        }
        if (slice_is(key, "NSUbiquitousContainers"))
            TRY(documents(json, id, item->value, error));
        if (slice_is(key, "CFBundleLocalizations")) {
            bool valid = item->value.kind == JSON_ARRAY && item->value.array.count;
            if (valid)
                EACH (tag, item->value.array)
                    valid &= tag->kind == JSON_STRING && strings_is_language_tag(tag->string);
            if (!valid) {
                *error = format("host.ios.infoPlist.{}: list BCP 47 language tags, the fallback first", item->key);
                return false;
            }
            if (slice_equal(item->key, key))
                continue;
        }
        xml_key(xml, item->key);
        if (!item->key.length || !plist_value(xml, item->value)) {
            *error = format("host.ios.infoPlist.{}: use a string, boolean, number, array or object, without null",
                            item->key);
            return false;
        }
        put_byte(xml, '\n');
    }
    return true;
}

bool ios_info_keys(struct json manifest, struct json *keys, struct slice *error) {
    struct json host = json_member(&manifest, TEXT("host"));
    struct json ios = json_member(&host, TEXT("ios"));
    struct json app = json_member(&manifest, TEXT("app"));
    struct slice id = text(ios, "bundleId", text(app, "id", text(manifest, "id", TEXT(""))));
    *keys = json_member(&ios, TEXT("infoPlist"));
    if (keys->kind == JSON_NULL)
        *keys = json_object();
    struct builder xml = {};
    return literal_keys(&xml, manifest, id, *keys, error);
}

static bool valid_handler(struct slice name) {
    for (uint32_t i = 0; i < name.length; ++i) {
        char c = name.at[i];
        if (!is_ascii_letter(c) && c != '$' && c != '_' && !(i && is_ascii_digit(c)))
            return false;
    }
    return name.length > 0;
}

static bool constraints_valid(struct json task) {
    EACH (field, task.object)
        if (!slice_in(field->key, "id", "kind", "handler", "constraints"))
            return false;
    struct json *constraints = json_get(&task, TEXT("constraints"));
    if (!constraints)
        return true;
    if (constraints->kind != JSON_OBJECT)
        return false;
    EACH (field, constraints->object) {
        if (slice_is(field->key, "network")) {
            if (field->value.kind != JSON_STRING || !slice_in(field->value.string, "connected", "any", "unmetered"))
                return false;
        } else if (slice_in(field->key, "ios", "android")) {
            if (field->value.kind != JSON_OBJECT)
                return false;
            const char *key = slice_is(field->key, "ios") ? "requiresExternalPower" : "charging";
            EACH (option, field->value.object)
                if (!slice_is(option->key, key) || option->value.kind != JSON_BOOL)
                    return false;
        } else {
            return false;
        }
    }
    return true;
}

static bool background_modes(struct builder *xml, struct slice bundle, struct json json,
                             struct json ios, struct slice *error) {
    struct slice_set modes = {}, slots = {}, ids = {};
    EACH (mode, plist_rows(ios, "backgroundModes")) {
        if (mode->kind != JSON_STRING || !slice_is(mode->string, "audio")) {
            *error = TEXT("Only audio can be set in host.ios.backgroundModes. Declare scheduled work in background_tasks.");
            return false;
        }
        slice_set_add(&modes, mode->string);
    }
    struct json *tasks = json_get(&json, TEXT("background_tasks"));
    if (tasks && tasks->kind != JSON_ARRAY) {
        *error = TEXT("background_tasks must be an array of task declarations");
        return false;
    }
    EACH (task, plist_rows(json, "background_tasks")) {
        struct slice id = text(*task, "id", TEXT(""));
        struct slice kind = text(*task, "kind", TEXT(""));
        struct slice handler = text(*task, "handler", TEXT(""));
        if (task->kind != JSON_OBJECT || !constraints_valid(*task) || id.length > 128 || !valid_labels(id, true)
            || !valid_handler(handler) || !slice_in(kind, "refresh", "processing", "module")) {
            *error = format("invalid background task {:?}", id);
            return false;
        }
        if (!slice_set_add(&ids, id)) {
            *error = format("duplicate background task id {:?}", id);
            return false;
        }
        if (slice_is(kind, "module")) {
            if (json_get(task, TEXT("constraints"))) {
                *error = format("remove constraints from module task {:?}", id);
                return false;
            }
            continue;
        }
        bool processing = slice_is(kind, "processing");
        struct json constraints = json_member(task, TEXT("constraints"));
        bool network = !slice_is(text(constraints, "network", TEXT("connected")), "any");
        bool power = flag(json_member(&constraints, TEXT("ios")), "requiresExternalPower", false);
        if (power && !processing) {
            *error = format("background task {:?} sets requiresExternalPower on a refresh task", id);
            return false;
        }
        struct slice suffix = TEXT("refresh");
        if (processing) {
            if (network)
                suffix = power ? TEXT("processing.network-power") : TEXT("processing.network");
            else
                suffix = power ? TEXT("processing.power") : TEXT("processing");
        }
        slice_set_add(&modes, processing ? TEXT("processing") : TEXT("fetch"));
        slice_set_add(&slots, format("{}.{}", bundle, suffix));
    }
    strings(xml, "UIBackgroundModes", (struct slice_list){modes.at, modes.count, modes.room});
    strings(xml, "BGTaskSchedulerPermittedIdentifiers", (struct slice_list){slots.at, slots.count, slots.room});
    return true;
}

static bool permissions(struct builder *xml, struct json json, struct json ios, struct slice *error) {
    struct json apple = json_member(&json, TEXT("apple"));
    struct json descriptions = json_member(&apple, TEXT("permissions"));
    if (json_get(&descriptions, TEXT("NSLocationAlwaysUsageDescription"))
        || json_get(&descriptions, TEXT("NSLocationAlwaysAndWhenInUseUsageDescription"))) {
        *error = TEXT("Use NSLocationWhenInUseUsageDescription for geolocation in apple.permissions.");
        return false;
    }
    struct json ats = json_member(&ios, TEXT("appTransportSecurity"));
    struct json local = json_member(&ios, TEXT("localNetworking"));
    bool networking = flag(ats, "allowsLocalNetworking", local.kind == JSON_STRING);
    bool arbitrary = flag(ats, "allowsArbitraryLoads", false);
    if (networking || arbitrary) {
        put_text(xml, "<key>NSAppTransportSecurity</key><dict>");
        xml_key(xml, arbitrary ? TEXT("NSAllowsArbitraryLoads") : TEXT("NSAllowsLocalNetworking"));
        put_text(xml, "<true/></dict>");
    }
    if (local.kind == JSON_STRING && !json_get(&descriptions, TEXT("NSLocalNetworkUsageDescription")))
        entry(xml, "NSLocalNetworkUsageDescription", local.string);
    if (descriptions.kind == JSON_OBJECT) {
        EACH (description, descriptions.object) {
            if (!slice_ends(description->key, TEXT("UsageDescription")) || description->value.kind != JSON_STRING
                || !slice_trim(description->value.string).length) {
                *error = format("invalid apple.permissions.{}", description->key);
                return false;
            }
            xml_key(xml, description->key);
            xml_string(xml, description->value.string);
        }
    }
    return true;
}

static bool high_refresh(const struct plan *plan, struct json json) {
    EACH (timer, plan->timers)
        if (timer->frame)
            return true;
    struct json worlds = json_member(&json, TEXT("worlds"));
    struct json surfaces = json_member(&json, TEXT("surfaces"));
    return (worlds.kind == JSON_OBJECT && worlds.object.count)
        || (surfaces.kind == JSON_OBJECT && surfaces.object.count);
}

bool apple_plist(const struct plan *plan, struct slice app, struct slice output, struct slice *error) {
    struct manifest manifest;
    TRY(manifest_read(app, &manifest, error));
    struct json json = manifest.json;
    struct json identity = json_member(&json, TEXT("app"));
    struct json host = json_member(&json, TEXT("host"));
    struct json ios = json_member(&host, TEXT("ios"));
    struct json info = json_member(&ios, TEXT("infoPlist"));
    struct slice id = text(ios, "bundleId", text(identity, "id", TEXT("")));
    bool declared = id.length || json_get(&ios, TEXT("bundleId")) || json_get(&identity, TEXT("id"));
    if (!declared) {
        struct slice engine = select_tier2(plan) ? TEXT("tier2") : TEXT("core");
        id = format("org.exact.skeleton.{}-{}.release", path_file_name(app).value, engine);
    }
    if (!valid_labels(id, false)) {
        *error = format("invalid CFBundleIdentifier {:?}; use reverse-DNS labels of ASCII letters, digits and hyphens", id);
        return false;
    }
    bool named = slice_trim(manifest.name).length != 0;
    struct slice product = named ? product_name(manifest.name) : TEXT("Hello");
    struct slice module = named ? product_module(product) : TEXT("ExactHello");
    struct slice display = text(json, "short_name", TEXT(""));
    if (!slice_trim(display).length)
        display = text(json, "name", TEXT(""));
    if (!slice_trim(display).length)
        display = manifest.name;
    struct slice release = declared ? text(identity, "version", TEXT("1.0.0")) : TEXT("1.0");
    struct slice build = text(ios, "buildNumber", text(identity, "buildNumber", TEXT("1")));
    struct slice minimum = text(ios, "minimumOS", TEXT("16.0"));
    if (json_get(&ios, TEXT("minimumOS")) && json_member(&ios, TEXT("minimumOS")).kind != JSON_STRING) {
        *error = TEXT("host.ios.minimumOS must be a string");
        return false;
    }
    TRY(version(release, TEXT("CFBundleShortVersionString"), error));
    TRY(version(build, TEXT("CFBundleVersion"), error));
    TRY(version(minimum, TEXT("MinimumOSVersion"), error));
    uint32_t major;
    if (!slice_u32(slice_split(minimum, TEXT(".")).at[0], &major) || major < 16) {
        *error = format("host.ios.minimumOS {:?} < host minimum 16.0", minimum);
        return false;
    }
    struct builder xml = {};
    put_text(&xml, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                   "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                   "<plist version=\"1.0\"><dict>\n");
    line(&xml, "CFBundleIdentifier", id);
    line(&xml, "CFBundleExecutable", product);
    entry(&xml, "CFBundleName", product);
    if (named && !slice_equal(display, product))
        entry(&xml, "CFBundleDisplayName", display);
    line(&xml, "CFBundlePackageType", TEXT("APPL"));
    entry(&xml, "CFBundleVersion", build);
    line(&xml, "CFBundleShortVersionString", release);
    alternative_names(&xml, ios);
    entry(&xml, "MinimumOSVersion", minimum);
    bool ipad = false;
    struct apple_catalog catalog;
    TRY(apple_catalog_read(app, json, &catalog, error));
    TRY(device_family(&xml, ios, catalog.launch.kind != JSON_NULL, &ipad, error));
    struct u32_x2_option accent = style_fixed_role_pair(plan, TEXT("AccentColor"));
    if (accent.some)
        put_format(&xml, "<key>ExactAccentColor</key><array><integer>{}</integer><integer>{}</integer></array>\n",
                   accent.value.at[0], accent.value.at[1]);
    url_types(&xml, id, ios);
    struct slice start = text(json, "start_url", TEXT("/"));
    if (start.length && !slice_is(start, "/"))
        entry(&xml, "ExactStartLocation", start);
    scene_manifest(&xml, plan, module);
    orientations(&xml, text(json, "orientation", TEXT("")), ipad);
    struct slice style = text(json, "userInterfaceStyle", TEXT(""));
    if (slice_is(style, "light"))
        line(&xml, "UIUserInterfaceStyle", TEXT("Light"));
    if (slice_is(style, "dark"))
        line(&xml, "UIUserInterfaceStyle", TEXT("Dark"));
    strings(&xml, "LSApplicationQueriesSchemes", words(json_member(&json, TEXT("open_url")), "schemes"));
    strings(&xml, "UIAppFonts", apple_font_paths(plan, app));
    TRY(background_modes(&xml, id, json, ios, error));
    icon_names(&xml, &catalog, ipad);
    TRY(permissions(&xml, json, ios, error));
    if (high_refresh(plan, json))
        put_text(&xml, "<key>CADisableMinimumFrameDurationOnPhone</key><true/>");
    TRY(languages(&xml, app, &manifest, info, error));
    TRY(literal_keys(&xml, json, id, info, error));
    put_text(&xml, "</dict></plist>\n");
    if (!plain(built(&xml))) {
        *error = TEXT("A field in app.json contains a character that XML 1.0 forbids.");
        return false;
    }
    struct file_error io;
    if (!file_write_text(output, built(&xml), &io)) {
        *error = format("{}: {}", output, io.text);
        return false;
    }
    return true;
}
