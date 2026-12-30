// contract/cli/src/declaration/implementation.rs
#include "../driver.h"

static bool implementation_package_manifest(struct slice root, struct slice manifest, struct json *out,
                                            struct slice *error);

// The members of an object, or none when the value is not one.
static struct slice_json_map implementation_members(const struct json *value) {
    const struct slice_json_map *members = json_is_object(value);
    return members ? *members : (struct slice_json_map){};
}

static bool implementation_is_text(const struct json *value, struct slice want) {
    struct slice text;
    return json_is_text(value, &text) && slice_equal(text, want);
}

// Whether `covered` is a list whose every element is one of `targets`.
static bool implementation_covered(const struct json *covered, const struct json_list *targets) {
    struct json_list *list = json_is_array(covered);
    if (!list)
        return false;
    for (uint32_t i = 0; i < list->count; i++) {
        bool found = false;
        for (uint32_t t = 0; !found && t < targets->count; t++)
            found = json_equal(targets->at[t], list->at[i]);
        if (list->at[i].kind != JSON_STRING || !found)
            return false;
    }
    return true;
}

// implementation.rs:9-133
bool implementation_read(struct slice path, const struct json *json, const struct resolve_origin *origin,
                         struct slice_list *consulted, struct syntax_span span, struct ast_file *file,
                         struct declaration_files *declarations, struct slice *error) {
    struct json names_value = json_member(json, TEXT("names"));
    struct json_list *names = json_is_array(&names_value);
    if (!names || !names->count)
        return true;
    struct json implements_value = json_member(json, TEXT("implements"));
    struct slice implements = {};
    json_is_text(&implements_value, &implements);
    struct slice interface, range;
    if (!slice_rsplit_once(implements, TEXT("@"), &interface, &range))
        interface = range = (struct slice){};
    if (!interface.length || !range.length) {
        *error = TEXT("an implementation's `implements` names an interface and version range");
        return false;
    }
    if (origin->kind != RESOLVE_ORIGIN_PACKAGE) {
        *error = TEXT("an implementation belongs to a package");
        return false;
    }
    struct slice name = origin->package.name;
    struct slice root = origin->package.root;
    struct slice manifest = origin->package.manifest;
    struct json package;
    TRY(implementation_package_manifest(root, manifest, &package, error));
    struct slice owner;
    TRY(implementation_exported_owner(name, root, path, &package, &owner, error));
    struct slice_option parent = path_parent(path);
    struct slice dir = parent.some ? parent.value : root;
    struct slice specifier = interface;
    if (slice_equal(interface, name)) {
        // The package's own interface is read by its path inside the package: a
        // linked package's directory has no `node_modules` above it that
        // installs the package again.
        struct json exports = json_member(&package, TEXT("exports"));
        struct slice_option export = resolve_export(&exports, TEXT("."));
        struct slice entry = {};
        if (!export.some || !slice_strip_prefix(export.value, TEXT("./"), &entry)) {
            *error = format("the package `{}` exports no interface as `.`", name);
            return false;
        }
        uint32_t depth = 0;
        struct slice_option inside = path_strip_prefix(dir, root);
        if (inside.some)
            depth = path_components(inside.value).count;
        specifier =
            depth == 0 ? format("./{}", entry) : format("{}{}", slice_repeat(TEXT("../"), depth), entry);
    }
    struct slice app = declarations->boundary.some ? declarations->boundary.value : root;
    struct resolve_resolved resolved;
    struct slice_slice_pair resolve_error;
    if (!resolve_within(specifier, dir, origin, app, consulted, declarations->boundary.some, &resolved,
                        &resolve_error)) {
        *error = resolve_error.second;
        return false;
    }
    PUSH(consulted, resolved.key);
    struct slice declared_text;
    struct file_error read_error;
    if (!declaration_files_read(declarations, &resolved, app, &declared_text, &read_error)) {
        *error = read_error.text;
        return false;
    }
    struct json shared;
    struct slice parse_error;
    if (!json_parse(declared_text, &shared, &parse_error)) {
        *error = parse_error;
        return false;
    }
    struct json shared_kind = json_member(&shared, TEXT("kind"));
    struct json shared_name = json_member(&shared, TEXT("name"));
    if (!implementation_is_text(&shared_kind, TEXT("interface"))
        || !implementation_is_text(&shared_name, interface)) {
        *error = format("`{}` does not resolve to interface `{}`", implements, interface);
        return false;
    }
    struct json own_shapes = json_member(json, TEXT("shapes"));
    struct slice_json_map own_shape_members = implementation_members(&own_shapes);
    struct json shared_shapes_value = json_member(&shared, TEXT("shapes"));
    struct slice_json_map shared_shape_members = implementation_members(&shared_shapes_value);
    struct use_name_list shared_shapes = {};
    EACH (shape, shared_shape_members) {
        if (!slice_json_map_has(own_shape_members, shape->key))
            PUSH(&shared_shapes, ((struct use_name){shape->key, {}, span}));
    }
    // Primitive interface sources can answer this implementation's substitutes too.
    PUSH(&file->uses,
         ((struct use_decl){.names = shared_shapes, .path = specifier, .by_platform = false, .span = span}));
    struct json targets_value = json_member(json, TEXT("targets"));
    struct json_list *targets = json_is_array(&targets_value);
    bool targets_ok = targets && targets->count > 0;
    for (uint32_t i = 0; targets_ok && i < targets->count; i++)
        targets_ok = targets->at[i].kind == JSON_STRING;
    if (!targets_ok) {
        *error = TEXT("an implementation's `targets` is a nonempty list of target names");
        return false;
    }
    struct json policy = shared;
    struct slice_json_map members = implementation_members(json);
    for (uint32_t i = 0; i < members.count; i++) {
        if (!slice_is(members.at[i].key, "shapes"))
            json_set(&policy, members.at[i].key, json_clone(members.at[i].value));
    }
    if (own_shape_members.count) {
        struct json policy_shapes = json_member(&policy, TEXT("shapes"));
        for (uint32_t i = 0; i < own_shape_members.count; i++)
            json_set(&policy_shapes, own_shape_members.at[i].key, json_clone(own_shape_members.at[i].value));
        json_set(&policy, TEXT("shapes"), policy_shapes);
    }
    for (uint32_t i = 0; i < names->count; i++) {
        const struct json *entry = &names->at[i];
        struct json covers = targets_value;
        const struct json *own_targets = json_get(entry, TEXT("targets"));
        if (own_targets) {
            if (!implementation_covered(own_targets, targets)) {
                *error = TEXT("a name's `targets` is a list within its implementation's targets");
                return false;
            }
            covers = *own_targets;
        }
        struct module_decl decl;
        if (!declaration_module(entry, interface, &policy, span, &decl, error))
            return false;
        struct json substitute;
        struct slice substitute_error;
        if (!json_parse(decl.substitute, &substitute, &substitute_error)) {
            *error = substitute_error;
            return false;
        }
        json_set(&substitute, TEXT("owner"), json_text(owner));
        json_set(&substitute, TEXT("implementationTargets"), json_clone(covers));
        decl.substitute = json_print(substitute);
        // A shared type read alone retains none of this implementation's data-only calls.
        decl.view_only = true;
        PUSH(&file->modules, decl);
    }
    return true;
}

