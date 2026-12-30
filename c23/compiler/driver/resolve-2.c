// contract/cli/src/resolve.rs
#include "driver.h"

static const struct slice DEPENDENCY_KEYS[] = {TEXT("dependencies"), TEXT("devDependencies"),
                                               TEXT("optionalDependencies"), TEXT("peerDependencies")};
static const struct slice CONDITIONS[] = {TEXT("contract"), TEXT("default")};

// The lookup of a manifest, made at most once: `Option<Option<(PathBuf, Value)>>`.
struct declared_cache {
    bool computed;
    struct slice_json_pair_option found;
};

// The directories from `dir` up to `boundary`, nearest first.
static struct slice_list resolve_within_boundary(struct slice dir, struct slice_option boundary) {
    struct slice_list ancestors = path_ancestors(dir);
    struct slice_list out = {};
    EACH (ancestor, ancestors) {
        if (boundary.some && !path_starts_with(*ancestor, boundary.value))
            break;
        PUSH(&out, *ancestor);
    }
    return out;
}

static bool resolve_bad_segment(struct slice part) {
    return part.length == 0 || slice_is(part, ".") || slice_is(part, "..");
}

static bool resolve_same_parent(struct slice a, struct slice b) {
    struct slice_option parent_a = path_parent(a);
    struct slice_option parent_b = path_parent(b);
    return parent_a.some == parent_b.some && (!parent_a.some || path_same(parent_a.value, parent_b.value));
}

// What the package's `exports` maps `.` to, else `./index.contract`.
static struct slice resolve_root_entry(const struct json *manifest) {
    struct json exports = json_member(manifest, TEXT("exports"));
    struct slice_option entry = resolve_entry(&exports, TEXT(""));
    return entry.some ? entry.value : TEXT("./index.contract");
}

static bool resolve_has_dot_key(const struct json *exports) {
    struct slice_json_map *members = json_is_object(exports);
    if (!members)
        return false;
    EACH (member, *members)
        if (slice_starts(member->key, TEXT(".")))
            return true;
    return false;
}

static struct slice_json_pair_option resolve_cached_declared(struct declared_cache *cache,
                                                             struct active_policy *policy, struct slice dir,
                                                             struct slice name,
                                                             struct slice_option boundary) {
    if (!cache->computed) {
        cache->computed = true;
        cache->found = resolve_declared(policy, dir, name, boundary);
    }
    return cache->found;
}

// resolve.rs:457-475
struct slice resolve_package_boundary(struct active_policy *policy, struct slice spec, struct slice dir,
                                      struct slice boundary, struct slice importer,
                                      struct slice_option workspace) {
    uint32_t slashes = slice_starts(spec, TEXT("@")) ? 1 : 0;
    struct slice name = spec;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < spec.length; i++) {
        if (spec.at[i] != '/')
            continue;
        if (seen == slashes) {
            name = slice_to(spec, i);
            break;
        }
        seen++;
    }
    if (workspace.some && path_starts_with(dir, workspace.value)
        && resolve_declared(policy, importer, name, (struct slice_option){true, importer}).some)
        return workspace.value;
    return boundary;
}

// resolve.rs:479-481
bool resolve_member_declares(struct slice member, struct slice name) {
    return resolve_declared(nullptr, member, name, (struct slice_option){true, member}).some;
}

// resolve.rs:486-516
struct slice_json_pair_option resolve_declared(struct active_policy *policy, struct slice dir,
                                               struct slice name, struct slice_option boundary) {
    struct slice_list roots = resolve_within_boundary(dir, boundary);
    EACH (ancestor, roots) {
        struct file_error error = {};
        struct slice text = {};
        struct slice path = path_join(*ancestor, TEXT("package.json"));
        if (boundary.some) {
            struct slice canonical = {};
            if (!path_canonical(path, &canonical, &error) || !path_starts_with(canonical, boundary.value))
                continue;
            if (!resolve_read_under_in(policy, boundary.value, canonical, &text, &error))
                continue;
        } else if (!file_read_text(path, &text, &error)) {
            continue;
        }
        struct json manifest = {};
        struct slice parse_error = {};
        if (!json_parse(text, &manifest, &parse_error))
            continue;
        for (size_t i = 0; i < sizeof DEPENDENCY_KEYS / sizeof *DEPENDENCY_KEYS; i++) {
            struct json section = json_member(&manifest, DEPENDENCY_KEYS[i]);
            struct json *version = json_get(&section, name);
            if (version)
                return (struct slice_json_pair_option){true, {*ancestor, json_clone(*version)}};
        }
    }
    return (struct slice_json_pair_option){};
}

