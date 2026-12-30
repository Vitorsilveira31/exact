// android/tool/src/hybrid_verify.rs and hybrid_verify/{assets,sounds}.rs
#include "apk-assets.h"
#include "apk-resources.h"
#include "../base/file.h"
#include "../base/outside.h"

#define BUNDLED TEXT("assets/app_assets/")
#define VECTORS TEXT("assets/vectors.bin")
#define SOUNDS TEXT("lib/arm64-v8a/libexact_sound.so")

bool apk_host_asset(struct slice name) {
    // The staging filesystem may treat names differing only in case as the same file.
    struct slice lower = slice_ascii_lower(name);
    return slice_in(lower, "assets/app.plan", "assets/app.plan.admission.json", "assets/vectors.bin",
                    "assets/app.ibc", "assets/launch.exls", "assets/font-stacks.json", "assets/world.name",
                    "assets/exact-origin.txt", "assets/exactresources.json", "assets/exactmodules.json",
                    "assets/exactkeep.json", "assets/exactnotices.txt", "assets/delivery.json",
                    "assets/delivery-assets.json", "assets/app_assets")
           || slice_starts(lower, BUNDLED) || slice_ends(lower, TEXT(".shaders"))
           || slice_ends(lower, TEXT(".assets"));
}

static bool valid_path(struct slice path) {
    if (!path.length)
        return false;
    for (uint32_t i = 0; i < path.length; i++) {
        char c = path.at[i];
        if (!c || c == '\\')
            return false;
        if ((i == 0 || path.at[i - 1] == '/') && (c == '.' || c == '/'))
            return false;
    }
    return path.at[path.length - 1] != '/';
}

// contract/cli/src/manifest.rs. Files listed by the app can also be module data.
static bool walk_assets(struct slice app, struct slice relative, struct slice_set *out, struct slice *error) {
    struct slice path = path_join(app, relative);
    struct file_information info;
    struct file_error failure;
    if (!file_link_status(path, &info, &failure)) {
        *error = failure.text;
        return false;
    }
    if (info.kind == FILE_LINK) {
        *error = TEXT("it is a link");
        return false;
    }
    if (info.kind == FILE_DIRECTORY) {
        struct directory_entry_list files;
        if (!directory_entries(path, &files, &failure)) {
            *error = failure.text;
            return false;
        }
        EACH (file, files)
            if (!slice_starts(file->name, TEXT(".")))
                TRY(walk_assets(app, format("{}/{}", relative, file->name), out, error));
        return true;
    }
    if (info.kind != FILE_REGULAR) {
        *error = TEXT("expected a regular file");
        return false;
    }
    int32_t fd;
    if (!file_open(path, (struct file_options){.read = true, .no_follow = true}, &fd, &failure)) {
        *error = failure.text;
        return false;
    }
    file_close(fd);
    slice_set_add(out, relative);
    return true;
}

bool apk_listed_assets(const struct apk_options *options, const struct manifest *manifest,
                       struct slice_set *listed, struct slice *error) {
    *listed = (struct slice_set){};
    if (!manifest || !options->app_dir.length)
        return true;
    struct json assets = json_member(&manifest->json, TEXT("assets"));
    if (assets.kind != JSON_ARRAY)
        return true;
    EACH (item, assets.array) {
        if (item->kind != JSON_STRING)
            continue;
        struct slice path = item->string;
        if ((!slice_is(path, "assets") && !slice_starts(path, TEXT("assets/"))) || !valid_path(path)) {
            *error = format("app.json: `assets` lists {:?}, expected a path under assets/", path);
            return false;
        }
        if (!walk_assets(options->app_dir, path, listed, error)) {
            *error = format("app.json: `assets` lists {:?}, which cannot be read: {}", path, *error);
            return false;
        }
    }
    return true;
}

struct media_type {
    struct slice kind, unit;
    struct slice_list extensions;
    uint64_t single, combined;
};