// implementation.rs:135-138
static bool implementation_package_manifest(struct slice root, struct slice manifest, struct json *out,
                                            struct slice *error) {
    struct slice text;
    struct file_error read_error;
    if (!resolve_read_under(root, manifest, &text, &read_error)) {
        *error = format("{}: {}", manifest, read_error.text);
        return false;
    }
    struct slice parse_error;
    if (!json_parse(text, out, &parse_error)) {
        *error = format("{}: not JSON: {}", manifest, parse_error);
        return false;
    }
    return true;
}

// Whether the export `key` of `exports` is the file `path` inside the package at `root`.
static bool implementation_exports_path(struct slice key, const struct json *exports, struct slice root,
                                        struct slice path) {
    struct slice_option target = resolve_export(exports, key);
    struct slice canonical;
    struct file_error canonical_error;
    return target.some && path_canonical(path_join(root, target.value), &canonical, &canonical_error)
           && path_same(canonical, path);
}

// implementation.rs:140-162
bool implementation_exported_owner(struct slice name, struct slice root, struct slice path,
                                   const struct json *manifest, struct slice *out, struct slice *error) {
    struct json exports = json_member(manifest, TEXT("exports"));
    struct slice_json_map members = implementation_members(&exports);
    struct slice key = TEXT(".");
    bool found = implementation_exports_path(key, &exports, root, path);
    for (uint32_t i = 0; !found && i < members.count; i++) {
        key = members.at[i].key;
        found = slice_starts(key, TEXT("./")) && implementation_exports_path(key, &exports, root, path);
    }
    if (!found) {
        *error = TEXT("an implementation's exact.json is exported by its package");
        return false;
    }
    *out = format("{}{}", name, slice_from(key, 1));
    return true;
}

// Whether no segment of `path` is empty, `.` or `..`.
static bool implementation_inside_package(struct slice path) {
    struct slice_list parts = slice_split(path, TEXT("/"));
    EACH (part, parts) {
        if (slice_in(*part, "", ".", ".."))
            return false;
    }
    return true;
}

static int implementation_endorsed_order(const void *a, const void *b) {
    return slice_order(&((const struct endorsed *)a)->subpath, &((const struct endorsed *)b)->subpath);
}

