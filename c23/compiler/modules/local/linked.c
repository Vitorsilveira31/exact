// modules/schema/src/local/linked.rs
#include "../modules.h"

// linked.rs:10-33
bool linked_includes(const struct json *manifest, struct slice member) {
    struct json workspaces = json_member(manifest, TEXT("workspaces"));
    struct json_list *patterns = json_is_array(&workspaces);
    struct json packages;
    if (!patterns) {
        packages = json_member(&workspaces, TEXT("packages"));
        patterns = json_is_array(&packages);
    }
    if (!patterns)
        return false;
    bool included = false;
    for (uint32_t i = 0; i < patterns->count; i++) {
        struct slice pattern;
        if (!json_is_text(&patterns->at[i], &pattern))
            continue;
        bool include = !slice_starts(pattern, TEXT("!"));
        if (!include)
            pattern = slice_from(pattern, 1);
        struct slice rest;
        if (slice_strip_prefix(pattern, TEXT("./"), &rest))
            pattern = rest;
        while (pattern.length && pattern.at[pattern.length - 1] == '/')
            pattern.length--;
        if (glob_matches(pattern, member))
            included = include;
    }
    return included;
}

// The folder `path` resolved through links, as `canonicalize` gives it.
static bool real_path(struct slice path, struct slice *out, struct slice *error) {
    struct file_error failure = {};
    if (path_canonical(path, out, &failure))
        return true;
    *error = format("{}: {}", path, failure.text);
    return false;
}

// Whether the folder `root` is a workspace whose `package.json` lists `member` and, when `bound` is
// given, lies below it.
static bool linked_workspace(struct slice root, struct slice member, struct slice_option bound) {
    if (bound.some && !path_starts_with(root, bound.value))
        return false;
    struct slice file, error;
    if (!local_child(root, TEXT("package.json"), &file, &error))
        return false;
    struct u8_list bytes = {};
    struct file_error failure = {};
    if (!file_read(file, &bytes, &failure))
        return false;
    // `serde_json::from_slice` refuses bytes that are not UTF-8 anywhere in the file.
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text))
        return false;
    struct json manifest = {};
    if (!json_parse(text, &manifest, &error))
        return false;
    return linked_includes(&manifest, member);
}

// linked.rs:38-66
bool linked_module(struct slice app, struct slice slug, struct slice_option bound, struct slice *out,
                   struct slice *error) {
    struct slice modules;
    if (!local_child(app, TEXT("modules"), &modules, error))
        return false;
    struct slice dir = path_join(modules, slug);
    if (!path_is_link(dir))
        return local_child(modules, slug, out, error);
    struct slice real_app, target;
    if (!real_path(app, &real_app, error) || !real_path(dir, &target, error))
        return false;
    // The first folder above the app, from the nearest, that is a workspace which lists the app.
    struct slice_list ancestors = path_ancestors(real_app);
    struct slice base = real_app;
    for (uint32_t i = 1; i < ancestors.count; i++) {
        struct slice root = ancestors.at[i];
        struct slice member = path_strip_prefix(real_app, root).value;
        if (linked_workspace(root, member, bound)) {
            base = root;
            break;
        }
    }
    if (path_starts_with(target, base) && !path_starts_with(real_app, target)) {
        *out = dir;
        return true;
    }
    *error = format(
        "{}: a module can be a link only to a module in the app's npm workspace, not to {}. List the app "
        "in the `workspaces` of a package.json above both, or copy the module here",
        dir, target);
    return false;
}