// resolve.rs:520-728
bool resolve_package(struct active_policy *policy, struct slice spec, struct slice dir,
                     struct slice_list *consulted, struct slice_option boundary, bool pins,
                     struct unreadable_option *unreadable, struct resolve_resolved *out,
                     struct slice_slice_pair *error) {
    struct slice_list parts = slice_split(spec, TEXT("/"));
    bool scoped = slice_starts(spec, TEXT("@"));
    uint32_t take = scoped ? 2 : 1;
    bool malformed = parts.count < take;
    EACH (part, parts)
        malformed = malformed || resolve_bad_segment(*part);
    if (malformed) {
        *error =
            (struct slice_slice_pair){TEXT("contract-use-path"), format("`{}` is not a package name", spec)};
        return false;
    }
    struct slice name = slice_join(SUBLIST(parts, 0, take), TEXT("/"));
    struct slice sub = slice_join(SUBLIST(parts, take, parts.count), TEXT("/"));
    struct slice_option pinned = {};
    struct slice short_name = {};
    if (pins && slice_strip_prefix(name, TEXT("@exact/"), &short_name))
        pinned = (struct slice_option){
            true, path_join(resolve_pinned_declarations(), format("{}.json", short_name))};

    // A selected local workspace override may be linked within the app.
    // Pinned imports without an override do not read package manifests.
    struct slice_list roots = resolve_within_boundary(dir, boundary);
    struct declared_cache cache = {};
    struct slice_list nearer = {};
    struct slice_option found = {};
    EACH (ancestor, roots) {
        struct slice candidate = path_join(path_join(*ancestor, TEXT("node_modules")), name);
        struct slice manifest = path_join(candidate, TEXT("package.json"));
        bool allowed = !pinned.some;
        if (!allowed && path_is_link(candidate)) {
            struct slice_json_pair_option declared_here =
                resolve_cached_declared(&cache, policy, dir, name, boundary);
            struct slice version = {};
            allowed = declared_here.some && json_is_text(&declared_here.value.second, &version)
                      && slice_starts(version, TEXT("workspace:"));
        }
        if (allowed && path_is_file(manifest)) {
            found = (struct slice_option){true, candidate};
            break;
        }
        PUSH(&nearer, manifest);
    }
    if (!found.some && pinned.some) {
        struct slice key = pinned.value;
        if (sub.length == 0 && path_is_file(key)) {
            struct slice canonical = {};
            struct file_error canonical_error = {};
            if (!path_canonical(key, &canonical, &canonical_error))
                canonical = key;
            if (boundary.some && !resolve_same_parent(canonical, key)) {
                *error = resolve_outside(spec);
                return false;
            }
            *out = (struct resolve_resolved){.key = canonical,
                                             .origin = {.kind = RESOLVE_ORIGIN_PINNED, .pinned = name}};
            return true;
        }
        struct slice built = root_checkout();
        if (path_same(root_sdk_root(), built) && !root_is_checkout(built)) {
            *error = (struct slice_slice_pair){TEXT("contract-use-unreadable"),
                                               format("cannot read `{}`: there is no exact3 checkout at {}, "
                                                      "the path recorded when this program "
                                                      "was built; restore it or build the program again",
                                                      spec, built)};
            return false;
        }
        *error =
            (struct slice_slice_pair){TEXT("contract-use-standard-unavailable"),
                                      format("standard module `{}` is not available in this tree; remove its "
                                             "import and uses or restore its "
                                             "pinned checkout declaration and use the package's root name",
                                             spec)};
        return false;
    }
    if (!found.some) {
        // Where an install would put it, nearest first, watched so that installing it builds again.
        EACH (ancestor, roots)
            PUSH(consulted, path_join(path_join(path_join(*ancestor, TEXT("node_modules")), name),
                                      TEXT("package.json")));
        // Declared above but never installed (a fresh checkout or worktree): the fix is the install,
        // not adding it again.
        struct slice message =
            resolve_declared(policy, dir, name, boundary).some
                ? format("package `{}` is declared in an enclosing `package.json` but not installed: run "
                         "`bun install "
                         "--frozen-lockfile` in that directory",
                         name)
                : format("no package `{}` in an enclosing `node_modules`: add it to the app's `package.json` "
                         "and install "
                         "(`bun add {}`, or `\"{}\": \"file:../path\"` for a local library)",
                         name, name, name);
        *error = (struct slice_slice_pair){TEXT("contract-use-package"), message};
        return false;
    }
    struct slice found_dir = found.value;
    EXTEND(consulted, nearer);
    // The install's own path too: relinking it to another directory changes what it resolves to
    // without touching either directory's files.
    PUSH(consulted, path_join(found_dir, TEXT("package.json")));
    // A package manager can link the directory or individual files. The canonical manifest identifies
    // the package root in either case.
    struct slice manifest = {};
    struct file_error manifest_error = {};
    if (!path_canonical(path_join(found_dir, TEXT("package.json")), &manifest, &manifest_error)) {
        *error = (struct slice_slice_pair){TEXT("contract-use-unreadable"),
                                           format("{}/package.json: {}", name, manifest_error.text)};
        return false;
    }
    if (policy && !path_starts_with(manifest, policy->root)) {
        *error = resolve_outside(spec);
        return false;
    }
    if (boundary.some && !path_starts_with(manifest, boundary.value)) {
        struct slice_json_pair_option declared_here =
            resolve_cached_declared(&cache, policy, dir, name, boundary);
        struct slice version = {};
        struct slice rest = {};
        struct slice linked = {};
        struct file_error linked_error = {};
        bool linked_ok =
            declared_here.some && json_is_text(&declared_here.value.second, &version)
            && (slice_strip_prefix(version, TEXT("file:"), &rest)
                || slice_strip_prefix(version, TEXT("link:"), &rest))
            && path_canonical(path_join(path_join(declared_here.value.first, rest), TEXT("package.json")),
                              &linked, &linked_error)
            && path_same(linked, manifest);
        if (!linked_ok) {
            *error = resolve_outside(spec);
            return false;
        }
    }
    PUSH(consulted, manifest);
    struct slice_option manifest_parent = path_parent(manifest);
    struct slice root = manifest_parent.some ? manifest_parent.value : (struct slice){};
    struct slice text = {};
    struct file_error read_error = {};
    if (!resolve_read_under_in(policy, root, manifest, &text, &read_error)) {
        *error = (struct slice_slice_pair){TEXT("contract-use-unreadable"),
                                           format("{}/package.json: {}", name, read_error.text)};
        return false;
    }
    struct json manifest_json = {};
    struct slice parse_error = {};
    if (!json_parse(text, &manifest_json, &parse_error)) {
        *error = (struct slice_slice_pair){TEXT("contract-use-package"),
                                           format("{}/package.json: not JSON: {}", name, parse_error)};
        return false;
    }
    struct json version_json = json_member(&manifest_json, TEXT("version"));
    struct slice package_version = {};
    json_is_text(&version_json, &package_version);
    struct json exports = json_member(&manifest_json, TEXT("exports"));
    struct slice_option entry_found = resolve_entry(&exports, sub);
    struct slice entry = {};
    if (entry_found.some) {
        entry = entry_found.value;
    } else if (exports.kind != JSON_NULL) {
        // As Node: a package with `exports` offers only what it lists.
        *error = (struct slice_slice_pair){
            TEXT("contract-use-package"),
            format("the package `{}` does not export `{}` (its `package.json` `exports`)", name,
                   sub.length ? sub : TEXT("."))};
        return false;
    } else if (sub.length == 0) {
        entry = TEXT("./index.contract");
    } else {
        entry = format("./{}", sub);
    }
    struct slice relative = {};
    bool inside = slice_strip_prefix(entry, TEXT("./"), &relative);
    struct slice_list relative_parts = slice_split(relative, TEXT("/"));
    EACH (part, relative_parts)
        inside = inside && !resolve_bad_segment(*part);
    if (!inside) {
        *error = (struct slice_slice_pair){
            TEXT("contract-use-package"),
            format("`{}`'s `exports` maps `{}` to `{}`, which is not a `./` path inside the package", name,
                   spec, entry)};
        return false;
    }
    struct slice target = path_join(found_dir, relative);
    // Optional native view discovery also visits ordinary JavaScript dependencies. A missing Contract
    // entry there is not a publication input.
    if (pins || path_is_file(target))
        PUSH(consulted, target);
    // The export by the path the package offers it at: retargeting a link there changes the file
    // without touching the old one.
    struct slice key = {};
    struct file_error key_error = {};
    if (!path_canonical(target, &key, &key_error)) {
        *unreadable = (struct unreadable_option){
            true, {.kind = UNREADABLE_EXPORT, .export = format("{}/{}", name, relative)}};
        *error = (struct slice_slice_pair){TEXT("contract-use-unreadable"),
                                           format("`{}/{}`: {}", name, relative, key_error.text)};
        return false;
    }
    // An exported file that leads out of the package (a link into another) is not the package's to offer.
    if (!path_starts_with(key, root)) {
        *error = (struct slice_slice_pair){TEXT("contract-use-path"),
                                           format("`{}` leaves the package `{}`", spec, name)};
        return false;
    }
    if (!resolve_contract_file(spec, key, true, error))
        return false;
    *out = (struct resolve_resolved){
        .key = key,
        .origin = {.kind = RESOLVE_ORIGIN_PACKAGE, .package = {name, package_version, root, manifest}},
    };
    return true;
}

