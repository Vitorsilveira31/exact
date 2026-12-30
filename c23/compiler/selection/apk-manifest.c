// android/tool/src/{verify,hybrid_verify,activity}.rs and native_views/protocol.rs
#include "apk-manifest.h"
#include "apk-stage-activity.h"
#include "apk.h"
#include "../base/outside.h"

#define ANDROID "http://schemas.android.com/apk/res/android:"
#define LAUNCHER "exact.android.ExactActivity"
#define DOCUMENT "exact.android.ExactDocumentActivity"
#define PLAYBACK_SERVICE "exact.android.PlaybackService"
#define APPLICATION TEXT("      E: application ")
#define ACTIVITY TEXT("          E: activity ")
#define USES_PERMISSION TEXT("      E: uses-permission ")
#define NAME TEXT("name(0x01010003)")
#define EXPORTED TEXT("exported(0x01010010)")
#define ORIENTATION "screenOrientation(0x0101001e)"

// Keep the original bytes when copying subtrees and hashing the package line.
static struct slice take_line(struct slice *rest) {
    uint32_t i = slice_find(*rest, TEXT("\n"), 0);
    struct slice line = slice_to(*rest, i == NONE ? rest->length : i + 1);
    *rest = slice_from(*rest, line.length);
    return line;
}

static struct slice take_block(struct slice first, struct slice *rest, struct slice indent) {
    while (slice_starts(*rest, indent))
        first.length += take_line(rest).length;
    return first;
}

static struct slice_option quoted(struct slice value, struct slice quote) {
    struct slice text;
    if (slice_strip_prefix(value, quote, &value) && slice_split_once(value, quote, &text, nullptr))
        return (struct slice_option){true, text};
    return (struct slice_option){};
}

struct slice_option apk_quoted(struct slice value) {
    return quoted(value, TEXT("\""));
}

// Only contiguous platform attributes on the named element count. A missing
// element or a duplicate differs from a single element without the attribute.
struct slice_list_option apk_attribute(struct slice tree, struct slice element, struct slice name) {
    uint32_t depth = element.length - slice_trim_start(element).length + 2;
    struct slice prefix = format("{}A: ", slice_repeat(TEXT(" "), depth));
    struct slice key = format("{}" ANDROID "{}=", prefix, name);
    struct slice_list_option found = {};
    bool attributes = false;
    while (tree.length) {
        struct slice line = take_line(&tree), value;
        if (slice_strip_suffix(line, TEXT("\n"), &line))
            slice_strip_suffix(line, TEXT("\r"), &line);
        if (slice_starts(line, element)) {
            if (found.some)
                return (struct slice_list_option){};
            found.some = true;
            attributes = true;
        } else if (attributes) {
            attributes = slice_starts(line, prefix);
            if (slice_strip_prefix(line, key, &value))
                PUSH(&found.value, value);
        }
    }
    return found;
}

static bool one(struct slice_list_option values, struct slice expected) {
    return values.some && values.value.count == 1 && slice_equal(values.value.at[0], expected);
}

static struct slice_option name_of(struct slice block, struct slice element) {
    struct slice_list_option names = apk_attribute(block, element, NAME);
    return names.some && names.value.count == 1 ? apk_quoted(names.value.at[0]) : (struct slice_option){};
}

