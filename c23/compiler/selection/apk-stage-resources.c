// android/tool/src/native_views/resources.rs and channels.rs
#include "apk-stage-resources.h"
#include "apk-stage-record.h"
#include "apk-manifest.h"
#include "apk-modules.h"
#include "apk-resources.h"
#include "../base/command.h"

static bool fail(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool run(struct slice_list args, struct slice label, struct slice *output, struct slice *error) {
    struct process cmd = {.words = args, .input = {true, TEXT("")}, .errors = PROCESS_CAPTURED,
                          .output = PROCESS_CAPTURED};
    struct process_result result;
    struct file_error io;
    if (!process_run(&cmd, &result, &io))
        return fail(error, format("{}: {}", label, io.text));
    if (result.code)
        return fail(error, format("{}: {}", label, lossy_utf8(result.errors.at, result.errors.length)));
    if (output) {
        if (!text_is_utf8(result.output))
            return fail(error, format("{}: invalid UTF-8", label));
        *output = result.output;
    }
    return true;
}

static struct slice sdk_root(void) {
    struct slice home = environment(TEXT("ANDROID_HOME")).value;
    if (home.length)
        return home;
    home = environment(TEXT("ANDROID_SDK_ROOT")).value;
    if (home.length)
        return home;
#ifdef _WIN32
    home = environment(TEXT("LOCALAPPDATA")).value;
    if (!home.length) {
        struct slice profile = environment(TEXT("USERPROFILE")).value;
        if (profile.length)
            home = path_join(profile, TEXT("AppData/Local"));
    }
#else
    home = environment(TEXT("HOME")).value;
#endif
#ifdef __APPLE__
    return home.length ? path_join(home, TEXT("Library/Android/sdk")) : TEXT("");
#else
    return home.length ? path_join(home, TEXT("Android/Sdk")) : TEXT("");
#endif
}

bool apk_stage_channels(struct slice dir, struct slice *error) {
    struct slice res = path_join(dir, TEXT(".sounds"));
    if (!path_exists(res))
        return true;
    struct slice_option aapt = environment(TEXT("EXACT_AAPT2"));
    if (!aapt.some) {
        struct slice sdk = sdk_root();
        if (!sdk.length)
            return fail(error, TEXT("Android SDK is missing; set ANDROID_HOME to the SDK directory"));
        if (!path_is_directory(sdk))
            return fail(error, format("Android SDK is missing at {}; set ANDROID_HOME to the SDK directory", sdk));
        aapt.value = path_join(sdk, TEXT("build-tools/37.0.0/aapt2"));
#ifdef _WIN32
        aapt.value = path_with_extension(aapt.value, TEXT("exe"));
#endif
    }
    struct slice zip = path_join(dir, TEXT("sounds.zip"));
    TRY(run(TEXTS(aapt.value, TEXT("compile"), TEXT("--dir"), res, TEXT("-o"), zip),
            TEXT("compile the app's small resources"), nullptr, error));
    struct file_error io;
    return directory_remove_all(res, &io) || fail(error, io.text);
}

static bool merge_resources(struct slice input, struct slice res, uint32_t index, struct slice *error) {
    struct directory_entry_list folders;
    struct file_error io;
    if (!directory_entries(input, &folders, &io))
        return fail(error, io.text);
    EACH (kind, folders) {
        struct slice folder = path_join(res, kind->name);
        struct directory_entry_list files;
        if (!directory_make_all(folder, &io) || !directory_entries(kind->path, &files, &io))
            return fail(error, io.text);
        EACH (file, files) {
            struct slice name = file->name;
            // Values declare symbols inside the XML. Other resources take the filename as their ID.
            if (slice_starts(kind->name, TEXT("values")))
                name = format("aar_{}_{}", index, name);
            struct slice target = path_join(folder, name);
            if (path_exists(target))
                return fail(error, format("duplicate resource {}", target));
            if (!file_rename(file->path, target, &io))
                return fail(error, io.text);
        }
    }
    return true;
}

static bool preview_receipt(struct slice preview, struct slice release, struct slice *inventory, struct slice *error) {
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(preview, &bytes, &io))
        return fail(error, io.text);
    struct apk_archive apk;
    TRY(apk_preview(text_of_bytes(bytes), &apk, error));
    struct json files = json_object(), receipt = json_object();
    EACH (item, apk) {
        if (!slice_is(item->name, "AndroidManifest.xml"))
            TRY(apk_resource_record(&files, item, error));
    }
    struct u8_x32 hash = sha256(release);
    apk_field(&receipt, TEXT("modules"), json_text(hex_text(hash.at, sizeof hash.at)));
    apk_field(&receipt, TEXT("files"), files);
    *inventory = json_print(receipt);
    return true;
}