// resolve.rs:730-735
struct slice resolve_pinned_declarations(void) {
    struct slice sdk = root_sdk_root();
    struct slice canonical = {};
    struct file_error error = {};
    if (!path_canonical(sdk, &canonical, &error))
        canonical = resolve_lexical(sdk);
    return path_join(canonical, TEXT("modules/registry/declarations"));
}

// resolve.rs:737-742
struct slice_slice_pair resolve_outside(struct slice spec) {
    return (struct slice_slice_pair){TEXT("contract-use-package-outside"),
                                     format("`{}` resolves outside the app and pinned declarations; install "
                                            "it inside the app or use the pinned "
                                            "declaration.",
                                            spec)};
}

// resolve.rs:756-783
struct package_design_option resolve_package_design(struct active_policy *policy, struct slice root,
                                                    struct slice manifest) {
    struct slice_option text = workspace_policy_read_for_diagnostics(policy, manifest);
    if (!text.some)
        return (struct package_design_option){};
    struct json json = {};
    struct slice parse_error = {};
    if (!json_parse(text.value, &json, &parse_error))
        return (struct package_design_option){};
    struct json name_json = json_member(&json, TEXT("name"));
    struct slice name = {};
    if (!json_is_text(&name_json, &name))
        return (struct package_design_option){};
    struct json forma_json = json_member(&json, TEXT("forma"));
    struct slice named = {};
    if (json_is_text(&forma_json, &named))
        return (struct package_design_option){true, {resolve_lexical(path_join(root, named)), true, name}};
    struct slice entry = resolve_root_entry(&json);
    struct slice relative = entry;
    slice_strip_prefix(entry, TEXT("./"), &relative);
    struct slice_option dir = path_parent(resolve_lexical(path_join(root, relative)));
    if (!dir.some)
        return (struct package_design_option){};
    struct slice path = path_join(dir.value, format("{}.forma", resolve_namespace(name)));
    return (struct package_design_option){true, {path, false, name}};
}