static bool launchable(struct slice badge, const struct apk_expected *expected, struct slice *error) {
    const struct {
        struct slice prefix, value, name;
    } fields[] = {
        {TEXT("package: name="), expected->package, TEXT("package")},
        {TEXT("minSdkVersion:"), format("{}", expected->min_sdk), TEXT("minSdk")},
        {TEXT("targetSdkVersion:"), TEXT("36"), TEXT("targetSdk")},
        {TEXT("launchable-activity: name="), TEXT(LAUNCHER), TEXT("launchable Activity")},
    };
    struct slice_list lines = slice_lines(badge);
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        bool found = false;
        EACH (line, lines) {
            struct slice raw;
            if (!slice_strip_prefix(*line, fields[i].prefix, &raw))
                continue;
            struct slice_option actual = quoted(raw, TEXT("'"));
            if (found || !actual.some || !slice_equal(actual.value, fields[i].value)) {
                found = false;
                break;
            }
            found = true;
        }
        if (!found) {
            *error = format("{} must be {}; rebuild the manifest", fields[i].name, fields[i].value);
            return false;
        }
    }
    if (slice_list_has(lines, TEXT("application-debuggable"))) {
        *error = TEXT("release APK is debuggable; rebuild the release manifest");
        return false;
    }
    return true;
}

// AAPT2 preserves the hexadecimal notation of a linked integer.
static bool same_integer(struct slice value, struct slice expected) {
    if (slice_equal(value, expected))
        return true;
    if (!slice_strip_prefix(value, TEXT("0x"), &value))
        return false;
    slice_strip_prefix(value, TEXT("+"), &value);
    uint32_t code = 0;
    for (uint32_t i = 0; i < value.length; i++) {
        int digit = hex_digit(value.at[i]);
        if (digit < 0 || code > UINT32_MAX / 16)
            return false;
        code = 16 * code + (uint32_t)digit;
    }
    return value.length && slice_equal(format("{}", code), expected);
}

static bool version(struct slice tree, const struct apk_expected *expected, struct slice *error) {
    struct slice root = TEXT("  E: manifest ");
    struct slice_list_option names = apk_attribute(tree, root, TEXT("versionName(0x0101021c)"));
    struct slice_list_option codes = apk_attribute(tree, root, TEXT("versionCode(0x0101021b)"));
    struct slice_list_option major = apk_attribute(tree, root, TEXT("versionCodeMajor(0x01010576)"));
    struct slice_option name = expected->version, code = expected->build_number;
    bool name_matches = names.some && names.value.count == (uint32_t)name.some
                        && (!name.some || slice_option_equal(apk_quoted(names.value.at[0]), name));
    bool code_matches = codes.some && codes.value.count == (uint32_t)code.some
                        && (!code.some || same_integer(codes.value.at[0], code.value));
    // The high word of longVersionCode does not appear in badging.
    bool major_matches = major.some && (!major.value.count || (major.value.count == 1 && code.some
                                        && same_integer(major.value.at[0], TEXT("0"))));
    if (!name_matches || !code_matches || !major_matches) {
        *error = format("Signed APK version mismatch. Expected versionCode {} and versionName {}. "
                        "Relink Android resources for this build.",
                        code.some ? code.value : TEXT("absent"), name.some ? name.value : TEXT("absent"));
        return false;
    }
    return true;
}

static struct slice show_values(struct slice_list values) {
    struct builder out = {};
    slice_list_debug(&out, values);
    return built(&out);
}

static bool application(struct slice tree, bool allow_cleartext, struct slice *error) {
    struct slice_list_option extract = apk_attribute(tree, APPLICATION, TEXT("extractNativeLibs(0x010104ea)"));
    if (!one(extract, TEXT("false"))) {
        *error = TEXT("android:extractNativeLibs must be explicitly false on application; rebuild the manifest");
        return false;
    }
    struct slice_list_option plain = apk_attribute(tree, APPLICATION, TEXT("usesCleartextTraffic(0x010104ec)"));
    if (!plain.some) {
        *error = TEXT("AndroidManifest.xml must declare exactly one <application>; rebuild the manifest");
        return false;
    }
    if (!allow_cleartext && plain.value.count && !one(plain, TEXT("false"))) {
        *error = format("release hybrid APK declares non-false android:usesCleartextTraffic ({}); "
                        "omit cleartext traffic or pass --allow-cleartext for local dev", show_values(plain.value));
        return false;
    }
    return true;
}

