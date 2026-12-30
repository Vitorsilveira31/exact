// contract/cli/src/native/packages.rs
#include "../driver.h"

static bool packages_implementation_for(struct slice app_root, struct slice name, struct slice root,
                                        struct slice target, const struct json *manifest,
                                        struct slice_slice_json_triple_option *out, struct slice *error);

// The module `package` installed above `app_root`: its directory and the JSON of the file its
// `exports` entry for the subpath names. None when any of these is missing.
static struct slice_json_pair_option packages_module_at(struct slice app_root, struct slice package) {
    struct slice_list parts = slice_split(package, TEXT("/"));
    uint32_t take = slice_starts(package, TEXT("@")) ? 2 : 1;
    if (parts.count < take)
        return (struct slice_json_pair_option){};
    struct slice name = slice_join(SUBLIST(parts, 0, take), TEXT("/"));
    struct slice subpath = slice_join(SUBLIST(parts, take, parts.count), TEXT("/"));
    struct slice_json_pair_option located_package = package_views_located(app_root, name);
    if (!located_package.some)
        return (struct slice_json_pair_option){};
    struct slice dir = located_package.value.first;
    struct json_option manifest = package_views_read(path_join(dir, TEXT("package.json")));
    if (!manifest.some)
        return (struct slice_json_pair_option){};
    struct slice key = subpath.length == 0 ? TEXT(".") : format("./{}", subpath);
    struct json exports = json_member(&manifest.value, TEXT("exports"));
    struct slice_option export = resolve_export(&exports, key);
    if (!export.some)
        return (struct slice_json_pair_option){};
    struct slice file = path_join(dir, export.value);
    struct slice_option parent = path_parent(file);
    if (!parent.some)
        return (struct slice_json_pair_option){};
    struct json_option json = package_views_read(file);
    if (!json.some)
        return (struct slice_json_pair_option){};
    return (struct slice_json_pair_option){true, {parent.value, json.value}};
}

// `covers` in the Rust: an implementation, of `name` (before any `@version`), for `target`.
static bool packages_covers(const struct json *json, struct slice name, struct slice target) {
    struct json kind = json_member(json, TEXT("kind"));
    struct slice kind_text;
    if (!json_is_text(&kind, &kind_text) || !slice_is(kind_text, "implementation"))
        return false;
    struct json implements = json_member(json, TEXT("implements"));
    struct slice implements_text;
    bool implements_name = false;
    if (json_is_text(&implements, &implements_text)) {
        struct slice before = implements_text;
        if (slice_rsplit_once(implements_text, TEXT("@"), &before, nullptr))
            implements_name = slice_equal(before, name);
        else
            implements_name = slice_equal(implements_text, name);
    }
    if (!implements_name)
        return false;
    struct json targets = json_member(json, TEXT("targets"));
    struct json_list *list = json_is_array(&targets);
    if (!list)
        return false;
    EACH (item, *list) {
        struct slice text;
        if (json_is_text(item, &text) && slice_equal(text, target))
            return true;
    }
    return false;
}

