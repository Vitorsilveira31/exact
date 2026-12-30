// contract/cli/src/surface.rs
#include "driver.h"

// The newest Rust file found so far: its modification time in nanoseconds, and its path.
struct surface_newest {
    bool some;
    int64_t at;
    struct slice path;
};

// A refusal of the analyze pass about the surface declarations at `path`.
static struct compile_error surface_refusal(struct slice path, struct slice message) {
    return (struct compile_error){.pass = TEXT("analyze"),
                                  .id = TEXT("analyze-surface-declaration"),
                                  .message = message,
                                  .file = {true, path}};
}

static void surface_newest_rust(struct slice dir, struct surface_newest *best);

// surface.rs:9-46
bool surface_arguments(struct slice app_root, struct slice_slice_list_map_option *out,
                       struct compile_error *error) {
    struct slice path = path_join(app_root, SURFACE_ARGUMENTS_FILE);
    struct u8_list bytes = {};
    struct file_error failure = {};
    if (!file_read(path, &bytes, &failure)) {
        if (failure.kind == FILE_NOT_FOUND) {
            *out = (struct slice_slice_list_map_option){};
            return true;
        }
        *error = surface_refusal(path, failure.text);
        return false;
    }
    struct json json = {};
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(bytes), &json, &parse_error)) {
        *error = surface_refusal(path, parse_error);
        return false;
    }
    struct slice expected =
        TEXT("expected surface names mapped to argument declarations with a `name` string");
    struct slice_json_map *surfaces = json_is_object(&json);
    if (!surfaces) {
        *error = surface_refusal(path, expected);
        return false;
    }
    struct slice_slice_list_map declarations = {};
    EACH (surface, *surfaces) {
        struct json_list *args = json_is_array(&surface->value);
        if (!args) {
            *error = surface_refusal(path, expected);
            return false;
        }
        struct slice_list fields = {};
        EACH (arg, *args) {
            struct json *name = json_get(arg, TEXT("name"));
            struct slice text = {};
            if (!name || !json_is_text(name, &text)) {
                *error = surface_refusal(path, expected);
                return false;
            }
            PUSH(&fields, text);
        }
        slice_slice_list_map_put(&declarations, surface->key, fields);
    }
    *out = (struct slice_slice_list_map_option){true, declarations};
    return true;
}

// surface.rs:52-57
// The keys each surface's `Actions` bind (`.shells/keys.json`, written by
// the game's last GPU build beside `surfaces.json`), each with the actions
// it drives; empty without one. It feeds a warning only, so an unreadable
// file is none.
struct slice_slice_slice_list_map_map surface_keys(struct slice app_root) {
    struct u8_list bytes = {};
    struct file_error failure = {};
    if (!file_read(path_join(app_root, TEXT(".shells/keys.json")), &bytes, &failure))
        return (struct slice_slice_slice_list_map_map){};
    struct json json = {};
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(bytes), &json, &parse_error))
        return (struct slice_slice_slice_list_map_map){};
    struct slice_json_map *surfaces = json_is_object(&json);
    if (!surfaces)
        return (struct slice_slice_slice_list_map_map){};
    struct slice_slice_slice_list_map_map keys = {};
    EACH (surface, *surfaces) {
        struct slice_json_map *actions = json_is_object(&surface->value);
        if (!actions)
            return (struct slice_slice_slice_list_map_map){};
        struct slice_slice_list_map binds = {};
        EACH (action, *actions) {
            struct json_list *names = json_is_array(&action->value);
            if (!names)
                return (struct slice_slice_slice_list_map_map){};
            struct slice_list list = {};
            EACH (name, *names) {
                struct slice text = {};
                if (!json_is_text(name, &text))
                    return (struct slice_slice_slice_list_map_map){};
                PUSH(&list, text);
            }
            slice_slice_list_map_put(&binds, action->key, list);
        }
        slice_slice_slice_list_map_map_put(&keys, surface->key, binds);
    }
    return keys;
}

// Keeps in `best` the newest `.rs` file or `Cargo.toml` under `dir`, recursively.
static void surface_newest_rust(struct slice dir, struct surface_newest *best) {
    struct directory_entry_list entries = {};
    struct file_error failure = {};
    if (!directory_entries(dir, &entries, &failure))
        return;
    EACH (entry, entries) {
        if (path_is_directory(entry->path)) {
            surface_newest_rust(entry->path, best);
            continue;
        }
        struct slice_option extension = path_extension(entry->path);
        bool rust = (extension.some && slice_is(extension.value, "rs"))
                    || path_ends_with(entry->path, TEXT("Cargo.toml"));
        struct file_information info = {};
        if (!rust || !file_link_status(entry->path, &info, &failure))
            continue;
        if (!best->some || info.modified > best->at
            || (info.modified == best->at && path_order(entry->path, best->path) < 0))
            *best = (struct surface_newest){true, info.modified, entry->path};
    }
}

// surface.rs:68-95
// The game Rust newer than the declaration at `declaration` (relative to
// the app's root), when some is.
struct slice_option surface_newer_rust_than(struct slice app_root, struct slice declaration) {
    struct file_information declared = {};
    struct file_error failure = {};
    if (!file_status(path_join(app_root, declaration), &declared, &failure))
        return (struct slice_option){};
    struct surface_newest best = {};
    surface_newest_rust(path_join(app_root, TEXT("logic")), &best);
    if (best.some && best.at > declared.modified)
        return (struct slice_option){true, best.path};
    return (struct slice_option){};
}