static bool network(struct slice tree, const struct apk_expected *expected, bool sends_http,
                    struct slice *error) {
    bool needed = !expected->allow_cleartext && sends_http;
    struct slice_list_option config =
        apk_attribute(tree, APPLICATION, TEXT("networkSecurityConfig(0x01010527)"));
    bool named = config.some && config.value.count;
    bool present = expected->apk ? apk_find(expected->apk, TEXT("res/xml/exact_network.xml")) != nullptr
                                 : expected->network_xml.some;
    if (named != needed || present != needed || expected->network_xml.some != needed) {
        *error = needed
                     ? TEXT("app.ts may send plain HTTP and the APK lacks res/xml/exact_network.xml. Rebuild the APK.")
                     : TEXT("the APK has a network security configuration that its app.ts does not need. Rebuild the APK.");
        return false;
    }
    if (!needed)
        return true;
    struct slice_list parts = {};
    EACH (raw, slice_lines(expected->network_xml.value)) {
        struct slice line = slice_trim_start(*raw), part;
        if (slice_strip_prefix(line, TEXT("E: "), &part)) {
            slice_split_once(part, TEXT(" "), &part, nullptr);
            PUSH(&parts, part);
        } else if (slice_strip_prefix(line, TEXT("T: '"), &part) && slice_strip_suffix(part, TEXT("'"), &part))
            PUSH(&parts, part);
    }
    struct slice_list wanted = TEXTS(TEXT("network-security-config"), TEXT("domain-config"),
                                     TEXT("domain"), TEXT("plain-http.exact.invalid"));
    if (!slice_list_equal(parts, wanted)) {
        *error = format("res/xml/exact_network.xml in the APK is not the one that Exact writes:\n{}",
                        expected->network_xml.value);
        return false;
    }
    return true;
}

static bool orientation(struct slice tree, const struct manifest *manifest, struct slice *error) {
    struct slice_option name = {};
    uint32_t value;
    if (manifest)
        TRY(apk_orientation(&manifest->json, &name, &value, error));
    if (!name.some && !slice_contains(tree, TEXT(ANDROID ORIENTATION "=")))
        return true;
    struct slice wanted = name.some ? format("{}", value) : TEXT("");
    bool found = false;
    while (tree.length) {
        struct slice line = take_line(&tree);
        if (!slice_starts(line, ACTIVITY))
            continue;
        struct slice block = take_block(line, &tree, TEXT("            A: "));
        struct slice_list_option names = apk_attribute(block, ACTIVITY, NAME);
        if (!names.some || !names.value.count)
            continue;
        struct slice_option name = apk_quoted(names.value.at[names.value.count - 1]);
        if (!name.some || !slice_is(name.value, LAUNCHER))
            continue;
        struct slice_list_option values = apk_attribute(block, ACTIVITY, TEXT(ORIENTATION));
        if (found || (wanted.length ? !one(values, wanted) : values.value.count != 0)) {
            *error = format("packaged " LAUNCHER " screenOrientation {} differs from app.json ({})",
                            show_values(values.value), wanted.length ? format("Some({})", wanted) : TEXT("None"));
            return false;
        }
        found = true;
    }
    if (!found)
        *error = TEXT("missing launch activity " LAUNCHER " for app.json orientation");
    return found;
}

static bool playback_permission(struct slice name) {
    return slice_in(name, "android.permission.FOREGROUND_SERVICE",
                    "android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK");
}