bool apk_check_media(const struct apk_entry *entry, uint64_t totals[3], struct slice *error) {
    static const struct slice videos[] = {TEXT(".mp4"), TEXT(".m4v")};
    static const struct slice audio[] = {
        TEXT(".mp3"), TEXT(".m4a"), TEXT(".aac"), TEXT(".wav"), TEXT(".flac"), TEXT(".ogg"),
    };
    static const struct slice fonts[] = {TEXT(".ttf"), TEXT(".otf")};
    static const struct media_type types[] = {
        {TEXT("video"), TEXT("clip"), LIST_AT(struct slice_list, videos), 10, 32},
        {TEXT("audio"), TEXT("clip"), LIST_AT(struct slice_list, audio), 10, 32},
        {TEXT("font"), TEXT("file"), LIST_AT(struct slice_list, fonts), 32, 128},
    };
    struct slice name = entry->name, relative;
    if (!slice_strip_prefix(name, BUNDLED, &relative) || !valid_path(relative))
        goto unexpected;
    uint32_t dot = slice_rfind(relative, TEXT("."));
    if (dot == NONE)
        goto unexpected;
    struct slice ext = slice_ascii_lower(slice_from(relative, dot));
    if (slice_in(ext, ".png", ".jpg", ".jpeg", ".webp", ".gif", ".bmp", ".heic", ".heif")) {
        if (!entry->data.length || !entry->size) {
            *error = format("bundled image asset {} is empty", name);
            return false;
        }
        return true;
    }
    unsigned i = 0;
    while (i < 3 && !slice_list_has(types[i].extensions, ext))
        i++;
    if (i == 3)
        goto unexpected;
    const struct media_type *type = &types[i];
    uint64_t len = entry->data.length, mib = 1024 * 1024;
    if (entry->method) {
        *error = format("bundled {} asset {} must be stored uncompressed (aapt2 -0 {})",
                        type->kind, name, slice_join(type->extensions, TEXT(" -0 ")));
        return false;
    }
    if (!len || !entry->size) {
        *error = format("bundled {} asset {} is empty", type->kind, name);
        return false;
    }
    if (len > type->single * mib) {
        *error = format("bundled {} asset {} ({} bytes) exceeds per-{} limit ({} bytes)",
                        type->kind, name, len, type->unit, type->single * mib);
        return false;
    }
    totals[i] = totals[i] > UINT64_MAX - len ? UINT64_MAX : totals[i] + len;
    if (totals[i] > type->combined * mib) {
        *error = format("bundled {} assets total ({} bytes) exceeds limit ({} bytes)",
                        type->kind, totals[i], type->combined * mib);
        return false;
    }
    return true;

unexpected:
    *error = format("unexpected hybrid APK entry {}; remove v1 META-INF or unallowlisted assets", name);
    return false;
}

static bool sound_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_list_has(SOUND_COMMANDS, name);
}

bool apk_sounds_required(const struct plan *plan) {
    return plan->sounds.count || queries_any_command(plan, sound_command, nullptr);
}

static bool check_sounds(const struct apk_options *options, const struct apk_archive *apk,
                         const struct plan *plan, struct slice *error) {
    const struct apk_entry *library = apk_find(apk, SOUNDS);
    if (!apk_sounds_required(plan)) {
        if (options->all_features || !library)
            return true;
        *error = format("APK without a sound has {} (violates P9)", SOUNDS);
        return false;
    }
    if (!library) {
        *error = format("sounds need {}; rebuild the APK", SOUNDS);
        return false;
    }
    EACH (row, plan->sounds) {
        struct slice src = plan_str(plan, row->src), path;
        if (!slice_strip_prefix(src, TEXT("assets/"), &path))
            path = src;
        if (!apk_find(apk, format("assets/app_assets/{}", path))) {
            *error = format("sound {} is not in the APK", src);
            return false;
        }
    }
    return true;
}

