// android/tool/src/hybrid_verify/version.rs and contract/cli/src/manifest.rs
#include "assets.h"
#include "../base/file.h"

static bool read_icon(struct slice app, struct slice src, struct u8_list *bytes, struct slice *error) {
    struct slice relative = src, file, root;
    slice_strip_prefix(src, TEXT("/"), &relative);
    struct file_error io;
    if (!path_canonical(path_join(app, relative), &file, &io)) {
        *error = format("app.json: the icon {:?} cannot be read: {}", src, io.text);
        return false;
    }
    if (!path_canonical(app, &root, &io)) {
        *error = format("app.json: the icon {:?} {}", src, io.text);
        return false;
    }
    if (!path_starts_with(file, root)) {
        *error = format("app.json: the icon {:?} is outside the app's folder", src);
        return false;
    }
    if (!file_read(file, bytes, &io)) {
        *error = format("app.json: the icon {:?} cannot be read: {}", src, io.text);
        return false;
    }
    if (bytes->count < 20 || memcmp(bytes->at, "\x89PNG\r\n\x1a\n", 8)) {
        *error = format("app.json: the icon {:?} is not a PNG", src);
        return false;
    }
    return true;
}

static bool largest_png(struct slice app, const struct manifest *manifest, struct u8_list *best,
                        struct slice *error) {
    struct json icons = json_member(&manifest->json, TEXT("icons"));
    if (icons.kind != JSON_ARRAY)
        return true;
    bool preferred = false;
    EACH (icon, icons.array) {
        struct json src = json_member(icon, TEXT("src"));
        if (src.kind != JSON_STRING || !slice_ends(slice_ascii_lower(src.string), TEXT(".png")))
            continue;
        struct json purpose = json_member(icon, TEXT("purpose"));
        struct slice_list purposes =
            slice_split_whitespace(purpose.kind == JSON_STRING ? purpose.string : TEXT("any"));
        bool maskable = slice_list_has(purposes, TEXT("maskable"));
        if (!maskable && !slice_list_has(purposes, TEXT("any")))
            continue;
        struct u8_list png;
        TRY(read_icon(app, src.string, &png, error));
        // Prefer maskable icons, then the largest big-endian IHDR width. The first tie wins.
        if (!best->count || (maskable && !preferred)
            || (maskable == preferred && memcmp(png.at + 16, best->at + 16, 4) > 0)) {
            *best = png;
            preferred = maskable;
        }
    }
    return true;
}

static bool stage(struct slice destination, struct slice folder, struct slice name, struct slice bytes,
                  struct slice *error) {
    struct slice directory = path_join(destination, folder);
    struct file_error io;
    if (!directory_make_all(directory, &io) || !file_write_text(path_join(directory, name), bytes, &io)) {
        *error = format("stage the app icon: {}", io.text);
        return false;
    }
    return true;
}

bool android_stage_icon(struct slice app, struct slice destination, struct slice *error) {
    struct manifest manifest;
    TRY(android_manifest(app, &manifest, error));
    struct u8_list png = {};
    TRY(largest_png(app, &manifest, &png, error));
    if (!png.count)
        return true;
    // Keep the artwork in the central 72 of the adaptive icon's 108 units.
    struct slice adaptive = TEXT(
        "<adaptive-icon xmlns:android=\"http://schemas.android.com/apk/res/android\">\n"
        "<background android:drawable=\"@android:color/white\" />\n"
        "<foreground><inset android:drawable=\"@drawable/exact_app_icon\" android:inset=\"16.667%\" /></foreground>\n"
        "</adaptive-icon>");
    TRY(stage(destination, TEXT("drawable-nodpi"), TEXT("exact_app_icon.png"), text_of_bytes(png), error));
    return stage(destination, TEXT("mipmap-anydpi-v26"), TEXT("exact_app_icon.xml"), adaptive, error);
}