// Only the host's two permissions and private playback service lie outside the library preview.
static bool playback_tree(struct slice *tree, struct slice *error) {
    struct slice input = *tree;
    struct slice_set seen = {};
    struct builder output = {};
    while (input.length) {
        struct slice line = take_line(&input);
        bool service = slice_starts(line, TEXT("          E: service "));
        if (!service && !slice_starts(line, USES_PERMISSION)) {
            put(&output, line);
            continue;
        }
        struct slice element = service ? TEXT("          E: service ") : USES_PERMISSION;
        struct slice block = take_block(line, &input, service ? TEXT("           ") : TEXT("       "));
        struct slice_option name = name_of(block, element);
        if (!name.some || (!slice_is(name.value, PLAYBACK_SERVICE) && !playback_permission(name.value))) {
            put(&output, block);
            continue;
        }
        uint32_t count = slice_lines(block).count;
        bool valid;
        if (service)
            valid = slice_is(name.value, PLAYBACK_SERVICE) && count == 5
                    && one(apk_attribute(block, element, EXPORTED), TEXT("false"))
                    && one(apk_attribute(block, element, TEXT("stopWithTask(0x0101036a)")), TEXT("true"))
                    && one(apk_attribute(block, element, TEXT("foregroundServiceType(0x01010599)")),
                           TEXT("0x00000002"));
        else
            valid = playback_permission(name.value) && count == 2;
        if (!valid || !slice_set_add(&seen, name.value)) {
            *error = format("{} background playback declaration for {}. Rebuild the APK.",
                            valid ? TEXT("Duplicate") : TEXT("Unexpected"), name.value);
            return false;
        }
    }
    if (seen.count != 3) {
        *error = TEXT("Missing or duplicate background playback declarations. Rebuild the APK.");
        return false;
    }
    *tree = built(&output);
    return true;
}

static bool playback(const struct plan *plan, const struct apk_expected *expected, struct slice *tree,
                     struct slice *error) {
    bool service = slice_set_has(expected->dex, TEXT(PLAYBACK_SERVICE));
    bool video = false;
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_VIDEO && !media_is_audio(plan, node)
            && select_may_continue_video(plan, node)) {
            video = true;
            break;
        }
    // Without the app folder an audio-only app may have chosen either session.
    bool plays = service || video;
    if (expected->manifest) {
        struct json session = json_member(&expected->manifest->json, TEXT("audio_session"));
        plays = session.kind == JSON_STRING && slice_is(session.string, "playback");
    }
    if (video && !plays) {
        *error = TEXT("For audiovisualBackgroundPlaybackPolicy to continue on Android, "
                      "set audio_session to playback in app.json or use pauses.");
        return false;
    }
    if (service != (plays && (video || select_audio(plan)))) {
        *error = TEXT("PlaybackService in DEX disagrees with the background playback of the plan. Rebuild the APK.");
        return false;
    }
    return !service || playback_tree(tree, error);
}

static bool component_permission(struct slice block) {
    struct slice_list_option names = apk_attribute(block, USES_PERMISSION, NAME);
    if (names.some)
        EACH (value, names.value) {
            struct slice_option name = apk_quoted(*value);
            if (name.some && playback_permission(name.value))
                return true;
        }
    return false;
}

// The library preview includes nested filters and metadata, but AAPT2 may
// shift source lines when the host inserts features before the application.
static void component_hash(struct sha256 *hash, struct slice block) {
    EACH (row, slice_lines(block)) {
        struct slice value = *row;
        if (slice_starts(slice_trim_start(value), TEXT("E: ")))
            slice_split_once(value, TEXT(" (line="), &value, nullptr);
        sha256_add(hash, value);
        sha256_add(hash, TEXT("\n"));
    }
}