// resolve.rs:787-790
struct slice resolve_package_entry(const struct json *manifest) {
    struct slice entry = resolve_root_entry(manifest);
    struct slice relative = {};
    return slice_strip_prefix(entry, TEXT("./"), &relative) ? relative : entry;
}

// resolve.rs:795-797
struct slice_option resolve_package_subpath(const struct json *manifest, struct slice sub) {
    struct json exports = json_member(manifest, TEXT("exports"));
    return resolve_entry(&exports, sub);
}

// resolve.rs:801-803
struct slice resolve_namespace(struct slice name) {
    uint32_t slash = slice_rfind(name, TEXT("/"));
    return slash == NONE ? name : slice_from(name, slash + 1);
}

// resolve.rs:807-814
struct slice_option resolve_entry(const struct json *exports, struct slice sub) {
    struct slice key = sub.length ? format("./{}", sub) : TEXT(".");
    return resolve_export(exports, key);
}

// resolve.rs:816-823
struct slice_option resolve_export(const struct json *exports, struct slice key) {
    struct json target = {};
    if (exports->kind == JSON_OBJECT && resolve_has_dot_key(exports)) {
        struct json *member = json_get(exports, key);
        if (!member)
            return (struct slice_option){};
        target = *member;
    } else if (slice_is(key, ".")) {
        target = *exports;
    } else {
        return (struct slice_option){};
    }
    return resolve_condition(&target);
}

// resolve.rs:825-834
struct slice_option resolve_condition(const struct json *target) {
    switch (target->kind) {
    case JSON_STRING:
        return (struct slice_option){true, target->string};
    case JSON_OBJECT:
        for (size_t i = 0; i < sizeof CONDITIONS / sizeof *CONDITIONS; i++) {
            struct json *member = json_get(target, CONDITIONS[i]);
            if (!member)
                continue;
            struct slice_option found = resolve_condition(member);
            if (found.some)
                return found;
        }
        return (struct slice_option){};
    default:
        return (struct slice_option){};
    }
}