// implementation.rs:174-211
bool implementation_endorsed(struct slice root, struct declaration_files *declarations,
                             struct endorsed_list *out, struct slice *error) {
    struct json manifest;
    TRY(implementation_package_manifest(root, path_join(root, TEXT("package.json")), &manifest, error));
    struct json exports = json_member(&manifest, TEXT("exports"));
    struct slice_json_map members = implementation_members(&exports);
    struct endorsed_list list = {};
    for (uint32_t i = 0; i < members.count; i++) {
        struct slice key = members.at[i].key;
        struct slice subpath;
        if (!slice_strip_prefix(key, TEXT("./"), &subpath))
            continue;
        struct slice_option export = resolve_export(&exports, key);
        if (!export.some || !slice_ends(export.value, TEXT("/exact.json")))
            continue;
        struct slice target;
        if (!slice_strip_prefix(export.value, TEXT("./"), &target)
            || !implementation_inside_package(target)) {
            *error = format("export `{}` must name an exact.json inside its package", key);
            return false;
        }
        struct slice file = path_join(root, target);
        struct slice text;
        struct file_error read_error;
        if (!declaration_files_read_at(declarations, root, file, &text, &read_error)) {
            *error = format("{}: {}", file, read_error.text);
            return false;
        }
        struct json implementation;
        struct slice parse_error;
        if (!json_parse(text, &implementation, &parse_error)) {
            *error = format("{}: not JSON: {}", file, parse_error);
            return false;
        }
        struct json kind = json_member(&implementation, TEXT("kind"));
        if (implementation_is_text(&kind, TEXT("implementation"))) {
            struct u8_list bytes = {(uint8_t *)text.at, text.length, text.length};
            PUSH(&list, ((struct endorsed){subpath, file, implementation, map_plan_digest(bytes)}));
        }
    }
    SORT(&list, implementation_endorsed_order);
    *out = list;
    return true;
}

// Appends the name a group member stands for: the member itself, or the source its `over` names.
static void implementation_push_member(struct slice_list *out, const struct json *member) {
    struct slice name = {};
    if (json_is_text(member, &name)) {
        PUSH(out, name);
        return;
    }
    struct json over = json_member(member, TEXT("over"));
    if (json_is_text(&over, &name))
        PUSH(out, name);
}

// implementation.rs:215-226
struct slice_list implementation_group_members(const struct json *json, struct slice group) {
    struct json groups = json_member(json, TEXT("groups"));
    struct json members = json_member(&groups, group);
    struct slice_list out = {};
    if (members.kind == JSON_ARRAY) {
        EACH (member, members.array)
            implementation_push_member(&out, member);
    } else if (members.kind == JSON_OBJECT) {
        EACH (entry, members.object)
            implementation_push_member(&out, &entry->value);
    }
    return out;
}

static bool implementation_declared(const struct ast_file *file, struct slice name) {
    EACH (m, file->modules) {
        if (slice_equal(m->declared, name))
            return true;
    }
    return false;
}

// Refuses a group member that is neither a declared name nor an `over` and `field` object.
static bool implementation_check_member(const struct ast_file *file, struct slice group, struct slice member,
                                        const struct json *of, struct slice *error) {
    bool ok = false;
    struct slice name;
    if (json_is_text(of, &name)) {
        ok = implementation_declared(file, name);
    } else if (of->kind == JSON_OBJECT) {
        struct json over = json_member(of, TEXT("over"));
        struct json field = json_member(of, TEXT("field"));
        struct slice source;
        ok = json_is_text(&over, &source) && implementation_declared(file, source)
             && field.kind == JSON_STRING;
    }
    if (!ok)
        *error = format("group `{}`'s `{}` is a declared name, or {{\"over\": a source, \"field\"}}", group,
                        member);
    return ok;
}

// implementation.rs:233-259
bool implementation_groups(const struct json *json, const struct ast_file *file, struct slice *error) {
    struct json groups = json_member(json, TEXT("groups"));
    struct slice_json_map by_group = implementation_members(&groups);
    for (uint32_t i = 0; i < by_group.count; i++) {
        struct slice group = by_group.at[i].key;
        const struct json *members = &by_group.at[i].value;
        if (members->kind == JSON_ARRAY) {
            EACH (name, members->array) {
                struct slice member = {};
                json_is_text(name, &member);
                if (!implementation_check_member(file, group, member, name, error))
                    return false;
            }
        } else if (members->kind == JSON_OBJECT) {
            EACH (entry, members->object) {
                if (!implementation_check_member(file, group, entry->key, &entry->value, error))
                    return false;
            }
        } else {
            *error = format("group `{}` is a list of names or an object", group);
            return false;
        }
    }
    return true;
}
