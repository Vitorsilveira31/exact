// android/tool/src/delivery.rs (LLP 1030.006, LLP 1172.014 E7)
#include "apk-stage-delivery.h"
#include "apk-delivery.h"
#include "../base/file.h"
#include "../base/outside.h"

enum { ANDROID_RUNTIME_ABI = 1 };

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool files(struct slice root, struct slice_slice_map *out, struct slice *error) {
    if (!path_is_directory(root))
        return true;
    struct slice_list folders = TEXTS(root);
    while (folders.count) {
        struct slice folder = *POP(&folders);
        struct directory_entry_list entries;
        struct file_error io;
        if (!directory_entries(folder, &entries, &io))
            return refuse(error, format("list files: {}", io.text));
        EACH (entry, entries) {
            if (path_is_directory(entry->path)) {
                PUSH(&folders, entry->path);
                continue;
            }
            struct slice_option relative = path_strip_prefix(entry->path, root);
            if (relative.some) {
                struct slice name = slice_replace(relative.value, TEXT("\\"), TEXT("/"));
                slice_slice_map_put(out, name, entry->path);
            }
        }
    }
    return true;
}

static bool read_blob(struct slice path, const char *step, struct delivery_blob *blob, struct slice *error) {
    struct arena scratch = {};
    arena_open(&scratch);
    struct u8_list bytes;
    struct file_error io;
    bool ok = file_read(path, &bytes, &io);
    if (ok)
        *blob = apk_delivery_blob(text_of_bytes(bytes));
    arena_leave(&scratch);
    if (!ok)
        *error = format("{}: {}", step, io.text);
    arena_free(&scratch);
    return ok;
}

static bool digest(struct slice path, struct slice *out, struct slice *error) {
    struct delivery_blob blob;
    TRY(read_blob(path, "read a packaged file", &blob, error));
    *out = hex_text(blob.sha256.bytes, 8);
    return true;
}

static bool features(struct slice assets, struct slice_slice_map facts, struct slice modules,
                     struct slice_set *linked, struct slice *error) {
    EACH (fact, facts) {
        if (slice_in(fact->value, "", "0"))
            continue;
        struct slice name = slice_replace(fact->key, TEXT("_"), TEXT("-"));
        struct slice feature = format("{}.{}", APK_DELIVERY_HOST, name);
        if (!slice_is(fact->value, "1"))
            feature = format("{}:{}", feature, fact->value);
        slice_set_add(linked, feature);
    }
    struct slice_slice_map sources = {};
    TRY(files(modules, &sources, error));
    struct slice path, manifest = TEXT("none");
    if (slice_slice_map_remove(&sources, TEXT("AndroidManifest.xml"), &path))
        TRY(digest(path, &manifest, error));
    slice_set_add(linked, format("{}.manifest:{}", APK_DELIVERY_HOST, manifest));
    struct builder code = {};
    EACH (source, sources) {
        if (!slice_ends(source->key, TEXT(".kt")) && !slice_ends(source->key, TEXT(".json")))
            continue;
        struct slice hash;
        TRY(digest(source->value, &hash, error));
        put_format(&code, "{} {}\n", source->key, hash);
    }
    if (built(&code).length) {
        struct u8_x32 hash = sha256(built(&code));
        slice_set_add(linked, format("{}.modules:{}", APK_DELIVERY_HOST, hex_text(hash.at, 8)));
    }
    struct slice_slice_map bundled = {};
    TRY(files(path_join(assets, TEXT("app_assets")), &bundled, error));
    struct slice stacks = path_join(assets, TEXT("font-stacks.json"));
    if (path_is_file(stacks))
        slice_slice_map_put(&bundled, TEXT("font-stacks.json"), stacks);
    EACH (file, bundled) {
        struct slice hash;
        TRY(digest(file->value, &hash, error));
        slice_set_add(linked, format("{}.file:assets/{}#{}", APK_DELIVERY_HOST, file->key, hash));
    }
    return true;
}

static bool fact(struct slice_slice_map *facts, struct slice name, bool *enabled, struct slice *error) {
    struct slice value;
    if (!slice_slice_map_remove(facts, name, &value))
        return refuse(error, format("stage-delivery needs {}=<value>", name));
    *enabled = !slice_in(value, "", "0");
    return true;
}