static bool build(struct slice dir, struct json archives, struct slice release, bool components,
                  struct slice *inventory, struct u8_x32 *digest, struct slice *error) {
    struct slice_option aapt = environment(TEXT("EXACT_AAPT2"));
    struct slice_option android = environment(TEXT("EXACT_ANDROID_JAR"));
    struct slice_option raw = environment(TEXT("EXACT_ANDROID_PACKAGE"));
    if (!aapt.some)
        return fail(error, TEXT("expected the SDK aapt2 from the Android builder"));
    if (!android.some)
        return fail(error, TEXT("missing android.jar"));
    if (!raw.some)
        return fail(error, TEXT("missing Android package"));
    struct slice package;
    TRY(android_package(raw.value, &package, error));
    struct slice tmp = path_join(dir, TEXT(".resources")), res = path_join(tmp, TEXT("res"));
    struct slice_list packages = {};
    EACH (pin, archives.object) {
        struct json hash = json_member(&pin->value, TEXT("digest"));
        if (hash.kind != JSON_STRING || hash.string.length != 64)
            return fail(error, TEXT("Invalid Android library digest"));
        for (uint32_t i = 0; i < hash.string.length; i++)
            if (hex_digit(hash.string.at[i]) < 0)
                return fail(error, TEXT("Invalid Android library digest"));
        struct slice input = path_join(path_join(tmp, hash.string), TEXT("res"));
        TRY(merge_resources(input, res, packages.count, error));
        PUSH(&packages, pin->key);
    }
    struct slice_option icon = environment(TEXT("EXACT_ANDROID_ICON"));
    if (packages.count && icon.some)
        TRY(merge_resources(icon.value, res, packages.count, error));
    TRY(apk_stage_styleables(path_join(res, TEXT("values")), error));

    struct file_error io;
    struct slice manifest, xml = path_join(tmp, TEXT("AndroidManifest.xml"));
    if (!directory_make_all(tmp, &io) || !file_read_text(path_join(dir, TEXT("AndroidManifest.xml")), &manifest, &io))
        return fail(error, io.text);
    manifest = slice_replace(manifest, TEXT("\"EXACT_PACKAGE\""), format("\"{}\"", package));
    if (!file_write_text(xml, manifest, &io))
        return fail(error, io.text);
    struct slice preview = path_join(tmp, TEXT("preview.apk")), java = path_join(tmp, TEXT("java"));
    struct slice_list link = TEXTS(aapt.value, TEXT("link"), TEXT("-I"), android.value, TEXT("--manifest"),
                                    xml, TEXT("-o"), preview);
    if (packages.count) {
        struct slice archive = path_join(dir, TEXT("resources.zip"));
        TRY(run(TEXTS(aapt.value, TEXT("compile"), TEXT("--dir"), res, TEXT("-o"), archive),
                aapt.value, nullptr, error));
        EXTEND(&link, TEXTS(TEXT("--java"), java, TEXT("--extra-packages"), slice_join(packages, TEXT(":")),
                            TEXT("--emit-ids"), path_join(dir, TEXT("resource-ids.txt")),
                            TEXT("--proguard-minimal-keep-rules"), TEXT("--proguard"),
                            path_join(dir, TEXT("layouts.pro")), archive, TEXT("-0"), TEXT(".json"),
                            TEXT("-0"), TEXT(".ttf"), TEXT("-0"), TEXT(".otf")));
    }
    struct slice small = path_join(dir, TEXT("sounds.zip"));
    if (path_exists(small))
        PUSH(&link, small);
    TRY(run(link, aapt.value, nullptr, error));
    if (components) {
        struct slice tree;
        TRY(run(TEXTS(aapt.value, TEXT("dump"), TEXT("xmltree"), TEXT("--file"), TEXT("AndroidManifest.xml"), preview),
                TEXT("inspect Android components"), &tree, error));
        struct slice_option hex;
        apk_component_tree(tree, &hex);
        if (!hex.some)
            return fail(error, TEXT("Missing approved components in Android manifest preview. Check the SDK build tools."));
        TRY(apk_component_bytes(hex.value, digest, error));
    }
    if (packages.count) {
        struct slice classes = path_join(tmp, TEXT("classes"));
        if (!directory_make(classes, &io))
            return fail(error, io.text);
        struct slice_list compiler = TEXTS(TEXT("javac"), TEXT("--release"), TEXT("8"), TEXT("-d"), classes);
        EACH (name, packages) {
            struct slice root = path_join(java, slice_replace(*name, TEXT("."), TEXT("/")));
            PUSH(&compiler, path_join(root, TEXT("R.java")));
        }
        TRY(run(compiler, TEXT("javac"), nullptr, error));
        TRY(run(TEXTS(TEXT("jar"), TEXT("cf"), path_join(dir, TEXT("resources.jar")), TEXT("-C"), classes, TEXT(".")),
                TEXT("jar"), nullptr, error));
        TRY(preview_receipt(preview, release, inventory, error));
        TRY(apk_stage_write(dir, TEXT("ExactResources.json"), *inventory, error));
    }
    return directory_remove_all(tmp, &io) || fail(error, io.text);
}

bool apk_stage_resources(struct slice dir, struct json archives, struct slice release, bool components,
                         struct slice *inventory, struct u8_x32 *digest, struct slice *error) {
    *inventory = (struct slice){};
    if (!archives.object.count && !components)
        return true;
    if (build(dir, archives, release, components, inventory, digest, error))
        return true;
    struct slice_list origins = {};
    EACH (pin, archives.object) {
        struct json via = json_member(&pin->value, TEXT("via"));
        if (via.kind == JSON_STRING)
            PUSH(&origins, via.string);
    }
    struct slice names = slice_join(origins, TEXT(", "));
    return fail(error, names.length ? format("Android resources in {}: {}", names, *error)
                                    : format("Android manifest: {}", *error));
}
