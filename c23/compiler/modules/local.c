// modules/schema/src/local.rs
#include "modules.h"

static const struct slice REMINDER_TIMES_1[] = {TEXT("at"), TEXT("daily")};
const struct slice_list REMINDER_TIMES = {(void *)REMINDER_TIMES_1, 2, 0};
static const struct slice CLIPBOARD_OPTIONS_1[] = {TEXT("sensitive"), TEXT("expiresIn")};
const struct slice_list CLIPBOARD_OPTIONS = {(void *)CLIPBOARD_OPTIONS_1, 2, 0};
static const struct slice BADGE_1[] = {TEXT("setAppBadge"), TEXT("clearAppBadge")};
const struct slice_slice_list_pair BADGE = {TEXT("badge"), {(void *)BADGE_1, 2, 0}};

// local.rs:103-116
static const struct standard_view STANDARD_VIEWS_1[] = {
    {WEBVIEW_PACKAGE_ID, BROWSER_PROVIDER, BROWSER, WEBVIEW_VIEW},
    {SCANNER_PACKAGE_ID, SCANNER_PROVIDER, TEXT("core"), TEXT("barcode-scanner")},
};
static const struct standard_view_list STANDARD_VIEWS = {(void *)STANDARD_VIEWS_1, 2, 0};

// local.rs:119-123
const struct standard_view *local_standard_view(struct slice id) {
    struct slice provider = local_provider_interface(id);
    EACH (view, STANDARD_VIEWS) {
        if (slice_equal(view->package, provider))
            return view;
    }
    return nullptr;
}

// local.rs:126-128
struct slice standard_view_request(const struct standard_view *self, struct slice digest) {
    return format("schema:{}:{}", self->slice, digest);
}

// local.rs:179-181
bool local_refuses_local_push(struct slice target) {
    return slice_in(target, "ios", "macos", "android");
}

// local.rs:184-190
struct slice local_view_tag(struct slice id, struct slice declared) {
    if (slice_equal(id, MAPS_PROVIDER) || slice_equal(id, BROWSER_PROVIDER)
        || slice_equal(id, SCANNER_PROVIDER))
        return format("exact-{}", slice_ascii_lower(declared));
    struct slice slug = id;
    slice_strip_prefix(id, TEXT("local/"), &slug);
    return format("local-s{}-{}-{}", slug.length, slug, declared);
}

// local.rs:192-196
bool local_slug(struct slice id, struct slice *out, struct slice *error) {
    struct slice rest;
    if (slice_strip_prefix(id, TEXT("local/"), &rest)) {
        struct slice_list pieces = slice_split(rest, TEXT("-"));
        bool valid = true;
        EACH (piece, pieces) {
            if (!modules_is_slug(*piece)) {
                valid = false;
                break;
            }
        }
        if (valid) {
            *out = rest;
            return true;
        }
    }
    struct builder b = {};
    put(&b, TEXT("invalid local module "));
    put_text_debug(&b, id);
    put(&b, TEXT(", expected local/<lowercase-slug>"));
    *error = built(&b);
    return false;
}

// local.rs:199-209
bool local_permits_temporary_files(const struct json *manifest, struct slice name) {
    struct slice path = TEXT("app:/tmp");
    struct grants_operation access;
    if (slice_is(name, "fs.read"))
        access = (struct grants_operation){.kind = GRANTS_OPERATION_FS_READ, .fs_read = {path}};
    else if (slice_is(name, "fs.write"))
        access = (struct grants_operation){.kind = GRANTS_OPERATION_FS_WRITE, .fs_write = {path}};
    else
        return false;
    struct slice_list lines = local_grant_lines(manifest);
    EACH (line, lines) {
        struct grant_set set = {};
        struct slice parse_error;
        if (!slice_contains(*line, TEXT("\n")) && grant_set_parse(*line, &set, &parse_error)
            && grant_set_permits(&set, &access))
            return true;
    }
    return false;
}

// local.rs:213-224
bool local_approves(const struct json *manifest, struct slice name) {
    if (slice_equal(name, LOCAL_NETWORK_GRANT))
        return local_service_types(manifest).count > 0;
    if (slice_equal(name, PROCESS_RUN))
        return local_programs(manifest).count > 0;
    struct slice_list lines = local_grant_lines(manifest);
    EACH (line, lines) {
        if (slice_equal(*line, name))
            return true;
        if (slice_list_has(ICLOUD_GRANTS, name)) {
            struct slice_list words = slice_split_whitespace(*line);
            if (words.count && slice_equal(words.at[0], name))
                return true;
        }
    }
    return false;
}

// local.rs:227-231
struct slice_list local_service_types(const struct json *manifest) {
    struct slice_list types = {};
    struct slice_list lines = local_grant_lines(manifest);
    EACH (line, lines) {
        struct slice after_grant, kind;
        if (slice_strip_prefix(*line, LOCAL_NETWORK_GRANT, &after_grant)
            && slice_strip_prefix(after_grant, TEXT(" "), &kind) && local_is_service_type(kind))
            PUSH(&types, kind);
    }
    return types;
}

