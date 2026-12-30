// apple/stamp/src/icons.rs and apple/tool/src/build/module_pack.rs
#include "apple-icons.h"
#include "../driver/driver.h"
#include "../base/command.h"
#include "../base/file.h"

static struct slice string_field(struct json object, const char *name, struct slice fallback) {
    struct json word = json_member(&object, slice_of(name));
    return word.kind == JSON_STRING ? word.string : fallback;
}

static bool rgba(struct slice colour, struct slice *hex, struct slice *error) {
    bool valid = (colour.length == 4 || colour.length == 7 || colour.length == 9) && colour.at[0] == '#';
    struct builder digits = {};
    for (uint32_t i = 1; i < colour.length; ++i) {
        valid &= is_ascii_hex(colour.at[i]);
        put_byte(&digits, ascii_upper(colour.at[i]));
        if (colour.length == 4)
            put_byte(&digits, ascii_upper(colour.at[i]));
    }
    if (!valid) {
        *error = format("Use #RGB, #RRGGBB or #RRGGBBAA for background_color instead of {:?}.", colour);
        return false;
    }
    if (colour.length != 9)
        put_text(&digits, "FF");
    *hex = built(&digits);
    return true;
}

static struct json catalog_info(void) {
    return OBJECT({TEXT("author"), json_text(TEXT("xcode"))}, {TEXT("version"), json_u64(1)});
}

static struct json component(struct slice rgba, uint32_t offset) {
    return json_text(format("0x{}", slice_range(rgba, offset, offset + 2)));
}

static struct json launch_entry(struct slice hex, bool dark) {
    struct json channels = OBJECT({TEXT("red"), component(hex, 0)}, {TEXT("green"), component(hex, 2)},
                                  {TEXT("blue"), component(hex, 4)}, {TEXT("alpha"), component(hex, 6)});
    struct json colour = OBJECT({TEXT("color-space"), json_text(TEXT("srgb"))}, {TEXT("components"), channels});
    struct json appearances = json_array((struct json_list){});
    if (dark) {
        struct json night = OBJECT({TEXT("appearance"), json_text(TEXT("luminosity"))},
                                   {TEXT("value"), json_text(TEXT("dark"))});
        appearances = JSON_LIST(night);
    }
    return OBJECT({TEXT("idiom"), json_text(TEXT("universal"))}, {TEXT("appearances"), appearances},
                  {TEXT("color"), colour});
}

static bool launch_colour(struct json manifest, struct json *out, struct slice *error) {
    struct slice style = string_field(manifest, "userInterfaceStyle", TEXT(""));
    struct slice page = string_field(manifest, "background_color", TEXT("#fff"));
    struct json night = json_member(&manifest, TEXT("color_scheme_dark"));
    struct slice dark = string_field(night, "background_color", TEXT("#000"));
    bool light_only = slice_is(style, "light"), dark_only = slice_is(style, "dark");
    if (light_only)
        dark = page;
    if (dark_only) {
        dark = string_field(night, "background_color", string_field(manifest, "background_color", TEXT("#000")));
        page = dark;
    }
    struct slice light_hex, dark_hex;
    TRY(rgba(page, &light_hex, error));
    TRY(rgba(dark, &dark_hex, error));
    if (slice_is(light_hex, dark_only ? "000000FF" : "FFFFFFFF")
        && slice_is(dark_hex, light_only ? "FFFFFFFF" : "000000FF"))
        return true;
    struct json colours = JSON_LIST(launch_entry(light_hex, false), launch_entry(dark_hex, true));
    *out = OBJECT({TEXT("colors"), colours}, {TEXT("info"), catalog_info()});
    return true;
}

// apple/stamp/src/fs_confined.rs checks every component, including links back into the app.
bool apple_asset_path(struct slice app, struct slice source, struct slice *out) {
    struct slice path = app;
    EACH (part, path_components(source)) {
        if (part->kind == PATH_CURRENT)
            continue;
        if (part->kind != PATH_NORMAL || slice_contains(part->text, TEXT("\0")))
            return false;
        path = path_join(path, part->text);
        if (path_is_link(path))
            return false;
    }
    *out = path;
    return true;
}

static bool read_png(struct slice app, struct slice source, struct u8_list *png, struct slice *error) {
    struct slice path;
    if (!apple_asset_path(app, source, &path)) {
        *error = format("unsafe relative component in icon {:?}", source);
        return false;
    }
    if (!path_is_file(path)) {
        *error = format("expected a regular file for icon {:?}", source);
        return false;
    }
    struct file_options opts = {.read = true, .no_follow = true};
    struct file_error io;
    int32_t fd;
    if (!file_open(path, opts, &fd, &io)) {
        *error = format("Cannot open icon {:?}. {}", source, io.text);
        return false;
    }
    bool ok = file_read_from(fd, png, &io);
    file_close(fd);
    if (!ok)
        *error = format("Cannot read icon {:?}. {}", source, io.text);
    return ok;
}