// packages.rs:199-278
// The implementation of interface `name` bound for `target`, with its directory: LLP 1133.001
// D4's order.
static bool packages_implementation_for(struct slice app_root, struct slice name, struct slice root,
                                        struct slice target, const struct json *manifest,
                                        struct slice_slice_json_triple_option *out, struct slice *error) {
    struct json implementations = json_member(manifest, TEXT("implementations"));
    struct json by_name = json_member(&implementations, name);
    struct json named_value = json_member(&by_name, target);
    struct slice named;
    if (json_is_text(&named_value, &named)) {
        struct slice_json_pair_option found = packages_module_at(app_root, named);
        if (found.some && packages_covers(&found.value.second, name, target)) {
            *out =
                (struct slice_slice_json_triple_option){true, {named, found.value.first, found.value.second}};
            return true;
        }
        *out = (struct slice_slice_json_triple_option){};
        *error = format(
            "bake-implementation-missing: app.json names {} for {} on {}, and {}", named, name, target,
            found.some ? format("it does not implement it for {}", target) : TEXT("it is not installed"));
        return false;
    }
    struct slice_list dependencies = package_views_dependencies(app_root);
    struct slice_slice_json_triple direct[2] = {};
    uint32_t direct_count = 0;
    EACH (dependency, dependencies) {
        if (slice_equal(*dependency, name))
            continue;
        struct slice_json_pair_option candidate = packages_module_at(app_root, *dependency);
        if (!candidate.some || !packages_covers(&candidate.value.second, name, target))
            continue;
        direct[direct_count++] =
            (struct slice_slice_json_triple){*dependency, candidate.value.first, candidate.value.second};
        if (direct_count == 2)
            break;
    }
    if (direct_count > 1) {
        *out = (struct slice_slice_json_triple_option){};
        *error =
            format("bake-implementation-ambiguous: {} and {} each implement {} for {}; name one in app.json: "
                   "\"implementations\": {{ \"{}\": {{ \"{}\": \"{}\" }} }}",
                   direct[0].first, direct[1].first, name, target, name, target, direct[0].first);
        return false;
    }
    if (direct_count == 1) {
        *out = (struct slice_slice_json_triple_option){true, direct[0]};
        return true;
    }
    struct json_option root_manifest = package_views_read(path_join(root, TEXT("package.json")));
    if (!root_manifest.some) {
        *out = (struct slice_slice_json_triple_option){};
        return true;
    }
    struct json root_exports = json_member(&root_manifest.value, TEXT("exports"));
    struct slice_json_map *exports = json_is_object(&root_exports);
    if (exports) {
        EACH (entry, *exports) {
            if (slice_equal(entry->key, TEXT(".")))
                continue;
            struct slice_option file = resolve_export(&root_exports, entry->key);
            if (!file.some)
                continue;
            struct slice path = path_join(root, file.value);
            struct json_option json = package_views_read(path);
            struct slice_option dir = path_parent(path);
            if (!json.some || !dir.some || !slice_ends(file.value, TEXT("exact.json"))
                || !packages_covers(&json.value, name, target))
                continue;
            struct slice suffix = entry->key;
            slice_strip_prefix(entry->key, TEXT("."), &suffix);
            *out = (struct slice_slice_json_triple_option){
                true, {format("{}{}", name, suffix), dir.value, json.value}};
            return true;
        }
    }
    *out = (struct slice_slice_json_triple_option){};
    return true;
}

// The one-error list that `refuse` in the Rust builds: the id is the message up to its first colon.
static struct compile_error_list packages_refuse(struct slice path, struct slice message) {
    struct slice id = message;
    slice_split_once(message, TEXT(":"), &id, nullptr);
    struct compile_error_list errors = {};
    PUSH(&errors, ((struct compile_error){
                      .pass = TEXT("bake"),
                      .id = id,
                      .message = message,
                      .file = {true, path},
                  }));
    return errors;
}

// packages.rs:309-371
bool packages_implementation_imports(struct slice path, struct slice app_root, struct plan *plan,
                                     const struct json *manifest, struct compile_error_list *error) {
    for (uint32_t index = 0; index < plan->modules.count; index++) {
        struct modules_row *row = &plan->modules.at[index];
        struct json sub = {};
        struct slice parse_error;
        if (!json_parse(plan_str(plan, row->substitute), &sub, &parse_error))
            sub = (struct json){};
        struct json owner_value = json_member(&sub, TEXT("owner"));
        struct slice owner;
        if (!json_is_text(&owner_value, &owner))
            continue;
        struct slice interface = plan_str(plan, row->package);
        struct slice_json_pair_option located_root = package_views_located(app_root, interface);
        if (!located_root.some)
            continue;
        struct slice root = located_root.value.first;
        struct slice_list overrides = {};
        struct json targets = json_member(&sub, TEXT("implementationTargets"));
        struct json_list targets_list = {};
        struct json_list *found_targets = json_is_array(&targets);
        if (found_targets)
            targets_list = *found_targets;
        EACH (target_value, targets_list) {
            struct slice target;
            if (!json_is_text(target_value, &target))
                continue;
            struct slice_slice_json_triple_option selected;
            struct slice refusal;
            if (!packages_implementation_for(app_root, interface, root, target, manifest, &selected,
                                             &refusal)) {
                *error = packages_refuse(path, refusal);
                return false;
            }
            if (selected.some && slice_equal(selected.value.first, owner))
                continue;
            struct json implementations = json_member(manifest, TEXT("implementations"));
            struct json per_interface = json_member(&implementations, interface);
            struct json per_target = json_member(&per_interface, target);
            if (per_target.kind == JSON_STRING) {
                PUSH(&overrides, target);
            } else {
                struct slice bound = selected.some ? selected.value.first : TEXT("none");
                *error = packages_refuse(
                    path,
                    format(
                        "bake-implementation-unbound: import `{}` from `{}` covers {}, but `{}` binds `{}`; "
                        "bind `{}` in app.json or remove the import",
                        plan_str(plan, row->declared), owner, target, interface, bound, owner));
                return false;
            }
        }
        if (overrides.count > 0) {
            json_set(&sub, TEXT("implementationOverrides"), json_texts(overrides));
            plan_set_module_substitute(plan, index, json_print(sub));
        }
    }
    return true;
}