// local.rs:241-245
struct slice_list local_programs(const struct json *manifest) {
    struct slice_list programs = {};
    struct slice_list lines = local_grant_lines(manifest);
    EACH (line, lines) {
        struct slice after_command, targets;
        if (!slice_strip_prefix(*line, PROCESS_RUN, &after_command)
            || !slice_strip_prefix(after_command, TEXT(" "), &targets))
            continue;
        struct slice_list words = slice_split_whitespace(targets);
        EACH (word, words)
            PUSH(&programs, *word);
    }
    return programs;
}

// local.rs:247-250
struct slice_list local_grant_lines(const struct json *manifest) {
    struct slice_list lines = {};
    const struct json *grants = json_get(manifest, TEXT("grants"));
    struct json_list *items = grants ? json_is_array(grants) : nullptr;
    if (!items)
        return lines;
    EACH (item, *items) {
        struct slice text;
        if (json_is_text(item, &text))
            PUSH(&lines, text);
    }
    return lines;
}

// local.rs:268-274
bool local_listed(const struct json *manifest, struct slice id) {
    const struct json *packages = json_get(manifest, TEXT("packages"));
    if (!packages)
        return false;
    struct json_list *ids = json_is_array(packages);
    if (ids) {
        EACH (v, *ids) {
            struct slice text;
            if (json_is_text(v, &text) && slice_equal(text, id))
                return true;
        }
        return false;
    }
    struct slice_json_map *map = json_is_object(packages);
    return map && slice_json_map_has(*map, id);
}

// local.rs:276-288
bool local_child(struct slice base, struct slice name, struct slice *out, struct slice *error) {
    struct slice next = path_join(base, name);
    struct file_information info;
    struct file_error failure;
    if (!file_link_status(next, &info, &failure)) {
        *error = format("{}: {}", next, failure.text);
        return false;
    }
    if (info.kind == FILE_LINK || !(info.kind == FILE_REGULAR || info.kind == FILE_DIRECTORY)) {
        *error = format("{}: expected a regular file or directory inside the app", next);
        return false;
    }
    *out = next;
    return true;
}

// local.rs:293-338
static bool mac_alias_invalid(struct slice path, struct slice *error) {
    *error = format("{}: invalid versioned framework alias", path);
    return false;
}

// A versioned Mac framework exposes its current contents through a fixed set of
// relative aliases. Walk the real version directories once and pin the alias
// destinations separately, even when two versions have identical bytes.
bool local_mac_framework_alias(struct slice path, struct slice *out, struct slice *error) {
    struct slice_option dir_option = path_parent(path);
    struct slice_option name_option = path_file_name(path);
    if (!dir_option.some || !name_option.some)
        return mac_alias_invalid(path, error);
    struct slice dir = dir_option.value;
    struct slice name = name_option.value;
    struct slice_option dir_name = path_file_name(dir);
    bool current = slice_is(name, "Current") && dir_name.some && slice_is(dir_name.value, "Versions");
    struct slice framework = dir;
    if (current) {
        struct slice_option parent = path_parent(dir);
        if (!parent.some)
            return mac_alias_invalid(path, error);
        framework = parent.value;
    }
    struct slice_option framework_name = path_file_name(framework);
    struct slice stem;
    if (!framework_name.some || !slice_strip_suffix(framework_name.value, TEXT(".framework"), &stem)
        || !stem.length)
        return mac_alias_invalid(path, error);
    struct slice versions;
    if (!local_child(framework, TEXT("Versions"), &versions, error))
        return false;
    struct file_error failure;
    struct slice version;
    if (!file_read_link(path_join(versions, TEXT("Current")), &version, &failure))
        return mac_alias_invalid(path, error);
    if (!version.length)
        return mac_alias_invalid(path, error);
    for (uint32_t i = 0; i < version.length; i++) {
        if (!is_ascii_alphanumeric((uint8_t)version.at[i]))
            return mac_alias_invalid(path, error);
    }
    struct slice physical;
    if (!local_child(versions, version, &physical, error))
        return false;
    if (!path_is_directory(physical))
        return mac_alias_invalid(path, error);
    if (current) {
        *out = version;
        return true;
    }
    if (!slice_equal(name, stem) && !slice_in(name, "Resources", "Headers", "PrivateHeaders", "Modules"))
        return mac_alias_invalid(path, error);
    struct slice alias;
    if (!file_read_link(path, &alias, &failure))
        return mac_alias_invalid(path, error);
    if (!slice_equal(alias, path_join(TEXT("Versions/Current"), name)))
        return mac_alias_invalid(path, error);
    struct slice entry;
    if (!local_child(physical, name, &entry, error))
        return false;
    if (path_is_file(entry) != slice_equal(name, stem))
        return mac_alias_invalid(path, error);
    *out = alias;
    return true;
}

