// contract/cli/src/sources/home.rs
#include "../driver.h"

// The path as it is on disk, or as it was given when that cannot be read.
static struct slice home_canonical(struct slice path) {
    struct slice out = {};
    struct file_error failure = {};
    return path_canonical(path, &out, &failure) ? out : path;
}

// `path` below `base`, with `\` written as `/`.
static struct slice_option home_relative(struct slice path, struct slice base) {
    struct slice_option rest = path_strip_prefix(path, base);
    if (!rest.some)
        return rest;
    return (struct slice_option){true, slice_replace(rest.value, TEXT("\\"), TEXT("/"))};
}

// The name in the `package.json` of `dir`, when it reads as a manifest with a text `name`. When
// `bounded`, the manifest must canonicalize inside the app or inside `root`.
static struct slice_option home_package_name(struct slice dir, struct slice app, struct slice_option root,
                                             bool bounded) {
    struct slice manifest = path_join(dir, TEXT("package.json"));
    if (bounded) {
        struct slice canonical = {};
        struct file_error failure = {};
        if (!path_canonical(manifest, &canonical, &failure))
            return (struct slice_option){};
        if (!path_starts_with(canonical, app) && !(root.some && path_starts_with(canonical, root.value)))
            return (struct slice_option){};
        manifest = canonical;
    }
    struct slice text = {};
    struct file_error failure = {};
    if (!file_read_text(manifest, &text, &failure))
        return (struct slice_option){};
    struct json value = {};
    struct slice parse_error = {};
    if (!json_parse(text, &value, &parse_error))
        return (struct slice_option){};
    struct json name = json_member(&value, TEXT("name"));
    struct slice name_text = {};
    if (!json_is_text(&name, &name_text))
        return (struct slice_option){};
    return (struct slice_option){true, name_text};
}

// home.rs:20-22
struct slice_option home(struct slice path, const struct resolve_origin *origin, struct slice app_root) {
    struct slice_slice_slice_pair_option_pair_option named = home_named_home(path, origin, app_root, false);
    if (!named.some)
        return (struct slice_option){};
    return (struct slice_option){true, named.value.first};
}

// home.rs:28-86
struct slice_slice_slice_pair_option_pair_option home_named_home(struct slice path,
                                                                 const struct resolve_origin *origin,
                                                                 struct slice app_root, bool bounded) {
    struct slice file = home_canonical(path);
    struct slice app = home_canonical(app_root);
    // A directory above a linked package's root is none of the package's.
    struct slice_option root = {};
    if (origin->kind == RESOLVE_ORIGIN_PACKAGE)
        root = (struct slice_option){true, origin->package.root};
    struct slice_list ancestors = path_ancestors(file);
    for (uint32_t i = 1; i < ancestors.count; i++) {
        struct slice dir = ancestors.at[i];
        // The app's own directory and those above it are no package of it,
        // unless the package holds the app (a package's own test app).
        bool ours = root.some && path_starts_with(dir, root.value);
        if (!ours && path_starts_with(app, dir))
            break;
        struct slice_option name = home_package_name(dir, app, root, bounded);
        struct slice_option rest = home_relative(file, dir);
        if (name.some && rest.some)
            return (struct slice_slice_slice_pair_option_pair_option){
                true, {format("{}/{}", name.value, rest.value), {true, {name.value, dir}}}};
        if (root.some && path_same(root.value, dir))
            break;
    }
    struct slice_option rest = home_relative(file, app);
    if (rest.some)
        return (struct slice_slice_slice_pair_option_pair_option){true, {rest.value, {}}};
    if (origin->kind == RESOLVE_ORIGIN_BUILTIN || origin->kind == RESOLVE_ORIGIN_PINNED)
        return (struct slice_slice_slice_pair_option_pair_option){true, {file, {}}};
    return (struct slice_slice_slice_pair_option_pair_option){};
}

// home.rs:94-106
struct slice_option home_linked_home(struct slice given, const struct resolve_origin *origin,
                                     struct slice app_root) {
    if (origin->kind == RESOLVE_ORIGIN_PACKAGE)
        return (struct slice_option){};
    struct file_error failure = {};
    struct slice app = {};
    if (!path_canonical(app_root, &app, &failure))
        return (struct slice_option){};
    // A bare file name's directory is the working one, as `app_root`'s is.
    struct slice_option parent = path_parent(given);
    struct slice dir_given = parent.some && parent.value.length ? parent.value : TEXT(".");
    struct slice dir = {};
    if (!path_canonical(dir_given, &dir, &failure))
        return (struct slice_option){};
    struct slice_option leaf = path_file_name(given);
    if (!leaf.some)
        return (struct slice_option){};
    return home_relative(path_join(dir, leaf.value), app);
}

// home.rs:110-126
struct compile_error_list loader_reference_error(const struct loader *self, struct compile_error error,
                                                 const struct resolve_origin *from,
                                                 struct unreadable_option unreadable) {
    struct slice_option target = {};
    if (unreadable.some) {
        switch (unreadable.value.kind) {
        case UNREADABLE_PATH: {
            struct slice_option root = resolve_origin_root(from, self->app_root);
            if (root.some && path_starts_with(unreadable.value.path, root.value))
                target = home(unreadable.value.path, from, self->app_root);
            break;
        }
        case UNREADABLE_EXPORT:
            target = (struct slice_option){true, unreadable.value.export};
            break;
        }
    }
    if (target.some && !map_public_path(target.value))
        target = (struct slice_option){};
    struct compile_error_list out = {};
    PUSH(&out, helpers_unreadable_target(error, target));
    return out;
}