struct slice apk_component_tree(struct slice tree, struct slice_option *digest) {
    struct slice input = tree;
    struct builder host = {};
    struct sha256 hash = sha256_start();
    bool required = false, app = false;
    while (input.length) {
        struct slice line = take_line(&input), name;
        if (slice_starts(line, TEXT("    A: package=")))
            sha256_add(&hash, line);
        struct slice_list words = slice_split_whitespace(line);
        struct slice tag = words.count >= 2 ? words.at[1] : TEXT("");
        if (slice_starts(line, TEXT("      E: ")))
            app = slice_is(tag, "application");
        bool child = app && slice_starts(line, TEXT("          E: "));
        bool attribute = app && slice_strip_prefix(line, TEXT("        A: " ANDROID), &name)
                         && (slice_starts(name, TEXT("supportsRtl("))
                             || slice_starts(name, TEXT("appComponentFactory(")));
        bool queries = slice_starts(line, TEXT("      E: queries "));
        bool root = queries || slice_starts(line, USES_PERMISSION)
                    || slice_starts(line, TEXT("      E: permission "));
        if (!child && !attribute && !root) {
            put(&host, line);
            continue;
        }
        struct slice block = take_block(line, &input, root ? TEXT("       ") : TEXT("           "));
        if (queries)
            put(&host, block);
        if (slice_is(tag, "activity")) {
            struct slice_option activity = name_of(block, ACTIVITY);
            if (activity.some && slice_in(activity.value, LAUNCHER, DOCUMENT)) {
                put(&host, block);
                continue;
            }
            required |= !one(apk_attribute(block, ACTIVITY, EXPORTED), TEXT("false"))
                        || slice_contains(block, TEXT("E: intent-filter "));
        } else {
            bool permission = slice_is(tag, "uses-permission") && component_permission(block);
            bool library = slice_is(tag, "uses-library")
                           && !slice_contains(block, TEXT("\"androidx.window.extensions\""));
            required |= attribute || permission || library
                        || slice_in(tag, "provider", "receiver", "activity-alias", "service", "permission");
        }
        component_hash(&hash, block);
    }
    *digest = (struct slice_option){};
    if (!required)
        return tree;
    struct u8_x32 value = sha256_finish(&hash);
    *digest = (struct slice_option){true, hex_text(value.at, sizeof value.at)};
    return built(&host);
}

struct filter_child {
    struct slice tag, value;
};

static bool filter_child(struct slice line, struct slice attribute, struct filter_child *out) {
    struct slice element, raw;
    if (!slice_strip_prefix(line, TEXT("                  E: "), &element)
        || !slice_split_once(element, TEXT(" "), &out->tag, nullptr)
        || !slice_strip_prefix(attribute, TEXT("                    A: " ANDROID), &raw))
        return false;
    struct slice field = slice_is(out->tag, "data") ? TEXT("scheme(0x01010027)=") : TEXT("name(0x01010003)=");
    if (!slice_strip_prefix(raw, field, &raw))
        return false;
    struct slice_option value = apk_quoted(raw);
    if (value.some)
        out->value = value.value;
    return value.some;
}

static bool child_is(struct filter_child child, const char *tag, const char *value) {
    return slice_is(child.tag, tag) && slice_is(child.value, value);
}

// Each direct child has just one attribute. Consume a VIEW scheme at most once.
static bool intent_filter(struct slice *tree, struct slice_set *schemes) {
    struct filter_child tags[4];
    uint32_t count = 0;
    while (slice_starts(*tree, TEXT("               "))) {
        struct slice element = take_line(tree);
        if (count == 4 || !tree->length || !filter_child(element, take_line(tree), &tags[count]))
            return false;
        count++;
    }
    if (count == 2)
        return child_is(tags[0], "action", "android.intent.action.MAIN")
               && child_is(tags[1], "category", "android.intent.category.LAUNCHER");
    return count == 4 && child_is(tags[0], "action", "android.intent.action.VIEW")
           && child_is(tags[1], "category", "android.intent.category.DEFAULT")
           && child_is(tags[2], "category", "android.intent.category.BROWSABLE")
           && slice_is(tags[3].tag, "data") && slice_set_remove(schemes, tags[3].value);
}