static bool opaque_icon(struct u8_list png) {
    // Check dimensions before allocating the decoded picture.
    static const uint8_t size[8] = {0, 0, 4, 0, 0, 0, 4, 0};
    if (png.count < 24 || memcmp(png.at + 16, size, sizeof size))
        return false;
    struct slice reason;
    struct png_picture decoded;
    if (!png_read(text_of_bytes(png), PNG_TO_COLOR8, 0, &decoded, &reason)
        || decoded.width != 1024 || decoded.height != 1024)
        return false;
    if (decoded.colors == PNG_RGB || decoded.colors == PNG_GRAY)
        return true;
    if (decoded.colors != PNG_GRAY_ALPHA && decoded.colors != PNG_RGBA)
        return false;
    uint32_t channels = decoded.colors == PNG_GRAY_ALPHA ? 2 : 4;
    for (uint32_t i = channels - 1; i < decoded.pixels.count; i += channels)
        if (decoded.pixels.at[i] != 255)
            return false;
    return true;
}

static bool icon_set(struct apple_catalog *out, struct slice app, struct json set, struct slice name,
                     bool alternate, struct slice *error) {
    struct json icons = json_member(&set, TEXT("icons"));
    if (icons.kind == JSON_ARRAY) {
        EACH (icon, icons.array) {
            struct slice source = string_field(*icon, "src", TEXT(""));
            struct slice sizes = string_field(*icon, "sizes", TEXT(""));
            if (!slice_ends(slice_ascii_lower(source), TEXT(".png"))
                || (!slice_is(sizes, "1024x1024") && (!alternate || json_get(icon, TEXT("sizes")))))
                continue;
            if (alternate) {
                struct json type = json_member(icon, TEXT("type"));
                if (json_get(icon, TEXT("type")) && (type.kind != JSON_STRING || !slice_is(type.string, "image/png")))
                    continue;
                struct slice purpose = string_field(*icon, "purpose", TEXT(""));
                if (slice_list_has(slice_split_whitespace(purpose), TEXT("monochrome")))
                    continue;
            }
            struct u8_list png;
            TRY(read_png(app, source, &png, error));
            if (alternate && !opaque_icon(png))
                continue;
            PUSH(out, (struct apple_icon){name, png});
            return true;
        }
    }
    if (!alternate)
        return true;
    *error = format("For alternate_icons, supply an opaque 1024x1024 PNG in the icons list for {}.", name);
    return false;
}

bool apple_catalog_read(struct slice app, struct json manifest, struct apple_catalog *out, struct slice *error) {
    *out = (struct apple_catalog){};
    TRY(launch_colour(manifest, &out->launch, error));
    struct json sets = json_member(&manifest, TEXT("alternate_icons"));
    bool alternate = sets.kind == JSON_ARRAY && sets.array.count;
    TRY(icon_set(out, app, manifest, TEXT("AppIcon"), alternate, error));
    if (!alternate)
        return true;
    struct slice_set seen = {};
    slice_set_add(&seen, TEXT("appicon"));
    EACH (set, sets.array) {
        struct slice name = string_field(*set, "name", TEXT(""));
        bool valid = name.length && name.length <= 128 && is_ascii_letter(name.at[0]);
        for (uint32_t i = 1; i < name.length; ++i)
            valid &= is_ascii_alphanumeric(name.at[i]);
        if (!valid || !slice_set_add(&seen, slice_ascii_lower(name))) {
            *error = format("Choose a unique alternate_icons name instead of {:?}. AppIcon is reserved and case is ignored.", name);
            return false;
        }
        TRY(icon_set(out, app, *set, name, true, error));
    }
    return true;
}

static bool write_set(struct slice path, struct json contents, struct u8_list *png, struct slice *error) {
    struct file_error io;
    if (!directory_make(path, &io)
        || !file_write_text(path_join(path, TEXT("Contents.json")), json_print(contents), &io)
        || (png && !file_write(path_join(path, TEXT("Icon.png")), *png, &io))) {
        *error = format("{}: {}", path, io.text);
        return false;
    }
    return true;
}

bool apple_icons(struct slice app, struct slice destination, bool *written, struct slice *error) {
    *written = false;
    struct manifest manifest;
    TRY(manifest_read(app, &manifest, error));
    struct apple_catalog catalog;
    TRY(apple_catalog_read(app, manifest.json, &catalog, error));
    if (!catalog.count && catalog.launch.kind == JSON_NULL)
        return true;
    struct file_error io;
    if (path_is_link(destination) || path_exists(destination)) {
        *error = format("Use a fresh asset catalogue path for {}.", destination);
        return false;
    }
    if (!directory_make_all(destination, &io)) {
        *error = format("{}: {}", destination, io.text);
        return false;
    }
    if (catalog.launch.kind != JSON_NULL)
        TRY(write_set(path_join(destination, TEXT("LaunchBackground.colorset")), catalog.launch, nullptr, error));
    struct json image = OBJECT({TEXT("filename"), json_text(TEXT("Icon.png"))},
                               {TEXT("idiom"), json_text(TEXT("universal"))},
                               {TEXT("platform"), json_text(TEXT("ios"))},
                               {TEXT("size"), json_text(TEXT("1024x1024"))});
    struct json contents = OBJECT({TEXT("images"), JSON_LIST(image)}, {TEXT("info"), catalog_info()});
    EACH (icon, catalog) {
        struct slice set = path_join(destination, format("{}.appiconset", icon->name));
        TRY(write_set(set, contents, &icon->png, error));
    }
    *written = true;
    return true;
}