static uint32_t word(const char *at) {
    const uint8_t *bytes = (const uint8_t *)at;
    return bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static bool take_word(struct slice *bytes, uint32_t *out) {
    if (bytes->length < 4)
        return false;
    *out = word(bytes->at);
    *bytes = slice_from(*bytes, 4);
    return true;
}

// The index points back to validated site words, including sites that are themselves aliases.
struct site_key {
    const char *bytes;
    uint32_t site;
};

static bool site_equal(void *context, uint32_t offset) {
    const struct site_key *key = context;
    return word(key->bytes + offset) == key->site;
}

static bool has_site(struct hash_index sites, const char *bytes, uint32_t site) {
    struct site_key key = {bytes, site};
    return hash_index_find(sites, hash_add(0, site), site_equal, &key) != NONE;
}

static bool validate_vectors_bin(struct slice bytes, struct slice *error) {
    struct slice input = bytes;
    uint32_t count;
    if (!take_word(&input, &count))
        goto truncated;
    if (!count) {
        *error = TEXT("assets/vectors.bin has zero records (violates P9)");
        return false;
    }
    struct hash_index sites = {};
    for (uint32_t i = 0; i < count; i++) {
        uint32_t offset = bytes.length - input.length;
        uint32_t site, len;
        if (!take_word(&input, &site) || !take_word(&input, &len))
            goto truncated;
        if (!len) {
            uint32_t alias;
            if (!take_word(&input, &alias)) {
                *error = TEXT("assets/vectors.bin alias is truncated");
                return false;
            }
            if (!has_site(sites, bytes.at, alias)) {
                *error = format("assets/vectors.bin has unresolved alias {} -> {}", site, alias);
                return false;
            }
        } else if (len > input.length) {
            *error = TEXT("assets/vectors.bin record is truncated");
            return false;
        } else {
            input = slice_from(input, len);
        }
        if (has_site(sites, bytes.at, site)) {
            *error = format("duplicate site {} in assets/vectors.bin", site);
            return false;
        }
        hash_index_add(&sites, hash_add(0, site), offset);
    }
    if (input.length) {
        *error = TEXT("assets/vectors.bin has trailing bytes");
        return false;
    }
    return true;
truncated:
    *error = TEXT("assets/vectors.bin is truncated");
    return false;
}

static bool check_vectors(const struct apk_archive *apk, const struct plan *plan, struct slice *error) {
    const struct apk_entry *vectors = apk_find(apk, VECTORS);
    if (vectors)
        TRY(validate_vectors_bin(vectors->data, error));
    if (!select_vectors(plan)) {
        if (!vectors)
            return true;
        *error = TEXT("assets/vectors.bin present on non-vector plan (violates P9)");
        return false;
    }
    if (!vectors) {
        *error = TEXT("plan declares inline <svg> but assets/vectors.bin is missing");
        return false;
    }
    struct u8_list baked = {};
    if (!selected_vectors(plan, false, &baked, error)) {
        *error = format("bake vectors check failed: {}", *error);
        return false;
    }
    if (!slice_equal(vectors->data, text_of_bytes(baked))) {
        *error = TEXT("assets/vectors.bin does not match canonical bake of assets/app.plan");
        return false;
    }
    return true;
}

static bool library_assets(const struct apk_archive *apk, struct slice *error) {
    struct slice_slice_map selected = {};
    TRY(apk_packaged(apk, true, &selected, error));
    struct slice_u32_map found = {};
    for (uint32_t i = 0; i < apk->count; i++) {
        struct slice name = apk->at[i].name;
        if (slice_starts(name, TEXT("assets/")) && !apk_host_asset(name))
            slice_u32_map_put(&found, name, i);
    }
    EACH (asset, found) {
        struct slice digest;
        if (slice_slice_map_remove(&selected, asset->key, &digest)) {
            struct slice data;
            TRY(apk_extract(&apk->at[asset->value], &data, error));
            struct u8_x32 hash = sha256(data);
            if (slice_equal(digest, hex_text(hash.at, sizeof hash.at)))
                continue;
        }
        *error = format("unexpected hybrid APK entry {}; it is no asset of a selected Android library. "
                        "Rebuild the app.", asset->key);
        return false;
    }
    if (selected.count) {
        *error = format("{} is missing. Rebuild the app with its Android libraries.", selected.at[0].key);
        return false;
    }
    return true;
}

bool apk_check_assets(const struct apk_options *options, const struct apk_archive *apk,
                      const struct plan *plan, struct slice *error) {
    return check_vectors(apk, plan, error) && library_assets(apk, error)
           && check_sounds(options, apk, plan, error);
}