static bool read_source(struct slice source, struct slice assets, struct slice_slice_map *facts,
                        struct apk_delivery *bootstrap, struct slice *error) {
    bool cleartext, open_url, world;
    TRY(fact(facts, TEXT("cleartext"), &cleartext, error));
    TRY(fact(facts, TEXT("open-url"), &open_url, error));
    TRY(fact(facts, TEXT("world"), &world, error));
    if (open_url || world || path_exists(path_join(assets, TEXT("launch.exls")))) {
        const char *what = open_url ? "openURL" : world ? "a world" : "requests that start at launch";
        return refuse(error, format("Android cannot update an app with {} yet. Remove {} to build it "
                                    "without signed updates.", what, source));
    }
    TRY(apk_delivery_read(source, bootstrap, error));
    const struct delivery_envelope *binary = &bootstrap->config.envelope;
    if (!slice_is(binary->target, "android-arm64"))
        return refuse(error, format("{} is for {:?}. Sign one with target \"android-arm64\" for this APK.",
                                    source, binary->target));
    if (binary->plan_format != FORMAT_VERSION || binary->runtime_abi != ANDROID_RUNTIME_ABI)
        return refuse(error, format("{} is for plan format {} and runtime ABI {}. Sign one for plan format {} "
                                    "and runtime ABI {}, which this build has.", source, binary->plan_format,
                                    binary->runtime_abi, FORMAT_VERSION, ANDROID_RUNTIME_ABI));
    if (!slice_starts(bootstrap->origin, TEXT("https:")) && !cleartext)
        return refuse(error, format("{} has the local origin {}, which Android refuses in a release. "
                                    "Use https, or pass --allow-cleartext for local testing.", source,
                                    bootstrap->origin));
    EACH (name, binary->linked_capabilities)
        if (slice_starts(*name, TEXT("host.")))
            return refuse(error, format("{} cannot declare host capabilities. The build records the ones "
                                        "it links.", source));
    return true;
}

static bool packaged_files(struct slice stage, struct delivery_blob_map *out, struct slice *error) {
    EACH (folder, TEXTS(TEXT("assets"), TEXT("lib"), TEXT("dex"))) {
        struct slice_slice_map paths = {};
        TRY(files(path_join(stage, *folder), &paths, error));
        EACH (file, paths) {
            struct slice key = slice_is(*folder, "dex") ? file->key : format("{}/{}", *folder, file->key);
            struct delivery_blob blob;
            TRY(read_blob(file->value, "read a packaged file", &blob, error));
            delivery_blob_map_put(out, key, blob);
        }
    }
    return true;
}

static struct slice embedded_json(struct delivery_blob_map embedded) {
    struct builder json = {};
    put_byte(&json, '{');
    EACH (entry, embedded) {
        if (entry != embedded.at)
            put_byte(&json, ',');
        json_put(&json, json_text(entry->key));
        put(&json, TEXT(":{\"sha256\":["));
        for (size_t i = 0; i < sizeof entry->value.sha256.bytes; i++) {
            if (i)
                put_byte(&json, ',');
            put_unsigned(&json, entry->value.sha256.bytes[i]);
        }
        put_format(&json, "],\"bytes\":{}}}", entry->value.bytes);
    }
    put_byte(&json, '}');
    return built(&json);
}

bool apk_stage_delivery(int argc, char **argv, struct slice *error) {
    if (argc != 4)
        return refuse(error, TEXT("use stage-delivery <app-dir> <stage> <facts-file> <module-sources-dir>"));
    struct slice source = path_join(slice_of(argv[0]), TEXT("delivery.json")), stage = slice_of(argv[1]);
    struct slice assets = path_join(stage, TEXT("assets")), text;
    struct file_error io;
    if (!file_read_text(slice_of(argv[2]), &text, &io))
        return refuse(error, format("read the build's facts: {}", io.text));
    struct slice_slice_map facts = {};
    EACH (line, slice_lines(text)) {
        struct slice name, value;
        if (slice_split_once(*line, TEXT("="), &name, &value))
            slice_slice_map_put(&facts, name, value);
    }
    struct apk_delivery bootstrap = {};
    TRY(read_source(source, assets, &facts, &bootstrap, error));
    struct delivery_blob_map embedded = {};
    EACH (name, APK_DELIVERY_FILES) {
        struct slice path = path_join(assets, *name);
        if (!path_is_file(path))
            continue;
        struct delivery_blob blob;
        TRY(read_blob(path, "read an embedded file", &blob, error));
        delivery_blob_map_put(&embedded, *name, blob);
    }
    if (!delivery_blob_map_has(embedded, TEXT("app.plan")))
        return refuse(error, TEXT("the APK has no app.plan"));
    struct delivery_envelope *binary = &bootstrap.config.envelope;
    struct slice_set *linked = &binary->linked_capabilities;
    slice_set_add(linked, APK_DELIVERY_HOST);
    EACH (name, apk_delivery_plan_files(embedded))
        slice_set_add(linked, *name);
    slice_set_add(linked, format("{}.schema:{:016x}{:016x}", APK_DELIVERY_HOST, FORMAT_DIGEST, SCHEMA_DIGEST));
    TRY(features(assets, facts, slice_of(argv[3]), linked, error));
    struct delivery_blob_map packaged = {};
    TRY(packaged_files(stage, &packaged, error));
    binary->embedded_bundle_id = apk_delivery_id(&bootstrap, packaged);
    bootstrap.has_embedded_id = true;
    struct slice encoded = apk_delivery_encode(&bootstrap, true);
    struct apk_delivery checked = {};
    if (!apk_delivery_parse(encoded, &checked, error))
        return refuse(error, format("{}. The build adds a line for each image, font and video. Bundle fewer "
                                    "of them, or remove {} to build without signed updates.", *error, source));
    if (!file_write_text(path_join(stage, APK_DELIVERY_BOOTSTRAP), encoded, &io)
        || !file_write_text(path_join(stage, APK_DELIVERY_EMBEDDED), embedded_json(embedded), &io))
        return refuse(error, format("store delivery files: {}", io.text));
    return true;
}