static bool protocol(struct slice tree, const struct apk_expected *expected, struct slice *error) {
    struct slice_set schemes = {};
    EACH (route, expected->protocol_routes)
        slice_set_add(&schemes, route->key);
    bool linked = expected->pushes || schemes.count;
    bool in_launcher = false;
    struct slice invalid = TEXT("unexpected Android protocol intent filter in packaged manifest");
    struct slice launcher = {}, window = {};
    while (tree.length) {
        struct slice line = take_line(&tree), element = slice_trim_start(line);
        if (slice_starts(element, TEXT("E: ")) && line.length - element.length <= 10) {
            in_launcher = false;
            if (slice_starts(line, ACTIVITY)) {
                struct slice block = take_block(line, &tree, TEXT("            A: "));
                struct slice_list_option names = apk_attribute(block, ACTIVITY, NAME);
                if (!names.some || names.value.count != 1) {
                    *error = invalid;
                    return false;
                }
                struct slice_option name = apk_quoted(names.value.at[0]);
                in_launcher = name.some && slice_is(name.value, LAUNCHER);
                if ((in_launcher && launcher.length)
                    || !one(apk_attribute(block, ACTIVITY, EXPORTED), in_launcher ? TEXT("true") : TEXT("false"))) {
                    *error = TEXT("Set android:exported to true only for " LAUNCHER ", the Android protocol "
                                  "launcher, and to false for every other activity.");
                    return false;
                }
                if (in_launcher)
                    launcher = block;
                else if (name.some && slice_is(name.value, DOCUMENT)) {
                    if (window.length) {
                        *error = TEXT("Android protocol windows require one " DOCUMENT);
                        return false;
                    }
                    window = block;
                }
            }
        }
        if (slice_starts(element, TEXT("E: intent-filter "))
            && (!in_launcher || !slice_starts(line, TEXT("              E: intent-filter "))
                || !intent_filter(&tree, &schemes))) {
            *error = invalid;
            return false;
        }
    }
    if (schemes.count) {
        *error = format("packaged Android manifest lacks protocol {}", schemes.at[0]);
        return false;
    }
    struct slice mode = TEXT("launchMode(0x0101001d)");
    if (linked && !one(apk_attribute(launcher, ACTIVITY, mode), TEXT("1"))) {
        *error = TEXT("Set android:launchMode=\"singleTop\" on " LAUNCHER
                      ", so that protocol links and taps reach the running app");
        return false;
    }
    if (expected->document) {
        struct slice_list_option launch_mode = apk_attribute(window, ACTIVITY, mode);
        if (!launch_mode.some || (launch_mode.value.count && !one(launch_mode, TEXT("0")))) {
            *error = TEXT("Android protocol windows require a private " DOCUMENT " with the standard launch mode");
            return false;
        }
        struct slice_list keys = TEXTS(TEXT(ORIENTATION), TEXT("configChanges(0x0101001f)"),
                                      TEXT("windowSoftInputMode(0x0101022b)"),
                                      TEXT("resizeableActivity(0x010104f6)"));
        EACH (key, keys) {
            if (!slice_list_option_equal(apk_attribute(window, ACTIVITY, *key),
                                         apk_attribute(launcher, ACTIVITY, *key))) {
                *error = format("Android protocol windows require the same {} on " DOCUMENT " and " LAUNCHER, *key);
                return false;
            }
        }
    }
    return true;
}

bool apk_manifest(const struct apk_options *options, struct apk_expected *expected, const struct plan *plan,
                  struct slice badging, struct slice tree, struct slice *error) {
    if (slice_set_has(expected->dex, TEXT(DOCUMENT)) != expected->document) {
        *error = TEXT("Android protocol routes and windows disagree with the document activity in DEX");
        return false;
    }
    TRY(launchable(badging, expected, error));
    if (expected->manifest)
        TRY(version(tree, expected, error));
    TRY(application(tree, expected->allow_cleartext, error));
    // APK verification rejects bytecode, the only source of a plain HTTP grant.
    TRY(network(tree, expected, false, error));
    if (options->app_dir.length)
        TRY(orientation(tree, expected->manifest, error));
    TRY(playback(plan, expected, &tree, error));
    struct slice host = apk_component_tree(tree, &expected->components);
    return protocol(host, expected, error);
}