// local.rs:353-361
void local_references(const struct type_ref *ty, struct modules_shape_decl_list shapes,
                      struct slice_list *out) {
    switch (ty->kind) {
    case TYPE_REF_NAMED:
        PUSH(out, ty->named.name);
        break;
    case TYPE_REF_ID:
        EACH (shape, shapes) {
            if (slice_equal(shape->name, ty->id.entity)) {
                PUSH(out, ty->id.entity);
                break;
            }
        }
        break;
    case TYPE_REF_LIST:
        local_references(ty->list.item, shapes, out);
        break;
    case TYPE_REF_OPTION:
        local_references(ty->option.inner, shapes, out);
        break;
    default:
        break;
    }
}

// local.rs:363-390
bool local_import_shapes(struct local_interface *dst, const struct local_interface *src, struct slice name,
                         struct slice *error) {
    struct slice_list todo = {};
    PUSH(&todo, name);
    struct slice_set seen = {};
    while (todo.count) {
        struct slice n = *POP(&todo);
        if (!slice_set_add(&seen, n))
            continue;
        const struct modules_shape_decl *shape = nullptr;
        EACH (s, src->schema.shapes) {
            if (slice_equal(s->name, n)) {
                shape = s;
                break;
            }
        }
        if (!shape) {
            *error = format("{} exports no type {}", src->schema.package_id, n);
            return false;
        }
        struct slice origin = src->schema.package_id;
        const struct slice *found = slice_slice_map_get(src->origins, n);
        if (found)
            origin = *found;
        struct modules_shape_decl *existing = nullptr;
        EACH (s, dst->schema.shapes) {
            if (slice_equal(s->name, n)) {
                existing = s;
                break;
            }
        }
        if (existing) {
            const struct slice *dst_origin = slice_slice_map_get(dst->origins, n);
            if (!modules_shape_decl_equal(existing, shape) || !dst_origin
                || !slice_equal(*dst_origin, origin)) {
                *error = format("ambiguous type {}", n);
                return false;
            }
        } else {
            PUSH(&dst->schema.shapes, modules_shape_decl_clone(shape));
            slice_slice_map_put(&dst->origins, n, origin);
        }
        EACH (f, shape->fields)
            local_references(&f->ty, src->schema.shapes, &todo);
    }
    return true;
}

// local.rs:393-395
bool workspace_read(struct slice app, struct slice id, struct local_interface_slice_list_pair *out,
                    struct slice *error) {
    return workspace_read_inputs(app, id, MODULES_TARGET_ALL, out, error);
}

// local.rs:396-402
bool workspace_read_inputs(struct slice app, struct slice id, struct modules_target_list targets,
                           struct local_interface_slice_list_pair *out, struct slice *error) {
    return workspace_read_within(app, id, targets, (struct slice_option){}, out, error);
}

// The consulted paths come in the order of `BTreeSet<PathBuf>`, which is not the order of their text.
static int by_path(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// local.rs:403-440
bool workspace_read_within(struct slice app, struct slice id, struct modules_target_list targets,
                           struct slice_option bound, struct local_interface_slice_list_pair *out,
                           struct slice *error) {
    struct file_error failure;
    struct slice canonical;
    if (!path_canonical(app, &canonical, &failure)) {
        *error = failure.text;
        return false;
    }
    struct slice file;
    if (!local_child(canonical, TEXT("app.json"), &file, error))
        return false;
    struct u8_list bytes = {};
    if (!file_read(file, &bytes, &failure)) {
        *error = failure.text;
        return false;
    }
    struct json manifest = {};
    struct slice parse_error;
    if (!json_parse(text_of_bytes(bytes), &manifest, &parse_error)) {
        *error = format("app.json: {}", parse_error);
        return false;
    }
    struct workspace ws = {.app = canonical, .manifest = manifest, .bound = bound};
    if (!workspace_visit(&ws, id, error))
        return false;
    struct local_interface unit = {};
    slice_local_interface_map_remove(&ws.cache, id, &unit);
    struct slice slug_text;
    if (!local_slug(id, &slug_text, error))
        return false;
    struct slice root = path_join(path_join(ws.app, TEXT("modules")), slug_text);
    if (unit.push_line.some && targets.count == 1
        && local_refuses_local_push(modules_target_as_str(targets.at[0]))) {
        *error = format("modules/{}/module.contract:{}:3: {}", slug_text, unit.push_line.value, PUSH_REFUSAL);
        return false;
    }
    if (targets.count) {
        unit.schema.providers.at[0].targets.count = 0;
        if (!provider_sources_add_sources(root, targets, &unit.schema, &ws.consulted, error))
            return false;
    }
    struct schema_error_list errors = {};
    if (!module_schema_validate(&unit.schema, &errors)) {
        *error = format("{}: {}", path_join(root, TEXT("module.contract")), schema_error_text(&errors.at[0]));
        return false;
    }
    struct slice_list consulted = {};
    EACH (path, ws.consulted)
        PUSH(&consulted, *path);
    SORT(&consulted, by_path);
    out->first = unit;
    out->second = consulted;
    return true;
}
