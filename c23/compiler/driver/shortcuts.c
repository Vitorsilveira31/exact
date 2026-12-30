// contract/cli/src/shortcuts.rs
#include "driver.h"

static bool shortcuts_windows_host(struct slice app_root, const struct manifest *manifest);
static struct compile_error_list shortcuts_game_shortcut_warnings(const struct ast_file *file,
                                                                  struct slice app_root,
                                                                  struct slice_option host);

// A member of `json`, or null when `json` is null or lacks it.
static const struct json *shortcuts_member(const struct json *json, struct slice key) {
    return json ? json_get(json, key) : nullptr;
}

// The refusal of the analyzer as a warning.
static struct compile_error shortcuts_warning(struct analyze_error error) {
    struct compile_error warning = compile_error_from_analyze_error(error);
    warning.pass = TEXT("warning");
    return warning;
}

// The `app.json` declares `host.windows`.
static bool shortcuts_declares_windows(const struct json *json) {
    return shortcuts_member(shortcuts_member(json, TEXT("host")), TEXT("windows")) != nullptr;
}

// Whether the manifest's own JSON carries web shortcuts or a head script that reads the keys.
static bool shortcuts_own_web(const struct manifest *manifest) {
    const struct json *host = shortcuts_member(&manifest->json, TEXT("host"));
    const struct json *web = shortcuts_member(host, TEXT("web"));
    return shortcuts_member(&manifest->json, TEXT("web_shortcuts")) != nullptr
           || shortcuts_member(web, TEXT("head")) != nullptr;
}

// A warning that the keys file is stale or missing, about `keys`.
static struct compile_error shortcuts_stale_keys(struct slice keys, struct slice message) {
    return (struct compile_error){
        .pass = TEXT("warning"),
        .id = TEXT("analyze-shortcut-keys-stale"),
        .message = message,
        .file = {true, keys},
    };
}

// shortcuts.rs:29-62
struct compile_error_list shortcuts_shortcut_warnings_with_manifest(const struct ast_file *file,
                                                                    struct slice app_root,
                                                                    const struct manifest *manifest,
                                                                    struct slice_option host) {
    struct compile_error_list out = {};
    if (!shortcuts_declares_shortcuts(file))
        return out;
    if (shortcuts_windows_host(app_root, manifest)) {
        struct analyze_error_list errors = shortcuts_check_windows_shortcuts(file);
        EACH (error, errors)
            PUSH(&out, shortcuts_warning(*error));
    }
    // A script in the page's head may read the keys.
    if (host.some && slice_is(host.value, "web") && !(manifest && shortcuts_own_web(manifest))) {
        struct analyze_error_option web = shortcuts_check_web_shortcuts(file);
        if (web.some)
            PUSH(&out, shortcuts_warning(web.value));
    }
    EXTEND(&out, shortcuts_game_shortcut_warnings(file, app_root, host));
    return out;
}

// shortcuts.rs:66-72
// Whether the app has a Windows host: `app.json` declares `host.windows`, or the app has a
// Windows crate (`windows/Cargo.toml`) to build one.
static bool shortcuts_windows_host(struct slice app_root, const struct manifest *manifest) {
    if (path_is_file(path_join(app_root, TEXT("windows/Cargo.toml"))))
        return true;
    if (manifest)
        return shortcuts_declares_windows(&manifest->json);
    struct manifest parsed = {};
    struct slice error;
    return manifest_read(app_root, &parsed, &error) && shortcuts_declares_windows(&parsed.json);
}

// shortcuts.rs:74-111
static struct compile_error_list shortcuts_game_shortcut_warnings(const struct ast_file *file,
                                                                  struct slice app_root,
                                                                  struct slice_option host) {
    struct slice keys = path_join(app_root, TEXT(".shells/keys.json"));
    struct compile_error_list out = {};
    // A game built before its GPU build wrote the keys: say so, rather
    // than check against none.
    if (!path_is_file(keys)) {
        if (path_is_file(path_join(app_root, TEXT(".shells/surfaces.json"))))
            PUSH(&out, shortcuts_stale_keys(
                           keys, TEXT("no .shells/keys.json, so button shortcuts are not checked against the "
                                      "game's `Actions`; a web or native build writes it")));
        return out;
    }
    struct analyze_error_list errors = shortcuts_check_shortcut_keys(file, surface_keys(app_root), host);
    EACH (error, errors)
        PUSH(&out, shortcuts_warning(*error));
    struct slice_option newer = surface_newer_rust_than(app_root, TEXT(".shells/keys.json"));
    if (newer.some)
        PUSH(&out,
             shortcuts_stale_keys(keys, format(".shells/keys.json is older than {}: it names the keys of the "
                                               "game's last GPU build; a web or native build rewrites it",
                                               newer.value)));
    return out;
}
